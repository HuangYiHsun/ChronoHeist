#pragma once

#include "Trigger.h"
#include "MechanismData.h"

class PressurePlate final : public Trigger {
    public:
        PressurePlate(const PressurePlateData &data, const chrono::FloatRect &bounds);

        void reset() override;

        void update(const ActorContext &actors) override;

        bool isActive() const override;

        SignalVisualKind getSignalVisualKind() const override{
            return SignalVisualKind::PressurePlate;
        }

        const chrono::FloatRect &getBounds() const;

        PlateActorFilter getActorFilter() const;

        bool acceptsCrates() const{
            return acceptsCrates_;
        }

    private:
        chrono::FloatRect bounds_;

        PlateActorFilter actorFilter_;

        bool acceptsCrates_ = false;
        bool active_ = false;
};
