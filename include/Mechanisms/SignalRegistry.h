#pragma once

#include "LogicCondition.h"

#include <unordered_set>
#include <cstddef>

class SignalRegistry{
    public:
        // Register a unique object ID.
        void registerObject(const MechanismID &id);

        // Register a signal-producing object.
        void registerSignal(const MechanismID &id, bool initialValue = false);

        // Check registered object IDs.
        bool hasObject(const MechanismID &id) const;

        // Check registered signal sources.
        bool hasSignal(const MechanismID &id) const;

        // Update an existing signal.
        void setSignal(const MechanismID &id, bool value);

        // Read an existing signal.
        bool getSignal(const MechanismID &id) const;

        // Validate a control condition.
        void validate(const LogicCondition &condition) const;

        // Evaluate a control condition.
        bool evaluate(const LogicCondition &condition) const;

        // Remove all IDs and signals.
        void clear();

        std::size_t getSignalCount() const;

        std::size_t getObjectCount() const;

        // Read-only access for debugging.
        const SignalTable &getSignals() const;

    private:
        std::unordered_set<MechanismID> objectIDs_;

        SignalTable signals_;
};
