#pragma once
#include "Mechanisms/MechanismData.h"
#include "Mechanisms/SignalRegistry.h"

#include <algorithm>
#include <stdexcept>
#include <set>

// Register all derived signals first, validate references, then topologically
// order modules. A latch is not an exception to the no-cycle rule.
inline std::vector<SignalModuleData> registerSignalGraph(SignalRegistry &registry,
                                                         const std::vector<SignalModuleData> &modules){
    std::set<MechanismID> pending;
    for (const auto &m : modules){
        registry.registerSignal(m.id, false);
        pending.insert(m.id);
    }
    for (const auto &m : modules)
        registry.validate(m.condition);
    std::vector<SignalModuleData> ordered;
    while (!pending.empty()){
        const SignalModuleData *next = nullptr;
        for (const auto &m : modules){
            if (!pending.count(m.id))
                continue;
            const bool ready = std::none_of(m.condition.inputs.begin(), m.condition.inputs.end(),
                                            [&](const auto &i){ return pending.count(i.source) != 0; });
            if (ready && (!next || m.id < next->id))
                next = &m;
        }
        if (!next)
            throw std::invalid_argument("Cyclic signal module dependency.");
        ordered.push_back(*next);
        pending.erase(next->id);
    }
    return ordered;
}
