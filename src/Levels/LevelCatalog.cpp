#include "Levels/LevelCatalog.h"
#include "Levels/CampaignProgress.h"
#include "Levels/LevelDefinitions.h"
#include "LevelID.h"
#include "Levels/LevelValidator.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

LevelCatalogData LevelCatalog::create(bool developer){
    LevelCatalogData catalog;

    catalog.chapters = {{0, "PROLOGUE - TRAINING"}, {1, "CHAPTER I - MAIN STORY"}};

    catalog.levels = {LevelDefinitions::createLevelOne(), LevelDefinitions::createLevelTwo(),
                      LevelDefinitions::createLevelThree()};

    const char *chapters[] = {"First Deployment", "Behind the Signal", "Residual Memory", "The Human Factor",
                              "Project ZERO",     "False Protection",  "The Fracture",    "Beyond the Loop",
                              "The Last Heist",   "Secret Sectors"};
    catalog.chapters[1].name = chapters[0];
    for (int c = 2; c <= 10; ++c)
        catalog.chapters.push_back({c, chapters[c - 1]});
    for (auto &level : LevelDefinitions::createTrainingCenter())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterOne())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterTwo())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterThree())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterFour())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterFive())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterSix())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterSeven())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterEight())
        catalog.levels.push_back(std::move(level));
    for (auto &level : LevelDefinitions::createChapterNine())
        catalog.levels.push_back(std::move(level));

    auto endings = LevelDefinitions::createLastOperations();
    catalog.levels.push_back(endings.at(0)); // Single campaign row. Runtime selects by frozen route.
    for (auto e : {chrono::Ending::A, chrono::Ending::B, chrono::Ending::C, chrono::Ending::D})
        catalog.finaleVariants.emplace(e, std::move(endings.at(static_cast<std::size_t>(e))));

    catalog.levels.push_back(LevelDefinitions::createEpilogue());

    // Developer-only chapter and levels.
    if (developer){
        catalog.chapters.push_back({99, "DEVELOPER LAB"});

        catalog.levels.push_back(LevelDefinitions::createMechanismSandbox());
        for (auto &level : LevelDefinitions::createTemporalLabs()){
            catalog.levels.push_back(std::move(level));
        }
        for (auto &level : LevelDefinitions::createTimedRelayLabs()){
            catalog.levels.push_back(std::move(level));
        }
        for (auto &level : LevelDefinitions::createLaserLabs()){
            catalog.levels.push_back(std::move(level));
        }
        catalog.levels.push_back(LevelDefinitions::createAnalysisLab());
        catalog.levels.push_back(LevelDefinitions::createSequenceLab());
        catalog.levels.push_back(LevelDefinitions::createCrateLab());
        catalog.levels.push_back(LevelDefinitions::createMovingBarrierLab());
        catalog.levels.push_back(LevelDefinitions::createOneWayLab());
        catalog.levels.push_back(LevelDefinitions::createTemporalGateLab());
        catalog.levels.push_back(LevelDefinitions::createSignalLogicLab());
        catalog.levels.push_back(LevelDefinitions::createIntegratedLab());
        catalog.levels.push_back(LevelDefinitions::createRuntimeLab());
    }

    std::sort(catalog.levels.begin(), catalog.levels.end(), [](const LevelData &a, const LevelData &b){
        return LevelID{a.chapter, a.id} < LevelID{b.chapter, b.id};
    });

    for (const auto &level : catalog.levels)
        if (level.chapter == 0 && !level.placeholder && !level.runtime.objectives.empty())
            throw std::runtime_error(
                "Training must use visible physical access, not runtime victory predicates: " +
                LevelID{0, level.id}.str());
    validate(catalog);
    const int counts[] = {15, 5, 6, 6, 6, 6, 6, 6, 6, 3, 8};
    for (int ch = 0; ch <= 10; ++ch)
        for (int stage = 1; stage <= counts[ch]; ++stage)
            if (std::none_of(catalog.levels.begin(), catalog.levels.end(),
                             [&](const LevelData &l){ return l.chapter == ch && l.id == stage; }))
                throw std::runtime_error("Missing campaign level: " + LevelID{ch, stage}.str());
    if (catalog.levels.size() != std::size_t(developer ? 94 : 73))
        throw std::runtime_error("Unexpected campaign catalog size");
    chrono::CampaignProgress::validateGraph(chrono::CampaignProgress::graph(catalog));
    return catalog;
}

