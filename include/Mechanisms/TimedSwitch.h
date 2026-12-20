#pragma once

#include "MechanismData.h"
#include "Trigger.h"
#include "TickTimer.h"

class TimedSwitch final : public Trigger {
    public:
        TimedSwitch(const TimedSwitchData &data, const chrono::FloatRect &bounds);

        void reset() override{
            timer_.reset();
        }

        ResetPolicy getResetPolicy() const override{
            return data_.resetPolicy;
        }

        bool isActive() const override{
            return timer_.isRunning();
        }

        SignalVisualKind getSignalVisualKind() const override{
            return SignalVisualKind::TimedSwitch;
        }

        void advanceTick() override{
            timer_.advanceTick();
        }

        int getRemainingTicks() const{
            return timer_.remainingTicks();
        }

        int getDurationTicks() const{
            return data_.durationTicks;
        }

        const chrono::FloatRect &getBounds() const{
            return bounds_;
        }

        ActorFilter getActorFilter() const{
            return data_.actorFilter;
        }

        bool isRetriggerable() const{
            return data_.retriggerable;
        }

        std::optional<InteractionTarget> getInteractionTarget(const chrono::FloatRect &bounds) const override;
        std::optional<InteractionTarget> getInteractionTargetFor(const InteractionActor &actor) const override;
        void interactActor(const InteractionActor &actor) override;
        void interact(const std::vector<chrono::FloatRect> &actors) override;

    private:
        TimedSwitchData data_;
        chrono::FloatRect bounds_;
        TickTimer timer_;
};
