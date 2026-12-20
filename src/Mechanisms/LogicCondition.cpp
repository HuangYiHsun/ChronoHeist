#include "Mechanisms/LogicCondition.h"

#include <stdexcept>

namespace {
    // Read One Signal

    bool readSignal(const SignalInput &input, const SignalTable &signals){
        const auto it = signals.find(input.source);

        if (it == signals.end()){
            throw std::invalid_argument("Unknown signal source: " + input.source);
        }

        const bool value = it->second;

        return input.inverted ? !value : value;
    }

} // namespace

// Validation

void LogicCondition::validate(const SignalTable &signals) const{
    // Validate the logic type and input count.
    switch (type){
        case LogicType::Direct:
        case LogicType::Not:

            if (inputs.size() != 1){
                throw std::invalid_argument("DIRECT / NOT requires exactly one input.");
            }

            break;

        case LogicType::Threshold:
            if (threshold == 0 || threshold > inputs.size())
                throw std::invalid_argument("Threshold outside input count.");
            break;
        case LogicType::Xor:
        case LogicType::And:
        case LogicType::Or:

            if (inputs.empty()){
                throw std::invalid_argument("AND / OR requires at least one input.");
            }

            break;

        default:

            throw std::invalid_argument("Unknown logic type.");
    }

    // Every input must reference an existing signal.
    for (const auto &input : inputs){
        if (input.source.empty()){
            throw std::invalid_argument("Signal source ID cannot be empty.");
        }

        if (signals.find(input.source) == signals.end()){
            throw std::invalid_argument("Unknown signal source: " + input.source);
        }
    }
}

// Evaluation

bool LogicCondition::evaluate(const SignalTable &signals) const{
    validate(signals);

    switch (type){
        case LogicType::Not:
            return !readSignal(inputs.front(), signals);
        case LogicType::Xor:
        case LogicType::Threshold: {
            std::size_t count = 0;
            for (const auto &input : inputs)
                if (readSignal(input, signals))
                    ++count;
            return type == LogicType::Xor ? count % 2 != 0 : count >= threshold;
        }

            // DIRECT / NOT

        case LogicType::Direct:

            return readSignal(inputs.front(), signals);

            // AND

        case LogicType::And:

            for (const auto &input : inputs){
                if (!readSignal(input, signals)){
                    return false;
                }
            }

            return true;

            // OR

        case LogicType::Or:

            for (const auto &input : inputs){
                if (readSignal(input, signals)){
                    return true;
                }
            }

            return false;
    }

    throw std::logic_error("Invalid logic condition.");
}
