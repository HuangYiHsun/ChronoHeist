#include "Mechanisms/SequenceLock.h"

#include <stdexcept>

SequenceLock::SequenceLock(const SequenceLockData &data, const chrono::FloatRect &bounds)
    : Trigger(data.id), data_(data), bounds_(bounds){
    if (!isValidSequenceLockData(data))
        throw std::invalid_argument("Invalid sequence: " + data.id);
    for (const auto &source : data_.sequence)
        previous_.emplace(source, false);
}

void SequenceLock::reset(){
    progress_ = 0;
    error_ = false;
    for (auto &entry : previous_)
        entry.second = false;
}

void SequenceLock::baseline(const SignalRegistry &registry){
    for (auto &entry : previous_)
        entry.second = registry.getSignal(entry.first);
}

void SequenceLock::sampleTick(const SignalRegistry &registry){
    const MechanismID *rising = nullptr;
    std::size_t count = 0;
    for (auto &entry : previous_){
        const bool current = registry.getSignal(entry.first);
        if (current && !entry.second){
            rising = &entry.first;
            ++count;
        }
        entry.second = current;
    }
    if (isActive() || count == 0)
        return;
    // Ambiguous simultaneous edges are rejected rather than arbitrarily ordered.
    if (count != 1 || *rising != data_.sequence[progress_]){
        progress_ = 0;
        error_ = true;
        return;
    }
    ++progress_;
    error_ = false;
}
