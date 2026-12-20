#pragma once
#include "Levels/LevelCatalog.h"

#include <set>
#include <map>
#include <stdexcept>
#include "SaveManager.h"

#include <algorithm>

namespace chrono {
    // Training stage IDs are stable qualification IDs; completion grants the qualification.
    class CampaignProgress {
        public:
            static int requiredTraining(LevelID id){
                if (id.chapter == 1)
                    return id.stage >= 4 ? 2 : 1;
                if (id.chapter == 2)
                    return 3;
                if (id.chapter >= 3 && id.chapter <= 7)
                    return 2 * id.chapter - 1;
                if (id.chapter == 8 || id.chapter == 9)
                    return 14;
                return 0;
            }

            static bool qualified(LevelID id, const std::set<LevelID> &done){
                for (int i = 1; i <= requiredTraining(id); ++i)
                    if (!done.count({0, i}))
                        return false;
                return true;
            }

            static std::set<LevelID> prerequisites(const LevelCatalogData &c, LevelID id){
                std::set<LevelID> deps;
                if (auto prev = LevelCatalog::predecessor(c, id))
                    deps.insert(*prev);
                for (int i = 1; i <= requiredTraining(id); ++i)
                    deps.insert({0, i});
                return deps;
            }

            static bool eligible(const LevelCatalogData &catalog, LevelID id, const std::set<LevelID> &done){
                if (id.chapter < 0 || id.chapter >= 10)
                    return false;
                if (!std::any_of(catalog.levels.begin(), catalog.levels.end(), [&](const LevelData &l){
                        return l.chapter == id.chapter && l.id == id.stage;
                    }))
                    return false;
                const auto deps = prerequisites(catalog, id);
                return std::all_of(deps.begin(), deps.end(), [&](LevelID dep){ return done.count(dep) != 0; });
            }

            static std::optional<LevelID> pendingMission(const LevelCatalogData &catalog,
                                                         const std::set<LevelID> &done){
                return frontier(catalog, done, false);
            }

            static std::optional<LevelID> missingTraining(LevelID id, const std::set<LevelID> &done){
                for (int i = 1; i <= requiredTraining(id); ++i)
                    if (!done.count({0, i}))
                        return LevelID{0, i};
                return {};
            }

            static bool playable(const LevelCatalogData &c, LevelID id, const std::set<LevelID> &done){
                for (const auto &l : c.levels)
                    if (l.chapter == id.chapter && l.id == id.stage)
                        return !l.placeholder && eligible(c, id, done);
                return false;
            }

            static std::optional<LevelID> frontier(const LevelCatalogData &c, const std::set<LevelID> &done,
                                                   bool training){
                std::optional<LevelID> result;
                for (const auto &l : c.levels){
                    LevelID id{l.chapter, l.id};
                    if ((training ? id.chapter == 0 : id.chapter >= 1 && id.chapter <= 9) && !done.count(id) &&
                        (!result || id < *result))
                        result = id;
                }
                return result;
            }

            static void refresh(const LevelCatalogData &c, SaveData &d){
                d.pendingMission = pendingMission(c, d.completed);
                d.nextTraining = frontier(c, d.completed, true);
                d.unlocked.clear();
                for (const auto &l : c.levels){
                    LevelID id{l.chapter, l.id};
                    if (playable(c, id, d.completed))
                        d.unlocked.insert(id);
                }
            }

            static SaveData restore(const LevelCatalogData &c, const SaveData &raw){
                SaveData d;
                bool changed;
                do{
                    changed = false;
                    for (auto id : raw.completed)
                        if (!d.completed.count(id) && playable(c, id, d.completed)){
                            d.completed.insert(id);
                            changed = true;
                        }
                } while (changed);
                refresh(c, d);
                if (raw.lastPlayed && playable(c, *raw.lastPlayed, d.completed))
                    d.lastPlayed = raw.lastPlayed;
                if (!d.lastPlayed && !d.completed.empty())
                    d.lastPlayed = *d.completed.rbegin();
                return d;
            }

            static std::optional<LevelID> route(const LevelCatalogData &c, const std::set<LevelID> &done){
                auto mission = pendingMission(c, done);
                if (mission && playable(c, *mission, done))
                    return mission;
                if (mission)
                    for (const auto &l : c.levels)
                        if (l.chapter == mission->chapter && l.id == mission->stage && !l.placeholder){
                            auto missing = missingTraining(*mission, done);
                            if (missing && playable(c, *missing, done))
                                return missing;
                        }
                // Optional training remains selectable, but never extends the finished campaign.
                if (!mission && std::any_of(c.levels.begin(), c.levels.end(), [](const LevelData &l){
                        return l.chapter >= 1 && l.chapter <= 9;
                    }))
                    return {};
                auto training = frontier(c, done, true);
                if (training && playable(c, *training, done))
                    return training;
                return {};
            }

            static LevelID resume(const LevelCatalogData &c, const SaveData &d){
                if (auto target = route(c, d.completed))
                    return *target;
                for (auto it = d.completed.rbegin(); it != d.completed.rend(); ++it)
                    if (playable(c, *it, d.completed))
                        return *it;
                return LevelCatalog::first(c).value_or(LevelID{0, 1});
            }

            using Graph = std::map<LevelID, std::set<LevelID>>;

            static Graph graph(const LevelCatalogData &c){
                Graph g;
                for (const auto &l : c.levels)
                    if (l.chapter >= 0 && l.chapter <= 9){
                        LevelID id{l.chapter, l.id};
                        g.emplace(id, prerequisites(c, id));
                    }
                return g;
            }

            static void validateGraph(const Graph &g){
                for (const auto &e : g)
                    for (auto dep : e.second)
                        if (!g.count(dep))
                            throw std::runtime_error("Missing prerequisite: " + dep.str());
                std::set<LevelID> reached;
                bool changed;
                do{
                    changed = false;
                    for (const auto &e : g)
                        if (!reached.count(e.first) &&
                            std::all_of(e.second.begin(), e.second.end(),
                                        [&](LevelID id){ return reached.count(id) != 0; })){
                            reached.insert(e.first);
                            changed = true;
                        }
                } while (changed);
                if (reached.size() != g.size())
                    throw std::runtime_error("Cyclic or unreachable progression dependency");
            }
    };
}
