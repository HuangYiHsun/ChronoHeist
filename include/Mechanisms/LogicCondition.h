#pragma once

#include "MechanismID.h"

#include <vector>
#include <unordered_map>

// Logic Types

enum class LogicType { Direct, And, Or, Xor, Not, Threshold };

inline const char *logicTypeName(LogicType type){
    switch (type){
        case LogicType::Direct:
            return "DIRECT";
        case LogicType::And:
            return "AND";
        case LogicType::Or:
            return "OR";
        case LogicType::Xor:
            return "XOR";
        case LogicType::Not:
            return "NOT";
        case LogicType::Threshold:
            return "THRESHOLD";
    }
    return "UNKNOWN";
}

// Signal Input

struct SignalInput {
        MechanismID source;

        bool inverted = false;
};

// Signal Table

using SignalTable = std::unordered_map<MechanismID, bool>;

// Logic Condition

struct LogicCondition {
        LogicType type = LogicType::Direct;

        std::vector<SignalInput> inputs;
        std::size_t threshold = 1; // Used only by Threshold.

        // Evaluate the condition using current signals.
        bool evaluate(const SignalTable &signals) const;

        // Validate input count and signal references.
        void validate(const SignalTable &signals) const;
};
