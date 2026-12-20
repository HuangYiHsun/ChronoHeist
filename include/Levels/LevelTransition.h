#pragma once
#include "LevelID.h"

#include <string>
#include <optional>

namespace chrono {
    enum class Ending { A, B, C, D };
}

struct LevelTransitionData {
        // Opaque narrative IDs, not text or executable actions.
        std::string entryCue;
        std::string completionCue;
};
enum class LevelLifecycleKind { Entered, Restarted, Completed };

struct LevelLifecycleNotice {
        LevelLifecycleKind kind;
        LevelID level;
        std::string cue;
};
