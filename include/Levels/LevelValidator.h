#pragma once

#include "LevelData.h"

class LevelValidator {
    public:
        // Throws std::invalid_argument with level and object context.
        static void validate(const LevelData &level);
};
