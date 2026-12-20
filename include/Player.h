#pragma once

#include "Core/Types.h"
#include "InputFrame.h"

#include <cstddef>
#include "Core/ActorDimensions.h"

class World;

// Eight-direction character facing.
enum class Facing8 { N, NE, E, SE, S, SW, W, NW };

class Player {
    public:
        Player();

        void update(float deltaTime, const InputFrame &input, World &world, bool echoActor = false,
                    std::size_t actorSlot = 0);

        bool touchedLaser() const{
            return touchedLaser_;
        }

        static constexpr float BODY_SIZE = chrono::PLAYER_BODY_SIZE;
        void reset();
        void setSpawnPosition(chrono::Vec2f position);
        void setColor(const chrono::Color &color);

        chrono::Color getColor() const{
            return fillColor_;
        }

        chrono::Color getOutlineColor() const{
            return outlineColor_;
        }

        void setPosition(const chrono::Vec2f &position);
        chrono::Vec2f getPosition() const;
        chrono::FloatRect getBounds() const;

        // Character visual state.
        Facing8 getFacing() const;
        bool isMoving() const;

        // Animation state.
        int getWalkFrame() const;
        void stopAnimation();

    private:
        chrono::Vec2f position_{};
        chrono::Color fillColor_{61, 217, 232};
        chrono::Color outlineColor_{190, 250, 255};
        chrono::Vec2f spawnPosition{200.0f, 324.0f};

        float moveSpeed = 250.0f;
        bool touchedLaser_ = false;

        // Character visual state.
        Facing8 facing = Facing8::S;
        bool moving = false;

        // Walk animation.
        static constexpr int WALK_FRAME_COUNT = 6;
        static constexpr float WALK_FRAME_TIME = 0.1f;

        float walkAnimationTime = 0.0f;
        int walkFrame = 0;

        void updateFacing(const chrono::Vec2f &direction);

        void handleMovement(float deltaTime, const InputFrame &input, World &world, bool echoActor,
                            std::size_t actorSlot);

        void keepInsideBounds(const World &world);
};
