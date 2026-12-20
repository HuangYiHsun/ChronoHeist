#pragma once

#include <optional>

enum class EchoOverflowPolicy { RejectNew, ReplaceOldest };

// Per-level runtime configuration; enforced by timeline and Echo managers.
// One simulation tick is 1/60 second.
struct LevelTemporalRules {
        static constexpr int DEFAULT_LOOP_TICKS = 1200;
        static constexpr int DEFAULT_MAX_ECHOES = 12;
        // Keep the existing recording and Echo resource budgets for now.
        static constexpr int MAX_LOOP_TICKS = DEFAULT_LOOP_TICKS;
        static constexpr int MAX_ECHOES = DEFAULT_MAX_ECHOES;

        int loopTicks = DEFAULT_LOOP_TICKS;
        // Zero disables Echo creation independently of overflow policy.
        int maxEchoes = DEFAULT_MAX_ECHOES;
        // nullopt: unlimited; zero: no rewinds. Applies to manual and automatic rewinds.
        std::optional<int> maxRewinds = std::nullopt;
        // Legacy levels retain existing recordings when full.
        EchoOverflowPolicy overflowPolicy = EchoOverflowPolicy::RejectNew;
};
