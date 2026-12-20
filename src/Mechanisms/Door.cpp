#include "Mechanisms/Door.h"

#include <stdexcept>
#include <utility>

// Constructor

Door::Door(const DoorData &data, std::vector<chrono::FloatRect> bounds)
    : Mechanism(data.id), bounds_(std::move(bounds)), condition_(data.condition), style_(data.style){
    if (bounds_.empty()){
        throw std::invalid_argument("Door must occupy at least one tile: " + getID());
    }

    reset();
}

// State Management

void Door::reset(){
    open_ = false;
}

void Door::setActive(bool active){
    open_ = active;
}

bool Door::isActive() const{
    return open_;
}

bool Door::isOpen() const{
    return open_;
}

// Configuration

const LogicCondition &Door::getCondition() const{
    return condition_;
}

const std::vector<chrono::FloatRect> &Door::getBounds() const{
    return bounds_;
}

DoorStyle Door::getStyle() const{
    return style_;
}

// Collision Detection

bool Door::isBlocked(const chrono::FloatRect &bounds) const{
    if (open_){
        return false;
    }

    for (const auto &door : bounds_){
        if (bounds.findIntersection(door).has_value()){
            return true;
        }
    }

    return false;
}
