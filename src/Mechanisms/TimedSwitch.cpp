#include "Mechanisms/TimedSwitch.h"

#include <stdexcept>
#include <algorithm>
#include <cmath>

TimedSwitch::TimedSwitch(const TimedSwitchData &data, const chrono::FloatRect &bounds)
    : Trigger(data.id), data_(data), bounds_(bounds){
    if (!isValidTimedSwitchData(data))
        throw std::invalid_argument("Invalid timed relay configuration: " + data.id);
}

std::optional<InteractionTarget> TimedSwitch::getInteractionTarget(const chrono::FloatRect &bounds) const{
    return getInteractionTargetFor({bounds, ActorKind::Player});
}

std::optional<InteractionTarget> TimedSwitch::getInteractionTargetFor(const InteractionActor &actor) const{
    if (data_.actorFilter == ActorFilter::PlayerOnly && actor.kind != ActorKind::Player)
        return std::nullopt;
    if (data_.actorFilter == ActorFilter::EchoOnly && actor.kind != ActorKind::Echo)
        return std::nullopt;
    if (isActive() && !data_.retriggerable)
        return std::nullopt;
    const float reach = data_.interactionReach;
    const chrono::FloatRect area({actor.bounds.position.x - reach, actor.bounds.position.y - reach},
                                 {actor.bounds.size.x + 2 * reach, actor.bounds.size.y + 2 * reach});
    if (!area.findIntersection(bounds_))
        return std::nullopt;
    const auto center = bounds_.position + bounds_.size * 0.5f;
    return InteractionTarget{center, {center.x, bounds_.position.y - 20.f}};
}

void TimedSwitch::interactActor(const InteractionActor &actor){
    if (getInteractionTargetFor(actor))
        timer_.start(data_.durationTicks);
}

void TimedSwitch::interact(const std::vector<chrono::FloatRect> &actors){
    for (const auto &bounds : actors){
        const InteractionActor actor{bounds, ActorKind::Player};
        if (getInteractionTargetFor(actor)){
            interactActor(actor);
            return;
        }
    }
}