void LevelCatalog::validate(const LevelCatalogData &catalog){
    if (catalog.levels.empty()){
        throw std::runtime_error("No levels registered.");
    }

    std::set<int> chapters;
    for (const auto &chapter : catalog.chapters){
        if (chapter.id < 0 || !chapters.insert(chapter.id).second){
            throw std::runtime_error("Invalid or duplicate chapter ID.");
        }
    }

    std::set<LevelID> seen;
    for (const auto &level : catalog.levels){
        const LevelID id{level.chapter, level.id};
        if (level.chapter < 0 || level.id < 1 || chapters.count(level.chapter) == 0 ||
            !seen.insert(id).second){
            throw std::runtime_error("Invalid or duplicate level ID: " + id.str());
        }
        LevelValidator::validate(level);
    }
    const auto finaleRow = std::find_if(catalog.levels.begin(), catalog.levels.end(),
                                        [](const LevelData &l){ return l.chapter == 9 && l.id == 3; });
    if (!catalog.finaleVariants.empty()){
        if (finaleRow == catalog.levels.end() || finaleRow->placeholder || catalog.finaleVariants.size() != 4)
            throw std::runtime_error("Finale requires a playable 9-3 and four variants");
        for (auto ending : {chrono::Ending::A, chrono::Ending::B, chrono::Ending::C, chrono::Ending::D}){
            const auto *variant = finale(catalog, ending);
            if (!variant || variant->chapter != 9 || variant->id != 3 || variant->placeholder)
                throw std::runtime_error("Invalid finale variant");
            LevelValidator::validate(*variant);
        }
    }
}

const LevelData *LevelCatalog::finale(const LevelCatalogData &catalog, chrono::Ending ending){
    const auto it = catalog.finaleVariants.find(ending);
    return it == catalog.finaleVariants.end() ? nullptr : &it->second;
}

std::optional<LevelID> LevelCatalog::first(const LevelCatalogData &catalog, bool lab){
    std::optional<LevelID> result;
    for (const auto &l : catalog.levels){
        if ((l.chapter == 99) != lab)
            continue;
        LevelID id{l.chapter, l.id};
        if (!result || id < *result)
            result = id;
    }
    return result;
}

namespace {
    std::optional<LevelID> adjacent(const LevelCatalogData &catalog, LevelID current, bool forward){
        bool known = false;
        std::optional<LevelID> result;
        for (const auto &l : catalog.levels){
            LevelID id{l.chapter, l.id};
            if (id.chapter == current.chapter && id.stage == current.stage)
                known = true;
            if ((id.chapter == 0    ? 0
                 : id.chapter == 99 ? 99
                 : id.chapter == 10 ? 10
                                    : 1) != (current.chapter == 0    ? 0
                                             : current.chapter == 99 ? 99
                                             : current.chapter == 10 ? 10
                                                                     : 1))
                continue;
            if (current.chapter == 10)
                continue;
            if (forward ? current < id : id < current){
                if (!result || (forward ? id < *result : *result < id))
                    result = id;
            }
        }
        return known ? result : std::nullopt;
    }
}

std::optional<LevelID> LevelCatalog::successor(const LevelCatalogData &catalog, LevelID current){
    return adjacent(catalog, current, true);
}

std::optional<LevelID> LevelCatalog::predecessor(const LevelCatalogData &catalog, LevelID current){
    return adjacent(catalog, current, false);
}
