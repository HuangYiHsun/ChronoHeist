#pragma once

enum class ResetReason { Rewind, LevelRestart };

enum class ResetPolicy { ResetOnRewind, PersistAcrossRewinds };

constexpr bool shouldReset(ResetPolicy policy, ResetReason reason){
    return reason != ResetReason::Rewind || policy != ResetPolicy::PersistAcrossRewinds;
}
