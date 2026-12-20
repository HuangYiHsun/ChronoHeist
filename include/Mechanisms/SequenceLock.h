#pragma once
#include "MechanismData.h"
#include "Trigger.h"
#include "SignalRegistry.h"

#include <cstddef>
#include <map>

// Samples a stable set of ordinary trigger outputs once per simulation tick.
// No dependence on actor order, trigger registration order or render frames.
class SequenceLock final : public Trigger {
    public:
        SequenceLock(const SequenceLockData &data, const chrono::FloatRect &bounds);
        void reset() override;

        bool isActive() const override{
            return progress_ == data_.sequence.size();
        }

        SignalVisualKind getSignalVisualKind() const override{
            return SignalVisualKind::SequenceLock;
        }

        void baseline(const SignalRegistry &registry);
        void sampleTick(const SignalRegistry &registry);

        const chrono::FloatRect &getBounds() const{
            return bounds_;
        }

        const std::vector<MechanismID> &getSequence() const{
            return data_.sequence;
        }

        std::size_t getProgress() const{
            return progress_;
        }

        bool hasError() const{
            return error_;
        }

    private:
        SequenceLockData data_;
        chrono::FloatRect bounds_;
        std::map<MechanismID, bool> previous_;
        std::size_t progress_ = 0;
        bool error_ = false;
};
