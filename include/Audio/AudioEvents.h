#pragma once
#include "Gameplay/GameplaySession.h"

#include <map>
#include <tuple>
#include <vector>

namespace chrono::audio {
    // Read-only presentation events. No asset IDs or device dependencies.
    enum class Cue {
        AutoRewind,
        Capacity,
        Replace,
        Warning,
        Timed,
        Granted,
        Denied,
        Relay,
        Power,
        Safety,
        Step,
        EchoStep,
        EchoCreated,
        EchoHold,
        Rewind,
        RewindDenied,
        Switch,
        Plate,
        Door,
        Laser,
        Cargo,
        Barrier,
        Blocked,
        Freeze,
        Scan,
        Intel,
        Channel,
        Focus,
        Page,
        Victory,
        LaserFailure,
        Timeout
    };

    struct Event {
            Cue kind;
            std::string source;
            bool active;
            std::uint64_t attempt, loop, tick, action;
    };

    class AudioEvents {
        public:
            void enter(const GameplaySession &);
            void observe(const GameplaySession &, bool requestedRewind = false);
            // Call once per presentation update, not per draw. Consumer drains via take().
            void presentation(int page, int focus, bool frozen, const std::string &scan,
                              const std::string &scene);
            std::vector<Event> take();

        private:
            using States = std::map<std::pair<Cue, std::string>, bool>;

            struct Walker {
                    Vec2f position;
                    float distance = 0;
            };

            States previous_;
            std::map<std::string, Vec2f> cratePositions_;
            std::map<std::string, Walker> actors_;
            std::set<std::string> intel_;
            GameplaySession::State state_ = GameplaySession::State::Playing;
            std::uint64_t attempt_ = 0, loop_ = 0, tick_ = 0, action_ = 0;
            int page_ = -1, focus_ = -1;
            bool frozen_ = false;
            std::string scan_, scene_;
            std::vector<Event> pending_;
            void snapshot(const GameplaySession &, bool baseline);
            void emit(Cue, std::string, bool active = true, bool presentation = false);
    };
}
