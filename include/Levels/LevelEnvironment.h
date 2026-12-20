#pragma once
#include "Core/Types.h"

#include <cstdint>
#include <optional>
#include <vector>

enum class EnvironmentTheme { Industrial, Cold, Warm };

struct SceneProp {
        chrono::Vec2i tile;
        int variant = 0;

        bool operator==(const SceneProp &other) const{
            return tile == other.tile && variant == other.variant;
        }
};

struct LevelEnvironmentData {
        EnvironmentTheme theme = EnvironmentTheme::Industrial;
        std::optional<std::uint32_t> seed;
        // Percent of eligible exposed interior wall faces; never affects collisions.
        int propDensity = 8;
        std::vector<SceneProp> fixedProps;
};
struct LevelData;
std::uint32_t sceneHash(std::uint32_t x, std::uint32_t y, std::uint32_t seed);
std::uint32_t levelSceneSeed(const LevelData &level);
std::vector<SceneProp> buildSceneProps(const LevelData &level);
void validateEnvironment(const LevelData &level);
chrono::Color environmentFloorTint(EnvironmentTheme theme);
