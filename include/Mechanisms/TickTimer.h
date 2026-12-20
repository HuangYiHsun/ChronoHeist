#pragma once

#include <stdexcept>

// Simulation-only countdown. Never advance this from render or actor queries.
// A duration of N expires on the Nth subsequent call to advanceTick().
class TickTimer {
    public:
        // Restart or start the countdown. Zero is an immediately inactive timer.
        // Negative durations are rejected without altering existing state.
        void start(int ticks){
            if (ticks < 0)
                throw std::invalid_argument("Negative timer duration");
            remaining_ = ticks;
        }

        void reset() noexcept{
            remaining_ = 0;
        }

        bool isRunning() const noexcept{
            return remaining_ > 0;
        }

        int remainingTicks() const noexcept{
            return remaining_;
        }

        // True only on the transition from running to expired; no underflow.
        bool advanceTick() noexcept{
            if (!isRunning())
                return false;
            return --remaining_ == 0;
        }

    private:
        int remaining_ = 0;
};
