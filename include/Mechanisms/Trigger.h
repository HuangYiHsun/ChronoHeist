#pragma once

#include "GameObject.h"
#include "ActorContext.h"

#include <vector>
#include <optional>

enum class SignalVisualKind { Generic, PressurePlate, Switch, TimedSwitch, SequenceLock, DataAuthorization };

struct InteractionTarget {
        chrono::Vec2f center;
        chrono::Vec2f promptPosition;
};

class Trigger : public GameObject {
    public:
        using GameObject::GameObject;

        virtual ~Trigger() = default;

        virtual SignalVisualKind getSignalVisualKind() const{
            return SignalVisualKind::Generic;
        }

        // Current output signal.
        virtual bool isActive() const = 0;

        // Evaluate continuous actor-based conditions.
        //
        // This function may be called multiple times
        // during one fixed simulation tick.
        virtual void update(const ActorContext &actors){
            (void)actors;
        }

        // Pure query: return a target only when this actor can interact.
        virtual std::optional<InteractionTarget>
        getInteractionTarget(const chrono::FloatRect &actorBounds) const{
            (void)actorBounds;
            return std::nullopt;
        }

        virtual std::optional<InteractionTarget> getInteractionTargetFor(const InteractionActor &actor) const{
            return getInteractionTarget(actor.bounds);
        }

        virtual void interactActor(const InteractionActor &actor){
            interact({actor.bounds});
        }

        // Process discrete interaction events.
        //
        // Called at most once per tick, only for the selected target.
        virtual void interact(const std::vector<chrono::FloatRect> &actors){
            (void)actors;
        }

        // Advance time-dependent state.
        //
        // This function should be called exactly once
        // per fixed simulation tick.
        virtual void advanceTick(){}
};
