#include "Audio/AudioManager.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace chrono::audio {
    AudioManager::AudioManager(std::filesystem::path root, std::unique_ptr<Backend> backend)
        : root_(std::move(root)), owned_(std::move(backend)){}

    void AudioManager::disable() noexcept{
        owned_.reset();
        std::cerr << "Audio output unavailable. Continuing silently.\n";
    }

    bool AudioManager::add(const std::string &id, Bus bus, const std::filesystem::path &relative, bool loop){
        namespace fs = std::filesystem;
        if (id.empty() || relative.has_root_path() || relative.empty() || assets_.count(id))
            return false;
        if (relative.extension() != ".ogg" && relative.extension() != ".wav")
            return false;
        std::error_code ec;
        auto root = fs::canonical(root_, ec);
        if (ec)
            return false;
        auto file = fs::canonical(root / relative, ec);
        if (ec || !fs::is_regular_file(file, ec))
            return false;
        auto sub = file.lexically_relative(root);
        if (sub.empty() || *sub.begin() == "..")
            return false;
        return assets_.emplace(id, Asset{file, bus, loop}).second;
    }

    bool AudioManager::play(const std::string &id, const std::string &source, Priority priority, float gain){
        auto it = assets_.find(id);
        if (!ready() || it == assets_.end() || it->second.bus != Bus::Effects || !std::isfinite(gain))
            return false;
        if ((mode_ == Mode::Frozen || mode_ == Mode::Paused) && priority != Priority::Critical)
            return false;
        try{
            return backend().play(it->second, source, priority, std::clamp(gain, 0.f, 1.f));
        } catch (...){
            disable();
            return false;
        }
    }

    bool AudioManager::change(const std::string &id, Bus bus, unsigned slot, float fade){
        return cue(id, bus, slot, fade, 1);
    }

    bool AudioManager::cue(const std::string &id, Bus bus, unsigned slot, float fade, float gain, double start,
                           double end){
        if (bus == Bus::Effects || slot > (bus == Bus::Music ? 0u : 1u) || !std::isfinite(gain) || gain < 0 ||
            gain > 1 || !std::isfinite(start) || !std::isfinite(end) || start < 0 || (end && end <= start))
            return false;
        auto it = assets_.find(id);
        if (!ready() || !std::isfinite(fade) || (!id.empty() && (it == assets_.end() || it->second.bus != bus)))
            return false;
        try{
            Asset a = id.empty() ? Asset{} : it->second;
            a.gain = gain;
            a.start = start;
            a.end = end;
            return backend().stream(id.empty() ? nullptr : &a, bus, slot, std::clamp(fade, .01f, 10.f));
        } catch (...){
            disable();
            return false;
        }
    }

    void AudioManager::update(const Volume &volume, Mode mode, float seconds) noexcept{
        mode_ = mode;
        if (!ready() || !std::isfinite(seconds))
            return;
        seconds = std::clamp(seconds, 0.f, .25f);
        Gains next;
        for (unsigned i = 0; i < 4; ++i){
            float v = std::clamp(volume[i], 0, 100) * .01f;
            next[i] = v * v;
        }
        if (mode == Mode::Dialogue){
            next[1] *= .45f;
            next[3] *= .6f;
        }
        if (mode == Mode::Frozen){
            next[1] *= .2f;
            next[3] *= .15f;
        }
        if (next != target_){
            target_ = next;
            remaining_ = .020f;
        }
        const float blend = !initialized_ || remaining_ <= seconds ? 1.f : seconds / remaining_;
        for (unsigned i = 0; i < 4; ++i)
            current_[i] += blend * (target_[i] - current_[i]);
        remaining_ = std::max(0.f, remaining_ - seconds);
        initialized_ = true;
        try{
            backend().update(current_, mode, seconds);
        } catch (...){
            disable();
        }
    }
}
