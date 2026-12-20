#include "Mechanisms/SignalRegistry.h"

#include <stdexcept>

// Object Registration

void SignalRegistry::registerObject(const MechanismID &id){
    if (id.empty()){
        throw std::invalid_argument("Mechanism ID cannot be empty.");
    }

    if (!objectIDs_.insert(id).second){
        throw std::invalid_argument("Duplicate mechanism ID: " + id);
    }
}

bool SignalRegistry::hasObject(const MechanismID &id) const{
    return objectIDs_.find(id) != objectIDs_.end();
}

// Signal Registration

void SignalRegistry::registerSignal(const MechanismID &id, bool initialValue){
    registerObject(id);

    try{
        signals_.emplace(id, initialValue);
    } catch (...){
        objectIDs_.erase(id);

        throw;
    }
}

bool SignalRegistry::hasSignal(const MechanismID &id) const{
    return signals_.find(id) != signals_.end();
}

// Signal Access

void SignalRegistry::setSignal(const MechanismID &id, bool value){
    auto it = signals_.find(id);

    if (it == signals_.end()){
        throw std::invalid_argument("Cannot update unknown signal: " + id);
    }

    it->second = value;
}

bool SignalRegistry::getSignal(const MechanismID &id) const{
    const auto it = signals_.find(id);

    if (it == signals_.end()){
        throw std::invalid_argument("Cannot read unknown signal: " + id);
    }

    return it->second;
}

// Logic Evaluation

void SignalRegistry::validate(const LogicCondition &condition) const{
    condition.validate(signals_);
}

bool SignalRegistry::evaluate(const LogicCondition &condition) const{
    return condition.evaluate(signals_);
}

// Registry Management

void SignalRegistry::clear(){
    signals_.clear();

    objectIDs_.clear();
}

std::size_t SignalRegistry::getSignalCount() const{
    return signals_.size();
}

std::size_t SignalRegistry::getObjectCount() const{
    return objectIDs_.size();
}

const SignalTable &SignalRegistry::getSignals() const{
    return signals_;
}
