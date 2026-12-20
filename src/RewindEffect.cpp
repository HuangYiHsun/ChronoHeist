#include "RewindEffect.h"

#include <algorithm>
#include <cmath>
#include <utility>

RewindPose RewindPose::capture(const Player &player, chrono::Color tint, std::size_t echoId){
    return {player.getBounds(), player.getFacing(), player.isMoving(), player.getWalkFrame(), tint, echoId};
}

void RewindEffect::begin(std::vector<RewindPose> before, std::vector<RewindPose> after, float duration){
    clear();
    if (!std::isfinite(duration) || duration <= 0.0f)
        return;
    before_ = std::move(before);
    after_ = std::move(after);
    duration_ = remaining_ = duration;
}

void RewindEffect::update(float deltaTime){
    if (!isActive() || !std::isfinite(deltaTime) || deltaTime <= 0.0f)
        return;
    remaining_ = std::max(0.0f, remaining_ - deltaTime);
    if (!isActive())
        clear();
}

void RewindEffect::clear(){
    before_.clear();
    after_.clear();
    duration_ = remaining_ = 0.0f;
}

float RewindEffect::progress() const{
    return isActive() ? std::clamp(1.0f - remaining_ / duration_, 0.0f, 1.0f) : 1.0f;
}

float RewindEffect::reconstruction() const{
    // Start partially visible for immediate control; complete within 0.23 seconds.
    if (!isActive())
        return -1.0f;
    const float t = std::clamp(progress() / 0.52f, 0.0f, 1.0f);
    if (t >= 1.0f)
        return -1.0f;
    return 0.40f + 0.60f * t;
}
