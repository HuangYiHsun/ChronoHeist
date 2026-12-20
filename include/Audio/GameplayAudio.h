#pragma once
#include "Audio/AudioEvents.h"
#include "Audio/AudioManager.h"

namespace chrono::audio {
    class GameplayAudio {
            AudioManager &out;
            std::map<std::string, float> cooldown;
            std::map<std::string, unsigned> stride;
            std::map<std::string, std::string> machines;
            bool focused = true, suspended = false, connected = false, interrupted = false, scanning = false;
            float scanDelay = 0;
            unsigned registered = 0;
            void play(const std::string &id, const std::string &source, Priority p = Priority::Normal,
                      float wait = 0);

        public:
            explicit GameplayAudio(AudioManager &);

            unsigned count() const{
                return registered;
            }

            void reset();
            void dispatch(const std::vector<Event> &, Mode, bool focus, float dt, const std::string &ui = {});
    };
}
