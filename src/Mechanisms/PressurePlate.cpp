#include "Mechanisms/PressurePlate.h"

// Constructor

PressurePlate::PressurePlate(const PressurePlateData &data, const chrono::FloatRect &bounds)
    : Trigger(data.id), bounds_(bounds), actorFilter_(data.actorFilter), acceptsCrates_(data.acceptsCrates){
    reset();
}

// State Management

void PressurePlate::reset(){
    active_ = false;
}

bool PressurePlate::isActive() const{
    return active_;
}

const chrono::FloatRect &PressurePlate::getBounds() const{
    return bounds_;
}

PlateActorFilter PressurePlate::getActorFilter() const{
    return actorFilter_;
}

// Actor Detection

void PressurePlate::update(const ActorContext &actors){
    switch (actorFilter_){
        case PlateActorFilter::AnyActor:

            active_ =
                actors.anyActorIntersects(bounds_) || (acceptsCrates_ && actors.anyCrateIntersects(bounds_));

            break;

        case PlateActorFilter::PlayerOnly:

            active_ = actors.playerIntersects(bounds_);

            break;

        case PlateActorFilter::EchoOnly:

            active_ = actors.anyEchoIntersects(bounds_);

            break;
    }
}
