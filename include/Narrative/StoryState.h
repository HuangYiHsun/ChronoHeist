#pragma once
#include "Levels/LevelTransition.h"

#include <map>
#include <optional>
#include <set>
#include <string>

namespace chrono {
    // Timeline-local semantic decisions, not cumulative affinity scores. Copying
    // the state creates an independent snapshot; permanent collection is separate.
    enum class StoryDecision { Energy, Trust, Finale };
    enum class StoryOption {
        PhysicalSurvivors,
        ArchivedMinds,
        Forgive,
        RequestRecords,
        ShutdownCore,
        MaintainCore
    };
    enum class Evidence { H02, H04, H05, H06 };

    inline bool validOption(StoryDecision d, StoryOption o){
        switch (d){
            case StoryDecision::Energy:
                return o == StoryOption::PhysicalSurvivors || o == StoryOption::ArchivedMinds;
            case StoryDecision::Trust:
                return o == StoryOption::Forgive || o == StoryOption::RequestRecords;
            case StoryDecision::Finale:
                return o == StoryOption::ShutdownCore || o == StoryOption::MaintainCore;
        }
        return false;
    }

    class StoryState {
        public:
            std::optional<StoryOption> decision(StoryDecision key) const{
                const auto it = decisions_.find(key);
                return it == decisions_.end() ? std::nullopt : std::optional<StoryOption>(it->second);
            }

            bool hasEvidence(Evidence e) const{
                return evidence_.count(e) != 0;
            }

            bool secretCompleted(int id) const{
                return secrets_.count(id) != 0;
            }

            bool anySecretCompleted() const{
                return !secrets_.empty();
            }

            bool coreEvidence() const{
                return hasEvidence(Evidence::H02) && hasEvidence(Evidence::H04) && hasEvidence(Evidence::H06);
            }

            bool endingAvailable(Ending e) const{
                switch (e){
                    case Ending::A:
                    case Ending::B:
                        return true;
                    case Ending::C:
                        return secretCompleted(5) && hasEvidence(Evidence::H05);
                    case Ending::D:
                        return coreEvidence() && secretCompleted(7);
                }
                return false;
            }

            bool canSelect(StoryDecision key, StoryOption option) const{
                if (!validOption(key, option))
                    return false;
                if (const auto existing = decision(key))
                    return *existing == option;
                return true;
            }

            // Reaffirming a recorded decision is idempotent. Divergence requires a new
            // timeline snapshot, not overwriting a choice during replay or restart.
            bool select(StoryDecision key, StoryOption option){
                if (!canSelect(key, option))
                    return false;
                decisions_.emplace(key, option);
                return true;
            }

            bool discoverSecret(int id){
                if (id < 1 || id > 7 || (id == 7 && !coreEvidence()))
                    return false;
                discovered_.insert(id);
                return true;
            }

            bool secretDiscovered(int id) const{
                return discovered_.count(id) != 0;
            }

            // Called on authenticated level completion, never by UI
            // or archive reads. H08 is account-scoped and intentionally excluded.
            bool completeSecret(LevelID level){
                const int id = level.stage;
                if (level.chapter != 10 || !secretDiscovered(id) || (id == 7 && !coreEvidence()))
                    return false;
                secrets_.insert(id);
                return true;
            }

            // Evidence must actually be collected in this timeline after its source
            // sector is completed. Merely owning the permanent archive is insufficient.
            bool obtainEvidence(Evidence e){
                int id = 0;
                switch (e){
                    case Evidence::H02:
                        id = 2;
                        break;
                    case Evidence::H04:
                        id = 4;
                        break;
                    case Evidence::H05:
                        id = 5;
                        break;
                    case Evidence::H06:
                        id = 6;
                        break;
                }
                if (!secretCompleted(id))
                    return false;
                evidence_.insert(e);
                return true;
            }

            std::optional<Ending> resolvedEnding() const{
                return resolvedEnding_;
            }

