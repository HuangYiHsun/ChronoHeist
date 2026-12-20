#pragma once

#include "GameObject.h"
#include "Core/Types.h"

class Mechanism : public GameObject {
    public:
        using GameObject::GameObject;

        virtual ~Mechanism() = default;

        // Apply the evaluated control signal.
        virtual void setActive(bool active) = 0;

        // Return the current control state.
        virtual bool isActive() const = 0;

        // Return whether this mechanism blocks
        // the supplied collision bounds.
        //
        // Non-solid mechanisms may keep the
        // default implementation.
        virtual bool isBlocked(const chrono::FloatRect &bounds) const{
            (void)bounds;

            return false;
        }

        // Advance animation or time-dependent behavior.
        // Called once per fixed simulation tick.
        virtual void advanceTick(){}
};
