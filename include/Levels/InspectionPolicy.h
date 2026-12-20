#pragma once
#include <cstddef>
#include <string>
#include <optional>

// A presentation policy only: never modifies the signal registry or simulation.
enum class InspectionPolicy { Full, Partial, Restricted };

inline bool validInspectionPolicy(InspectionPolicy policy){
    return policy == InspectionPolicy::Full || policy == InspectionPolicy::Partial ||
           policy == InspectionPolicy::Restricted;
}

inline InspectionPolicy resolveInspectionPolicy(int chapter, std::optional<InspectionPolicy> configured = {}){
    return configured.value_or(chapter == 0 || chapter == 99 ? InspectionPolicy::Full
                                                             : InspectionPolicy::Partial);
}

inline bool revealsLogic(InspectionPolicy policy){
    return policy == InspectionPolicy::Full;
}

inline bool revealsChannels(InspectionPolicy policy){
    return policy != InspectionPolicy::Restricted;
}

inline std::size_t visibleChannelCount(InspectionPolicy policy, std::size_t total){
    return revealsChannels(policy) ? total : 0;
}

inline std::string inspectionChannelName(InspectionPolicy policy, std::size_t index,
                                         const std::string &fullName){
    if (policy == InspectionPolicy::Full)
        return fullName;
    if (policy == InspectionPolicy::Restricted)
        return {};
    return std::string("CHANNEL ") + (index < 9 ? "0" : "") + std::to_string(index + 1);
}
