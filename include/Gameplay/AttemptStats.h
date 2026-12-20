#pragma once
#include "LevelID.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

namespace chrono {
    // Produced only by a completed simulation attempt; reset on entry/restart.
    struct AttemptStats {
            LevelID level;
            int rewinds = 0;
            std::size_t peakEchoes = 0;
            std::set<std::string> intel;
            std::uint64_t simulationTicks = 0;
            std::size_t objectivesCompleted = 0, objectivesTotal = 0;

            int timelinesUsed() const{
                return rewinds + 1;
            }
    };
    enum class GameplayAward { RewindClear, EchoTeam, NoRewind };
}
