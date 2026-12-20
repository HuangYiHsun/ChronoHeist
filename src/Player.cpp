#include "Player.h"
#include "World.h"

#include <algorithm>
#include <cmath>

// Constructor

Player::Player(){
    reset();
}

// Reset

void Player::setSpawnPosition(chrono::Vec2f position){
    spawnPosition = position;
}

void Player::reset(){
    position_ = spawnPosition;
    touchedLaser_ = false;

    facing = Facing8::S;

    stopAnimation();
}

// Color

void Player::setColor(const chrono::Color &color){
    fillColor_ = color;

    outlineColor_ = chrono::Color(color.r, color.g, color.b, 230);
}

// Update

void Player::update(float deltaTime, const InputFrame &input, World &world, bool echoActor,
                    std::size_t actorSlot){
    touchedLaser_ = !echoActor && world.intersectsActiveLaser(getBounds());
    const chrono::Vec2f previousPosition = position_;

    handleMovement(deltaTime, input, world, echoActor, actorSlot);

    keepInsideBounds(world);
    touchedLaser_ = touchedLaser_ || (!echoActor && world.intersectsActiveLaser(getBounds()));

    const chrono::Vec2f displacement = position_ - previousPosition;

    // Detect actual movement.

    moving = displacement.x * displacement.x + displacement.y * displacement.y > 0.000001f;

    // Walk animation.

    if (moving){
        walkAnimationTime += deltaTime;

        while (walkAnimationTime >= WALK_FRAME_TIME){
            walkAnimationTime -= WALK_FRAME_TIME;

            walkFrame = (walkFrame + 1) % WALK_FRAME_COUNT;
        }
    } else{
        stopAnimation();
    }
}

// Position and Bounds

void Player::setPosition(const chrono::Vec2f &position){
    position_ = position;
}

chrono::Vec2f Player::getPosition() const{
    return position_;
}

chrono::FloatRect Player::getBounds() const{
    return {position_, {BODY_SIZE, BODY_SIZE}};
}

// Character Visual State

Facing8 Player::getFacing() const{
    return facing;
}

bool Player::isMoving() const{
    return moving;
}

int Player::getWalkFrame() const{
    return walkFrame;
}

void Player::stopAnimation(){
    moving = false;

    walkAnimationTime = 0.0f;

    walkFrame = 0;
}

// Eight-direction Facing

void Player::updateFacing(const chrono::Vec2f &direction){
    const float x = direction.x;
    const float y = direction.y;

    // Keep the previous facing while idle.

    if (x == 0.0f && y == 0.0f){
        return;
    }

    // North directions.

    if (y < 0.0f){
        if (x < 0.0f){
            facing = Facing8::NW;
        } else if (x > 0.0f){
            facing = Facing8::NE;
        } else{
            facing = Facing8::N;
        }
    }

    // South directions.

    else if (y > 0.0f){
        if (x < 0.0f){
            facing = Facing8::SW;
        } else if (x > 0.0f){
            facing = Facing8::SE;
        } else{
            facing = Facing8::S;
        }
    }

    // Horizontal directions.

    else{
        if (x < 0.0f){
            facing = Facing8::W;
        } else if (x > 0.0f){
            facing = Facing8::E;
        }
    }
}

// Movement

void Player::handleMovement(float deltaTime, const InputFrame &input, World &world, bool echoActor,
                            std::size_t actorSlot){
    chrono::Vec2f direction{0.0f, 0.0f};

    if (input.up){
        direction.y -= 1.0f;
    }

    if (input.down){
        direction.y += 1.0f;
    }

    if (input.left){
        direction.x -= 1.0f;
    }

    if (input.right){
        direction.x += 1.0f;
    }

    // Update visual facing before normalization.

    updateFacing(direction);

    float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);

    if (length == 0.0f){
        return;
    }

    // Normalize diagonal movement.

    direction.x /= length;
    direction.y /= length;

    chrono::Vec2f movement = direction * moveSpeed * deltaTime;

    // Attempt a single atomic diagonal push before ordinary axis sliding.
    // Only do this when the desired position actually contacts a crate;
    // preserve all previous movement rules in the rest of the world.
    if (movement.x != 0.f && movement.y != 0.f && !touchedLaser_){
        const auto before = getBounds();
        position_ += movement;
        keepInsideBounds(world);
        const auto after = getBounds();
        const auto step = after.position - before.position;
        bool contactsCrate = false;
        for (const auto &crate : world.getCrates()){
            if (after.findIntersection(crate.bounds())){
                contactsCrate = true;
                break;
            }
        }
        if (step.x != 0.f && step.y != 0.f && contactsCrate &&
            world.tryMoveActor(before, after, echoActor, actorSlot))
            return;
        position_ = before.position;
    }

    // Horizontal collision (also the fallback for blocked diagonal pushes).

    auto moveAxis = [&](chrono::Vec2f step){
        const auto before = getBounds();
        position_ += step;
        keepInsideBounds(world);
        const auto after = getBounds();
        if (!world.tryMoveActor(before, after, echoActor, actorSlot)){
            position_ = before.position;
        } else if (!echoActor && world.intersectsActiveLaser(after)){
            touchedLaser_ = true;
        }
    };
    moveAxis({movement.x, 0.0f});
    // A lethal contact cannot be undone by the second movement axis.
    if (!touchedLaser_)
        moveAxis({0.0f, movement.y});
}

// World Bounds

void Player::keepInsideBounds(const World &world){
    chrono::Vec2f position = position_;

    chrono::Vec2f size = chrono::Vec2f{BODY_SIZE, BODY_SIZE};

    position.x =
        std::clamp(position.x, 0.0f, std::max(0.0f, float(world.getColumns()) * world.getTileSize() - size.x));

    position.y =
        std::clamp(position.y, 0.0f, std::max(0.0f, float(world.getRows()) * world.getTileSize() - size.y));

    position_ = position;
}
