#pragma once

#include "ResetPolicy.h"
#include "MechanismID.h"

#include <string>
#include <utility>

class GameObject {
    public:
        explicit GameObject(MechanismID id) : id_(std::move(id)){}

        virtual ~GameObject() = default;

        const MechanismID &getID() const{
            return id_;
        }

        // Restore the object to its initial state.
        virtual void reset() = 0;

        virtual ResetPolicy getResetPolicy() const{
            return ResetPolicy::ResetOnRewind;
        }

        // Central lifecycle entry; derived reset() remains a hard reset.
        void resetFor(ResetReason reason){
            if (shouldReset(getResetPolicy(), reason))
                reset();
        }

    private:
        MechanismID id_;
};
