#include "Levels/LevelEnvironment.h"
#include "LevelData.h"

#include <set>
#include <stdexcept>
#include <utility>

std::uint32_t sceneHash(std::uint32_t x, std::uint32_t y, std::uint32_t seed){
    std::uint32_t v = x * 374761393u + y * 668265263u + seed * 2246822519u;
    v = (v ^ (v >> 13u)) * 1274126177u;
    return v ^ (v >> 16u);
}

std::uint32_t levelSceneSeed(const LevelData &level){
    // Preserve the first three tutorial layouts unless explicitly authored.
    return level.environment.seed.value_or(level.chapter == 0 ? 0u : sceneHash(level.chapter, level.id, 2026u));
}

namespace {
    using Tiles = std::set<std::pair<int, int>>;

    struct PropSites {
            Tiles walls, devices;

            explicit PropSites(const LevelData &level){
                for (auto p : level.walls)
                    walls.emplace(p.x, p.y);
                for (const auto &s : level.switches)
                    devices.emplace(s.tile.x, s.tile.y);
                for (const auto &s : level.timedSwitches)
                    devices.emplace(s.tile.x, s.tile.y);
                for (const auto &s : level.sequenceLocks)
                    devices.emplace(s.tile.x, s.tile.y);
            }

            bool eligible(const LevelData &l, chrono::Vec2i p) const{
                return p.x > 0 && p.y > 0 && p.x < l.columns - 1 && p.y < l.rows - 1 &&
                       walls.count({p.x, p.y}) && !walls.count({p.x, p.y + 1}) && !devices.count({p.x, p.y});
            }
    };
}

void validateEnvironment(const LevelData &level){
    const auto &e = level.environment;
    if (e.theme != EnvironmentTheme::Industrial && e.theme != EnvironmentTheme::Cold &&
        e.theme != EnvironmentTheme::Warm)
        throw std::invalid_argument("Invalid environment theme");
    if (e.propDensity < 0 || e.propDensity > 100)
        throw std::invalid_argument("Invalid prop density");
    const PropSites sites(level);
    Tiles fixed;
    for (const auto &p : e.fixedProps){
        if (p.variant < 0 || p.variant > 3 || !sites.eligible(level, p.tile) ||
            !fixed.emplace(p.tile.x, p.tile.y).second)
            throw std::invalid_argument("Invalid or duplicate fixed wall prop");
    }
}

std::vector<SceneProp> buildSceneProps(const LevelData &level){
    validateEnvironment(level);
    const PropSites sites(level);
    auto result = level.environment.fixedProps;
    Tiles fixed;
    for (const auto &p : result)
        fixed.emplace(p.tile.x, p.tile.y);
    const auto seed = levelSceneSeed(level);
    // Iterate existing walls rather than scanning the entire map.
    for (auto [x, y] : sites.walls){
        if (!sites.eligible(level, {x, y}) || fixed.count({x, y}))
            continue;
        if (sceneHash(x, y, seed + 701u) % 100u < static_cast<unsigned>(level.environment.propDensity))
            result.push_back({{x, y}, static_cast<int>(sceneHash(x, y, seed + 702u) % 4u)});
    }
    return result;
}

chrono::Color environmentFloorTint(EnvironmentTheme theme){
    switch (theme){
        case EnvironmentTheme::Cold:
            return {190, 220, 255};
        case EnvironmentTheme::Warm:
            return {255, 220, 182};
        default:
            return {255, 255, 255};
    }
}
