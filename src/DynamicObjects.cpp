#include "DynamicObjects.h"

#include <algorithm>

MovingBarrier::MovingBarrier(const MovingBarrierData &data, int tileSize)
    : data_(data), start_{{float(data.start.x) * tileSize, float(data.start.y) * tileSize},
                          {float(data.size.x) * tileSize, float(data.size.y) * tileSize}},
      displacement_{float(data.end.x - data.start.x) * tileSize, float(data.end.y - data.start.y) * tileSize} {}

chrono::FloatRect MovingBarrier::at(int tick) const{
    return {start_.position + displacement_ * (float(tick) / data_.travelTicks), start_.size};
}

int MovingBarrier::nextProgress(bool signal) const{
    if (data_.mode == MovingBarrierMode::SignalControlled)
        return std::clamp(progress_ + (signal ? 1 : -1), 0, data_.travelTicks);
    if (data_.mode == MovingBarrierMode::Hybrid && !signal)
        return progress_;
    return std::clamp(progress_ + direction_, 0, data_.travelTicks);
}

void MovingBarrier::advance(int next, bool blocked){
    blocked_ = blocked;
    moving_ = !blocked && next != progress_;
    if (!moving_)
        return;
    progress_ = next;
    if (progress_ == data_.travelTicks)
        direction_ = -1;
    else if (progress_ == 0)
        direction_ = 1;
}

PassageGate::PassageGate(const PassageGateData &data, int tileSize) : data_(data){
    auto lo = data.tiles.front(), hi = lo;
    for (auto t : data.tiles){
        lo.x = std::min(lo.x, t.x);
        lo.y = std::min(lo.y, t.y);
        hi.x = std::max(hi.x, t.x);
        hi.y = std::max(hi.y, t.y);
    }
    const float size = float(tileSize);
    bounds_ = {{lo.x * size, lo.y * size}, {(hi.x - lo.x + 1) * size, (hi.y - lo.y + 1) * size}};
}

bool PassageGate::permits(const chrono::FloatRect &before, const chrono::FloatRect &after,
                          const chrono::FloatRect &sweptBounds, bool echoActor) const{
    if (!bounds_.findIntersection(sweptBounds))
        return true;
    if (data_.kind == PassageKind::PlayerOnly)
        return !echoActor;
    if (data_.kind == PassageKind::EchoOnly)
        return echoActor;
    const auto d = passageDirection(data_.kind), step = after.position - before.position;
    const float forward = d.x * step.x + d.y * step.y;
    // Axis movement: no reverse motion inside/through the gate. Allow
    // sideways adjustment after entry, but never sideways entry from outside.
    return forward > 0.f || (forward == 0.f && bounds_.findIntersection(before).has_value());
}

void PassageGate::beginTick(){
    deniedThisTick_ = false;
    if (feedbackTicks_ > 0 && --feedbackTicks_ == 0)
        feedback_ = PassageFeedback::Idle;
}

void PassageGate::resetFeedback(){
    feedback_ = PassageFeedback::Idle;
    feedbackTicks_ = 0;
    deniedThisTick_ = false;
}

void PassageGate::notePassage(bool granted){
    if (!isDirectional(data_.kind))
        return;
    // A denial wins over a grant within one simulation tick, irrespective
    // of the order in which the player and Echoes were processed.
    if (granted && deniedThisTick_)
        return;
    if (!granted)
        deniedThisTick_ = true;
    feedback_ = granted ? PassageFeedback::Granted : PassageFeedback::Denied;
    feedbackTicks_ = feedbackDuration;
}
