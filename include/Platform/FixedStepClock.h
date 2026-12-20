#pragma once

#include <algorithm>
#include <cmath>

namespace chrono {
    // Timer events only wake the platform. Elapsed monotonic time determines the
    // number of fixed simulation ticks; queued timer events cannot double-count time.
    class FixedStepClock {
        public:
            static constexpr double stepSeconds = 1.0 / 60.0;
            static constexpr double maxFrameSeconds = 0.25;
            static constexpr int maxSteps = 15;

            int advance(double elapsedSeconds){
                if (!std::isfinite(elapsedSeconds) || elapsedSeconds <= 0.0)
                    return 0;
                remainder_ += std::min(elapsedSeconds, maxFrameSeconds);
                int count = 0;
                while (count < maxSteps && remainder_ + 1e-12 >= stepSeconds){
                    remainder_ = std::max(0.0, remainder_ - stepSeconds);
                    ++count;
                }
                return count;
            }

            void reset(){
                remainder_ = 0.0;
            }

        private:
            double remainder_ = 0.0;
    };

} // namespace chrono
