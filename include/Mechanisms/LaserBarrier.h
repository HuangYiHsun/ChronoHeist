#pragma once
#include "Mechanism.h"
#include "MechanismData.h"

class LaserBarrier final : public Mechanism {
    public:
        LaserBarrier(const LaserBarrierData &data, std::vector<chrono::FloatRect> bounds);
        void reset() override;
        // The control request enables the emitter, not necessarily the beam.
        void setActive(bool enabled) override;
        bool isActive() const override;
        void advanceTick() override;
        bool intersectsActiveBeam(const chrono::FloatRect &bounds) const;

        LaserMode getMode() const{
            return data_.mode;
        }

        int getPhaseTicks() const{
            return phase_;
        }

        int getActiveTicks() const{
            return data_.activeTicks;
        }

        int getInactiveTicks() const{
            return data_.inactiveTicks;
        }

        bool isBypassed() const{
            return !enabled_;
        }

        int getTicksUntilPhaseChange() const;
        bool isWarning() const;

        struct BeamSpan {
                chrono::FloatRect area;
                bool vertical;
        };

        const std::vector<BeamSpan> &getBeamSpans() const{
            return spans_;
        }

        // Visual-only transition age; hazard state always comes from isActive().
        int getTransitionTicks() const{
            return transitionTicks_;
        }

        const std::vector<chrono::FloatRect> &getBounds() const{
            return bounds_;
        }

    private:
        LaserBarrierData data_;
        std::vector<chrono::FloatRect> bounds_;
        std::vector<BeamSpan> spans_;
        void buildBeamSpans();
        void noteVisualTransition(bool wasActive);
        int transitionTicks_ = 10;
        bool controlInitialized_ = false;
        int phase_ = 0;
        bool enabled_ = true;
};
