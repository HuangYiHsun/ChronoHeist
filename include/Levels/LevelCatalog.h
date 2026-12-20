#pragma once

#include "LevelData.h"
#include "LevelID.h"

#include <string>
#include <vector>
#include <map>

struct ChapterData {
        int id;
        std::string name;
};

struct LevelCatalogData {
        std::vector<ChapterData> chapters;
        std::vector<LevelData> levels;
        // Four alternate maps share the logical 9-3 ID; never add duplicate catalog rows.
        std::map<chrono::Ending, LevelData> finaleVariants;
};

class LevelCatalog {
    public:
        static constexpr int developerLabCount = 21;
        static LevelCatalogData create(bool developer = false);
        static void validate(const LevelCatalogData &catalog);
        static const LevelData *finale(const LevelCatalogData &catalog, chrono::Ending ending);
        static std::optional<LevelID> first(const LevelCatalogData &catalog, bool lab = false);
        static std::optional<LevelID> successor(const LevelCatalogData &catalog, LevelID current);
        static std::optional<LevelID> predecessor(const LevelCatalogData &catalog, LevelID current);
};
