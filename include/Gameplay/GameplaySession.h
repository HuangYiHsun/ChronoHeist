#pragma once

#include "LevelManager.h"
#include "Gameplay/AttemptStats.h"
#include "World.h"
#include "Player.h"
#include "EchoPlayer.h"
#include "TimeLoopManager.h"
#include "RewindEffect.h"

namespace chrono {
    // Renderer-independent simulation session. MenuFlow owns persistent profile
    // progress; this session owns the current attempt and its world state.
    class GameplaySession {
        public:
            enum class State { Playing, Victory, LaserFailure, TimeFailure };
            enum class RewindNotice { None, Created, Replaced, Capacity, Disabled, Locked };
            explicit GameplaySession(int tutorial = 1, bool developerLab = false,
                                     std::optional<InspectionPolicy> preview = {});

            InspectionPolicy inspectionPolicy() const{
                return level().chapter == 99 && previewPolicy_ ? *previewPolicy_
                                                               : level().effectiveInspectionPolicy();
            }

            bool previewingHiddenInspection() const{
                return level().chapter == 99 && previewPolicy_ && !revealsLogic(*previewPolicy_);
            }

            bool selectLevel(LevelID id);
            bool selectFinale(Ending ending);

            std::optional<Ending> finaleVariant() const{
                return finaleVariant_;
            }

            bool selectTutorial(int tutorial);
            bool selectLab(int stage);
            bool nextStage();
            static constexpr const char *ExtractionInspection = "@extraction";
            bool inspectionInRange(const MechanismID &id) const;

            bool hasExtractionInspection() const{
                return !level().runtime.objectives.empty() && level().chapter != 99;
            }

            bool extractionObjectiveComplete(std::size_t index) const{
                return index < runtime_.completed();
            }

            std::vector<MechanismID> inspectionTargetsAt(const FloatRect &actor) const;

            std::vector<MechanismID> inspectionTargets() const{
                return inspectionTargetsAt(player_.getBounds());
            }

            void cycleInspection();
            std::optional<MechanismID> nearbyInspectable() const;

            const std::optional<MechanismID> &inspected() const{
                return inspected_;
            }

            void toggleInspection();

            bool analysisFrozen() const{
                return analysisFrozen_;
            }

            // Control edges are handled before simulation. True means drop catch-up ticks.
            bool handleAnalysisInput(bool inspectPressed, bool freezePressed);
            bool closeInspection();
            void restart();
            bool nextTutorial();

            // Returns true when a discontinuity requires discarding catch-up steps.
            bool untimed() const{
                return level().chapter == 10 && level().id == 8;
            }

            bool tick(const InputFrame &input, bool rewindRequested);

            const LevelData &level() const{
                return finaleData_ ? *finaleData_ : levels_.current();
            }

            const World &world() const{
                return world_;
            }

            const Player &player() const{
                return player_;
            }

            const EchoPlayer &echo() const{
                return echo_;
            }

            const TimeLoopManager &timeline() const{
                return timeline_;
            }

            const RewindEffect &rewindEffect() const{
                return rewind_;
            }

            const LevelRuntime &runtime() const{
                return runtime_;
            }

            const std::vector<SceneProp> &sceneProps() const{
                return sceneProps_;
            }

            // Single latest milestone. Future narrative code must consume at each state boundary.
            std::optional<LevelLifecycleNotice> takeLifecycleNotice(){
                auto result = std::move(lifecycle_);
                lifecycle_.reset();
                return result;
            }

            bool objectivesReady() const{
                return runtime_.ready(level().runtime);
            }

            std::uint64_t simulationTicks() const{
                return simulationTicks_;
            }

            State state() const{
                return state_;
            }

            std::optional<AttemptStats> completionStats() const{
                if (restoredDebrief_)
                    return restoredDebrief_;
                if (state_ != State::Victory)
                    return {};
                return AttemptStats{{level().chapter, level().id},
                                    timeline_.getLoopNumber() - 1,
                                    peakEchoes_,
                                    recoveredIntel_,
                                    simulationTicks_,
                                    runtime_.completed(),
                                    level().runtime.objectives.size()};
            }

            const std::set<std::string> &recoveredIntel() const{
                return recoveredIntel_;
            }

            RewindNotice notice() const{
                return notice_;
            }

        private:
            friend class NarrativePlayback;
            friend class MenuFlow;
            std::optional<AttemptStats> restoredDebrief_;
            bool simulate(const InputFrame &, bool rewind, const std::optional<MechanismID> &confirmed);
            void loadAttempt(LevelLifecycleKind kind);
            bool rewind();
            void refreshWorld();
            std::vector<RewindPose> capture() const;
            LevelManager levels_{true}; // developer mode disables persistent writes
            std::optional<LevelData> finaleData_;
            std::optional<Ending> finaleVariant_;
            World world_;
            LevelRuntime runtime_;
            std::vector<SceneProp> sceneProps_;
            std::optional<LevelLifecycleNotice> lifecycle_;
            Player player_;
            EchoPlayer echo_;
            TimeLoopManager timeline_;
            RewindEffect rewind_;
            State state_ = State::Playing;
            RewindNotice notice_ = RewindNotice::None;
            std::optional<MechanismID> inspected_;
            bool analysisFrozen_ = false;
            bool analysisUsed_ = false;
            std::set<MechanismID> retainedSignals_;
            int noticeTicks_ = 0;
            std::size_t peakEchoes_ = 0;
            std::uint64_t simulationTicks_ = 0;
            std::set<std::string> recoveredIntel_;
            std::optional<InspectionPolicy> previewPolicy_;
    };
} // namespace chrono
