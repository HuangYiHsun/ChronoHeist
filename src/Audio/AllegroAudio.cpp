#include "Audio/AudioManager.h"

#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

namespace chrono::audio {
    namespace {
        template<auto Destroy> struct Release {
                template<class T> void operator()(T *p) const{
                    Destroy(p);
                }
        };

        using Voice = std::unique_ptr<ALLEGRO_VOICE, Release<al_destroy_voice>>;
        using Mixer = std::unique_ptr<ALLEGRO_MIXER, Release<al_destroy_mixer>>;
        using Instance = std::unique_ptr<ALLEGRO_SAMPLE_INSTANCE, Release<al_destroy_sample_instance>>;
        using Stream = std::unique_ptr<ALLEGRO_AUDIO_STREAM, Release<al_destroy_audio_stream>>;
        using Sample = std::unique_ptr<ALLEGRO_SAMPLE, Release<al_destroy_sample>>;
        using Path = std::filesystem::path;

        struct Driver {
                bool owns = !al_is_audio_installed();

                Driver(){
                    if (owns && !al_install_audio())
                        throw std::runtime_error("audio device");
                }

                ~Driver(){
                    if (owns)
                        al_uninstall_audio();
                }
        };

        struct Clip {
                Sample sample;
                std::size_t bytes, used;
        };

        struct Sound {
                Instance instance;
                ALLEGRO_SAMPLE *sample;
                std::string source;
                Priority priority;
                float gain;
        };

        struct Channel {
                Stream stream;
                Path file;
                float volume = 0, target = 0, seconds = 0;
                double start = 0, end = 0;
        };

        class AllegroBackend final : public Backend {
                // Destruction runs in reverse dependency order, including partially built graphs.
                Driver driver;
                Voice voice;
                Mixer master;
                std::array<Mixer, 3> buses;
                std::map<Path, Clip> clips;
                std::vector<Sound> sounds;
                std::array<Channel, 6> channels;
                std::size_t bytes = 0, clock = 0;
                bool paused = false;

                Mixer &mixer(Bus bus){
                    return buses.at(unsigned(bus) - 1);
                }

                void collect(){
                    sounds.erase(std::remove_if(
                                     sounds.begin(), sounds.end(),
                                     [](auto &s){ return !al_get_sample_instance_playing(s.instance.get()); }),
                                 sounds.end());
                }

                ALLEGRO_SAMPLE *load(const Path &file){
                    if (auto it = clips.find(file); it != clips.end()){
                        it->second.used = ++clock;
                        return it->second.sample.get();
                    }
                    constexpr std::size_t limit = 32 * 1024 * 1024;
                    Sample sample(al_load_sample(file.u8string().c_str()));
                    if (!sample)
                        return nullptr;
                    auto size = al_get_channel_count(al_get_sample_channels(sample.get())) *
                                al_get_audio_depth_size(al_get_sample_depth(sample.get())) *
                                al_get_sample_length(sample.get());
                    if (!size || size > limit)
                        return nullptr;
                    while (bytes + size > limit){
                        auto oldest = clips.end();
                        for (auto i = clips.begin(); i != clips.end(); ++i){
                            if (oldest != clips.end() && i->second.used >= oldest->second.used)
                                continue;
                            if (std::none_of(sounds.begin(), sounds.end(),
                                             [&](auto &s){ return s.sample == i->second.sample.get(); }))
                                oldest = i;
                        }
                        if (oldest == clips.end())
                            return nullptr;
                        bytes -= oldest->second.bytes;
                        clips.erase(oldest);
                    }
                    bytes += size;
                    return clips.emplace(file, Clip{std::move(sample), size, ++clock})
                        .first->second.sample.get();
                }

            public:
                // Float stereo postmix. Below the knee the output is unchanged.
                static void limit(void *buffer, unsigned frames, void *){
                    auto *data = static_cast<float *>(buffer);
                    for (unsigned i = 0; i < frames * 2; ++i){
                        const float x = data[i], a = std::abs(x);
                        if (a > .8f)
                            data[i] = std::copysign(.8f + .18f * std::tanh((a - .8f) / .18f), x);
                    }
                }

                void silence(const std::string &source) noexcept override{
                    sounds.erase(std::remove_if(sounds.begin(), sounds.end(),
                                                [&](auto &s){ return s.source == source; }),
                                 sounds.end());
                }

                AllegroBackend(){
                    if (!al_init_acodec_addon())
                        throw std::runtime_error("acodec");
                    voice.reset(al_create_voice(48000, ALLEGRO_AUDIO_DEPTH_INT16, ALLEGRO_CHANNEL_CONF_2));
                    auto create = [](){
                        return Mixer(
                            al_create_mixer(48000, ALLEGRO_AUDIO_DEPTH_FLOAT32, ALLEGRO_CHANNEL_CONF_2));
                    };
                    master = create();
                    if (!voice || !master || !al_attach_mixer_to_voice(master.get(), voice.get()))
                        throw std::runtime_error("master voice");
                    if (!al_set_mixer_postprocess_callback(master.get(), limit, nullptr))
                        throw std::runtime_error("limiter");
                    al_set_mixer_gain(master.get(), 0);
                    for (auto &bus : buses){
                        bus = create();
                        if (!bus || !al_attach_mixer_to_mixer(bus.get(), master.get()))
                            throw std::runtime_error("submix");
                    }
                }

                bool ready() const noexcept override{
                    return true;
                }

                void stopEffects() noexcept override{
                    sounds.clear();
                }

                void stop() noexcept override{
                    sounds.clear();
                    for (auto &c : channels)
                        c = Channel{};
                }

