#pragma once

#include "Trigger.h"
#include "MechanismData.h"

#include <optional>
#include <vector>

class Switch final : public Trigger {
    public:
        Switch(const SwitchData &data, const chrono::FloatRect &bounds);

        void reset() override;

        ResetPolicy getResetPolicy() const override{
            return resetPolicy_;
        }

        void interact(const std::vector<chrono::FloatRect> &actors) override;

        bool isActive() const override;

        ActorFilter getActorFilter() const{
            return actorFilter_;
        }

        SignalVisualKind getSignalVisualKind() const override{
            return dataAuthorization_ ? SignalVisualKind::DataAuthorization : SignalVisualKind::Switch;
        }

        std::optional<InteractionTarget>
        getInteractionTarget(const chrono::FloatRect &actorBounds) const override;

        std::optional<InteractionTarget> getInteractionTargetFor(const InteractionActor &actor) const override;

        void interactActor(const InteractionActor &actor) override;

        bool isNear(const chrono::FloatRect &actorBounds) const;

        const chrono::FloatRect &getBounds() const;

        std::optional<chrono::Vec2f> getPromptPosition(const chrono::FloatRect &actorBounds) const;

    private:
        chrono::FloatRect bounds_;

        bool initiallyActive_ = false;

        bool active_ = false;

        ActorFilter actorFilter_;
        ResetPolicy resetPolicy_;
        bool dataAuthorization_ = false;

        bool accepts(ActorKind kind) const;

        float interactionReach_ = 18.0f;
};
