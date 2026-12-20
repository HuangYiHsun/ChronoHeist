#pragma once

#include "Player.h"

#include <cstddef>
#include <vector>

// Value-only visual state: never retain references into live timelines.
struct RewindPose {
        chrono::FloatRect bounds;
        Facing8 facing = Facing8::S;
        bool moving = false;
        int walkFrame = 0;
        chrono::Color tint = chrono::Color::White;
        std::size_t echoId = 0; // 0 = Player; 1+ = Echo identification number.

        static RewindPose capture(const Player &player, chrono::Color tint = chrono::Color::White,
                                  std::size_t echoId = 0);
};

class RewindEffect {
    public:
        void begin(std::vector<RewindPose> before, std::vector<RewindPose> after, float duration);
        void update(float deltaTime);
        void clear();

        bool isActive() const{
            return remaining_ > 0.0f;
        }

        float progress() const;
        float reconstruction() const;

        const std::vector<RewindPose> &before() const{
            return before_;
        }

        const std::vector<RewindPose> &after() const{
            return after_;
        }

    private:
        std::vector<RewindPose> before_, after_;
        float duration_ = 0.0f;
        float remaining_ = 0.0f;
};
