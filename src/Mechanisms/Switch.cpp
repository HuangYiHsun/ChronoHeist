#include "Mechanisms/Switch.h"

#include <algorithm>

// Constructor

Switch::Switch(const SwitchData &data, const chrono::FloatRect &bounds)
    : Trigger(data.id), bounds_(bounds), initiallyActive_(data.initiallyActive), actorFilter_(data.actorFilter),
      resetPolicy_(data.resetPolicy), dataAuthorization_(data.dataAuthorization),
      interactionReach_(std::max(0.0f, data.interactionReach)){
    reset();
}

// State Management

void Switch::reset(){
    active_ = initiallyActive_;
}

bool Switch::isActive() const{
    return active_;
}

const chrono::FloatRect &Switch::getBounds() const{
    return bounds_;
}

// Interaction Detection

bool Switch::isNear(const chrono::FloatRect &actorBounds) const{
    chrono::FloatRect interactionArea({actorBounds.position.x - interactionReach_,

                                       actorBounds.position.y - interactionReach_},
                                      {actorBounds.size.x + interactionReach_ * 2.0f,

                                       actorBounds.size.y + interactionReach_ * 2.0f});

    return interactionArea.findIntersection(bounds_).has_value();
}

void Switch::interact(const std::vector<chrono::FloatRect> &actors){
    // Toggle at most once per simulation tick,
    // even when several actors interact together.

    for (const auto &actor : actors){
        if (accepts(ActorKind::Player) && isNear(actor)){
            active_ = !active_;

            return;
        }
    }
}

// Contextual Interaction Prompt

std::optional<chrono::Vec2f> Switch::getPromptPosition(const chrono::FloatRect &actorBounds) const{
    if (!isNear(actorBounds)){
        return std::nullopt;
    }

    return chrono::Vec2f{bounds_.position.x + bounds_.size.x / 2.0f,

                         bounds_.position.y - 20.0f};
}

std::optional<InteractionTarget> Switch::getInteractionTarget(const chrono::FloatRect &actorBounds) const{
    return getInteractionTargetFor({actorBounds, ActorKind::Player});
}

bool Switch::accepts(ActorKind kind) const{
    switch (actorFilter_){
        case ActorFilter::AnyActor:
            return true;
        case ActorFilter::PlayerOnly:
            return kind == ActorKind::Player;
        case ActorFilter::EchoOnly:
            return kind == ActorKind::Echo;
    }
    return false;
}

void Switch::interactActor(const InteractionActor &actor){
    if (accepts(actor.kind) && isNear(actor.bounds))
        active_ = !active_;
}

std::optional<InteractionTarget> Switch::getInteractionTargetFor(const InteractionActor &actor) const{
    if (!accepts(actor.kind))
        return std::nullopt;
    const auto &actorBounds = actor.bounds;
    const auto prompt = getPromptPosition(actorBounds);
    if (!prompt)
        return std::nullopt;
    return InteractionTarget{bounds_.position + bounds_.size * 0.5f, *prompt};
}