                Usage usage() const noexcept override{
                    Usage u{sounds.size(), 0, bytes};
                    for (auto &c : channels)
                        if (c.stream)
                            ++u.streams;
                    return u;
                }

                bool play(const Asset &asset, const std::string &source, Priority priority,
                          float gain) override{
                    collect();
                    auto *sample = load(asset.file);
                    if (!sample)
                        return false;
                    for (auto &s : sounds)
                        if (!source.empty() && s.sample == sample && s.source == source)
                            return false;
                    const bool footLimit = priority == Priority::Footstep &&
                                           std::count_if(sounds.begin(), sounds.end(), [](auto &s){
                                               return s.priority == Priority::Footstep;
                                           }) >= 4;
                    if (footLimit || sounds.size() >= (priority == Priority::Critical ? 24u : 20u)){
                        auto it = std::min_element(sounds.begin(), sounds.end(), [](auto &a, auto &b){
                            return a.priority == b.priority ? a.gain < b.gain : a.priority < b.priority;
                        });
                        if (it->priority >= priority && !(footLimit && it->gain < gain))
                            return false;
                        sounds.erase(it);
                    }
                    Instance instance(al_create_sample_instance(sample));
                    if (!instance ||
                        (asset.loop &&
                         !al_set_sample_instance_playmode(instance.get(), ALLEGRO_PLAYMODE_LOOP)) ||
                        !al_set_sample_instance_gain(instance.get(), gain) ||
                        !al_attach_sample_instance_to_mixer(instance.get(), mixer(Bus::Effects).get()) ||
                        !al_play_sample_instance(instance.get()))
                        return false;
                    sounds.push_back({std::move(instance), sample, source, priority, gain});
                    return true;
                }

                bool stream(const Asset *asset, Bus bus, unsigned slot, float fade) override{
                    unsigned first = bus == Bus::Music ? 0 : 2 + 2 * slot, end = first + 2;
                    auto matches = [&](const Channel &c){
                        // Return to a fading room without duplicating the loop. A new
                        // completion, however, must never resume a skipped ending.
                        return asset && c.stream && c.file == asset->file && c.start == asset->start &&
                               c.end == asset->end && (asset->loop || c.target > 0);
                    };
                    unsigned dest = first;
                    for (unsigned i = first; i < end; ++i){
                        auto &c = channels[i];
                        if (matches(c)){
                            dest = i;
                            break;
                        }
                        if (!c.stream || c.volume < channels[dest].volume)
                            dest = i;
                    }
                    if (asset && !matches(channels[dest])){
                        Stream s(al_load_audio_stream(asset->file.u8string().c_str(), 4, 2048));
                        if (!s || !al_set_audio_stream_gain(s.get(), 0) ||
                            !al_set_audio_stream_playmode(s.get(), asset->loop ? ALLEGRO_PLAYMODE_LOOP
                                                                               : ALLEGRO_PLAYMODE_ONCE) ||
                            (asset->start && !al_seek_audio_stream_secs(s.get(), asset->start)) ||
                            !al_attach_audio_stream_to_mixer(s.get(), mixer(bus).get()) ||
                            !al_set_audio_stream_playing(s.get(), !paused))
                            return false;
                        channels[dest] = {std::move(s), asset->file};
                        channels[dest].start = asset->start;
                        channels[dest].end = asset->end;
                    }
                    for (unsigned i = first; i < end; ++i){
                        auto &c = channels[i];
                        float goal = asset && i == dest ? asset->gain : 0.f;
                        if (c.stream && c.target != goal){
                            c.target = goal;
                            c.seconds = fade;
                        }
                    }
                    return true;
                }

                void update(const Gains &gains, Mode mode, float dt) override{
                    if (!al_get_voice_playing(voice.get()))
                        throw std::runtime_error("voice stopped");
                    al_set_mixer_gain(master.get(), gains[0]);
                    for (unsigned i = 0; i < 3; ++i)
                        al_set_mixer_gain(buses[i].get(), gains[i + 1]);
                    collect();
                    bool hold = mode == Mode::Paused;
                    if (hold || mode == Mode::Frozen)
                        sounds.erase(std::remove_if(sounds.begin(), sounds.end(),
                                                    [](auto &s){ return s.priority != Priority::Critical; }),
                                     sounds.end());
                    for (auto &c : channels)
                        if (c.stream){
                            if (!paused && !al_get_audio_stream_playing(c.stream.get())){
                                c = Channel{};
                                continue;
                            }
                            if (hold != paused && !al_set_audio_stream_playing(c.stream.get(), !hold))
                                throw std::runtime_error("stream");
                            if (hold)
                                continue;
                            if (c.end && c.target &&
                                al_get_audio_stream_position_secs(c.stream.get()) >= c.end - 1.2){
                                c.seconds = .95f;
                                c.target = 0;
                            }
                            c.volume += (c.target - c.volume) * (dt >= c.seconds ? 1.f : dt / c.seconds);
                            c.seconds = std::max(0.f, c.seconds - dt);
                            if (!c.seconds && !c.target)
                                c = Channel{};
                            else
                                al_set_audio_stream_gain(c.stream.get(), c.volume);
                        }
                    paused = hold;
                }
        };
    }

    std::unique_ptr<Backend> makeAllegroBackend(){
        if (std::getenv("CHRONO_NULL_AUDIO"))
            return std::make_unique<NullAudioBackend>();
        try{
            return std::make_unique<AllegroBackend>();
        } catch (const std::exception &e){
            std::cerr << "Audio unavailable (" << e.what() << "). Silent mode.\n";
        } catch (...){
            std::cerr << "Audio unavailable. Silent mode.\n";
        }
        return std::make_unique<NullAudioBackend>();
    }
}