            // Route is frozen at the authenticated completion of 9-2, never by a UI choice.
            bool resolveFinale(LevelID level){
                if ((level.chapter != 9 || level.stage != 2))
                    return false;
                if (resolvedEnding_)
                    return true;
                const auto action = decision(StoryDecision::Finale);
                if (!action)
                    return false;
                resolvedEnding_ = *action == StoryOption::ShutdownCore
                                      ? (endingAvailable(Ending::D) ? Ending::D : Ending::A)
                                      : (endingAvailable(Ending::C) ? Ending::C : Ending::B);
                return true;
            }

            // Source-bound runtime cues; the level engine, not the archive/UI, emits these.
            bool runtimeEvent(LevelID level, const std::string &cue){
                if (level.chapter == 9 && level.stage == 2){
                    if (cue == "core_shutdown")
                        return select(StoryDecision::Finale, StoryOption::ShutdownCore);
                    if (cue == "core_maintain")
                        return select(StoryDecision::Finale, StoryOption::MaintainCore);
                }
                const LevelID sources[] = {{1, 5}, {2, 5}, {3, 4}, {5, 4}, {4, 6}, {6, 5}, {8, 5}};
                for (int id = 1; id <= 7; ++id)
                    if (level.chapter == sources[id - 1].chapter && level.stage == sources[id - 1].stage &&
                        cue == "discover_h0" + std::to_string(id))
                        return discoverSecret(id);
                if (level.chapter == 10 && secretDiscovered(level.stage) &&
                    (level.stage == 2 || level.stage == 4 || level.stage == 5 || level.stage == 6) &&
                    cue == "collect_evidence"){
                    collected_.insert(level.stage);
                    return true;
                }
                return false;
            }

            bool samePersistentState(const StoryState &other) const{
                return decisions_ == other.decisions_ && discovered_ == other.discovered_ &&
                       secrets_ == other.secrets_ && evidence_ == other.evidence_ &&
                       resolvedEnding_ == other.resolvedEnding_ && completedEnding_ == other.completedEnding_;
            }

            void leaveAttempt(){
                collected_.clear();
            }

            bool completeSector(LevelID level){
                if (level.chapter == 9 && level.stage == 2)
                    return resolveFinale(level);
                if (level.chapter != 10 || !completeSecret(level))
                    return false;
                if (collected_.erase(level.stage)){
                    switch (level.stage){
                        case 2:
                            obtainEvidence(Evidence::H02);
                            break;
                        case 4:
                            obtainEvidence(Evidence::H04);
                            break;
                        case 5:
                            obtainEvidence(Evidence::H05);
                            break;
                        case 6:
                            obtainEvidence(Evidence::H06);
                            break;
                    }
                }
                return true;
            }

            // A selection is not a completed ending. Caller must supply the actual
            // completed 9-3 variant; wrong variants and other levels are rejected.
            bool completeFinale(LevelID level, Ending variant){
                if (level.chapter != 9 || level.stage != 3 || resolvedEnding() != variant ||
                    !endingAvailable(variant))
                    return false;
                completedEnding_ = variant;
                return true;
            }

            std::optional<Ending> completedEnding() const{
                return completedEnding_;
            }

        private:
            friend class TimelineStore;
            std::map<StoryDecision, StoryOption> decisions_;
            std::set<int> discovered_, secrets_, collected_;
            std::set<Evidence> evidence_;
            std::optional<Ending> resolvedEnding_, completedEnding_;
    };

    // Account-scoped model only; persistence and checkpoint UI belong to VI.
    class EndingCollection {
        public:
            bool record(const StoryState &timeline){
                auto e = timeline.completedEnding();
                return e && endings_.insert(*e).second;
            }

            bool secretEpilogueAvailable() const{
                return endings_.size() == 4;
            }

            std::size_t size() const{
                return endings_.size();
            }

            bool contains(Ending e) const{
                return endings_.count(e) != 0;
            }

        private:
            friend class TimelineStore;
            std::set<Ending> endings_;
    };
}
