#pragma once
#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace chrono::audio {
    enum class Bus { Music = 1, Effects = 2, Ambience = 3 };
    enum class Priority { Footstep, Normal, Critical };
    enum class Mode { Active, Dialogue, Frozen, Paused };
    using Gains = std::array<float, 4>;
    using Volume = std::array<int, 4>;

    struct Asset {
            std::filesystem::path file;
            Bus bus;
            bool loop = false;
            float gain = 1;
            double start = 0, end = 0;
    };

    struct Usage {
            std::size_t effects = 0, streams = 0, cachedBytes = 0;
    };

    struct Backend {
            virtual ~Backend() = default;
            virtual bool ready() const noexcept = 0;
            virtual bool play(const Asset &, const std::string &, Priority, float) = 0;
            virtual bool stream(const Asset *, Bus, unsigned, float) = 0;
            virtual void update(const Gains &, Mode, float) = 0;

            virtual void silence(const std::string &) noexcept{}

            virtual void stop() noexcept = 0;

            virtual void stopEffects() noexcept{
                stop();
            }

            virtual Usage usage() const noexcept = 0;
    };

    struct NullAudioBackend final : Backend {
            bool ready() const noexcept override{
                return false;
            }

            bool play(const Asset &, const std::string &, Priority, float) override{
                return false;
            }

            bool stream(const Asset *, Bus, unsigned, float) override{
                return false;
            }

            void update(const Gains &, Mode, float) override{}

            void stop() noexcept override{}

            Usage usage() const noexcept override{
                return {};
            }
    };

    std::unique_ptr<Backend> makeAllegroBackend();

    class AudioManager {
        public:
            AudioManager(std::filesystem::path root, std::unique_ptr<Backend> backend);

            bool ready() const noexcept{
                return backend().ready();
            }

            bool add(const std::string &id, Bus bus, const std::filesystem::path &relative, bool loop = false);

            void silence(const std::string &source) noexcept{
                backend().silence(source);
            }

            bool play(const std::string &id, const std::string &source, Priority priority = Priority::Normal,
                      float gain = 1.f);

            // Empty ID fades out. Ambience has two independent beds.
            bool music(const std::string &id, float fade = 1.f){
                return change(id, Bus::Music, 0, fade);
            }

            bool ambience(unsigned slot, const std::string &id, float fade = .5f){
                return slot < 2 && change(id, Bus::Ambience, slot, fade);
            }

            void update(const Volume &, Mode, float seconds) noexcept;

            void stop() noexcept{
                backend().stop();
            }

            void stopEffects() noexcept{
                backend().stopEffects();
            }

            bool cue(const std::string &, Bus, unsigned, float fade, float gain, double start = 0,
                     double end = 0);

            Usage usage() const noexcept{
                return backend().usage();
            }

        private:
            bool change(const std::string &, Bus, unsigned, float);
            void disable() noexcept;
            std::filesystem::path root_;
            std::unordered_map<std::string, Asset> assets_;
            NullAudioBackend silent_;
            std::unique_ptr<Backend> owned_;

            // Resolve the fallback on this instance, even after moving ownership.
            Backend &backend() noexcept{
                return owned_ ? *owned_ : silent_;
            }

            const Backend &backend() const noexcept{
                if (owned_)
                    return *owned_;
                return silent_;
            }

            Mode mode_ = Mode::Active;
            Gains current_{}, target_{};
            float remaining_ = 0;
            bool initialized_ = false;
    };
}
