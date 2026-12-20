#include "Gameplay/GameplaySession.h"
#include "Levels/LevelCatalog.h"
#include "Narrative/TerminalProfile.h"

#include <stdexcept>
#include <algorithm>
#include <utility>

namespace chrono {
    namespace {
        constexpr float tickSeconds = 1.f / 60.f;
    }

    GameplaySession::GameplaySession(int tutorial, bool developerLab, std::optional<InspectionPolicy> preview)
        : previewPolicy_(preview){
        if (preview && (!developerLab || !validInspectionPolicy(*preview)))
            throw std::invalid_argument("Inspection preview requires a valid developer lab policy");
        if (!(developerLab ? selectLab(tutorial) : selectTutorial(tutorial)))
            throw std::invalid_argument("Invalid tutorial or developer laboratory stage");
    }

    bool GameplaySession::selectLevel(LevelID id){
        if (!levels_.selectLevel(id))
            return false;
        finaleData_.reset();
        finaleVariant_.reset();
        loadAttempt(LevelLifecycleKind::Entered);
        return true;
    }

    bool GameplaySession::selectFinale(Ending ending){
        const auto *data = levels_.finaleVariant(ending);
        if (!data || !levels_.selectLevel({9, 3}))
            return false;
        finaleData_ = *data;
        finaleVariant_ = ending;
        loadAttempt(LevelLifecycleKind::Entered);
        return true;
    }

    bool GameplaySession::selectTutorial(int tutorial){
        return selectLevel({0, tutorial});
    }

    bool GameplaySession::selectLab(int stage){
        return selectLevel({99, stage});
    }

    bool GameplaySession::nextStage(){
        if (state_ != State::Victory || !levels_.nextLevel())
            return false;
        finaleData_.reset();
        finaleVariant_.reset();
        loadAttempt(LevelLifecycleKind::Entered);
        return true;
    }

    std::vector<MechanismID> GameplaySession::inspectionTargetsAt(const FloatRect &actor) const{
        if (state_ != State::Playing)
            return {};
        const auto center = actor.position + actor.size * .5f;
        const float range = 1.5f * world_.getTileSize();
        InspectionCandidates nearby;
        world_.getNearbyInspectable(actor, range, {}, &nearby);
        if (hasExtractionInspection()){
            const auto &exit = world_.getExitZone();
            const auto d = center - exit.position;
            const float dx = d.x - std::clamp(d.x, 0.f, exit.size.x);
            const float dy = d.y - std::clamp(d.y, 0.f, exit.size.y);
            const float distance = dx * dx + dy * dy;
            // A seal on the final approach also offers the exit checklist from
            // the locked side. Do not extend inspection along a multi-tile wall.
            bool atSeal = false;
            for (const auto &door : level().doorObjects){
                if (door.tiles.size() != 1)
                    continue;
                const auto tile = door.tiles.front();
                const auto x = tile.x - level().exitZone.x, y = tile.y - level().exitZone.y;
                if (x * x + y * y <= 4 && std::any_of(nearby.begin(), nearby.end(), [&](const auto &item){
                        return item.second == door.id;
                    })){
                    atSeal = true;
                    break;
                }
            }
            if (distance <= range * range || atSeal)
                nearby.emplace_back(distance, ExtractionInspection);
        }
        // Nearest surface first, stable ID tie break. A long gate has several bounds.
        std::sort(nearby.begin(), nearby.end());
        std::vector<MechanismID> ids;
        for (const auto &item : nearby)
            if (std::find(ids.begin(), ids.end(), item.second) == ids.end())
                ids.push_back(item.second);
        return ids;
    }

    bool GameplaySession::inspectionInRange(const MechanismID &id) const{
        const auto ids = inspectionTargets();
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    std::optional<MechanismID> GameplaySession::nearbyInspectable() const{
        const auto ids = inspectionTargets();
        if (ids.empty())
            return std::nullopt;
        return ids.front();
    }

    void GameplaySession::cycleInspection(){
        if (!inspected_)
            return;
        auto ids = inspectionTargets();
        auto current = std::find(ids.begin(), ids.end(), *inspected_);
        if (current == ids.end()){
            closeInspection();
            return;
        }
        inspected_ = ++current == ids.end() ? ids.front() : *current;
    }

    void GameplaySession::toggleInspection(){
        if (!closeInspection())
            inspected_ = nearbyInspectable();
    }

    bool GameplaySession::handleAnalysisInput(bool inspectPressed, bool freezePressed){
        const bool wasFrozen = analysisFrozen_;
        // F wins over a simultaneous Space press; no invisible mode transition.
        if (inspectPressed)
            toggleInspection();
        else if (freezePressed && inspected_ && state_ == State::Playing)
            analysisFrozen_ = !analysisFrozen_;
        if (analysisFrozen_)
            analysisUsed_ = true;
        return wasFrozen != analysisFrozen_;
    }

    bool GameplaySession::closeInspection(){
        const bool wasOpen = inspected_.has_value();
        inspected_.reset();
        analysisFrozen_ = false;
        return wasOpen;
    }

    void GameplaySession::restart(){
        loadAttempt(LevelLifecycleKind::Restarted);
    }

    void GameplaySession::loadAttempt(LevelLifecycleKind kind){
        closeInspection();
        analysisUsed_ = false;
        retainedSignals_.clear();
        recoveredIntel_.clear();
        const auto &data = level();
        sceneProps_ = buildSceneProps(data);
        lifecycle_ = LevelLifecycleNotice{kind,
                                          {data.chapter, data.id},
                                          kind == LevelLifecycleKind::Entered ? data.transition.entryCue
                                                                              : std::string{}};
        world_.loadLevel(data);
        runtime_.restart(data.runtime);
        timeline_.resetSession(data.temporalRules.loopTicks, data.temporalRules.maxRewinds);
        player_.setSpawnPosition(data.spawnPosition);
        player_.reset();
        echo_.resetSession(data.temporalRules.maxEchoes, data.temporalRules.overflowPolicy);
        echo_.setSpawnPosition(data.spawnPosition);
        rewind_.clear();
        notice_ = RewindNotice::None;
        noticeTicks_ = 0;
        peakEchoes_ = 0;
        simulationTicks_ = 0;
        restoredDebrief_.reset();
        state_ = State::Playing;
        refreshWorld();
    }

    bool GameplaySession::nextTutorial(){
        const auto next = levels_.nextIndex();
        return state_ == State::Victory && level().chapter == 0 && next &&
               levels_.getLevel(*next).chapter == 0 && nextStage();
    }

    void GameplaySession::refreshWorld(){
        world_.update(player_.getBounds(), echo_.getAllBounds());
    }

    std::vector<RewindPose> GameplaySession::capture() const{
        std::vector<RewindPose> poses{RewindPose::capture(player_)};
        echo_.appendRewindPoses(poses);
        return poses;
    }

    bool GameplaySession::rewind(){
        if (!timeline_.canRewind()){
            notice_ = RewindNotice::Locked;
            noticeTicks_ = 84;
            return false;
        }
        if (timeline_.getCurrentTickCount() == 0)
            return false;
        closeInspection();
        auto before = capture();
        if (!timeline_.finishLoop())
            return false;
        // Certify only a signal that was actually active on both sides of a rewind.
        std::vector<MechanismID> activePersistent;
        const auto &manager = world_.getMechanismManager();
        const auto remember = [&](const auto &devices){
            for (const auto &device : devices)
                if (device.resetPolicy == ResetPolicy::PersistAcrossRewinds && manager.getSignal(device.id))
                    activePersistent.push_back(device.id);
        };
        remember(level().switches);
        remember(level().timedSwitches);
        player_.reset();
        world_.reset(ResetReason::Rewind);
        runtime_.rewind(level().runtime);
        const auto previous = echo_.getEchoCount();
        const bool created = echo_.start(timeline_.getLastRecording());
        if (echo_.getEchoCount() > peakEchoes_)
            peakEchoes_ = echo_.getEchoCount();
        notice_ = created ? (echo_.getEchoCount() == previous ? RewindNotice::Replaced : RewindNotice::Created)
                          : (echo_.getEchoLimit() == 0 ? RewindNotice::Disabled : RewindNotice::Capacity);
        noticeTicks_ = 84;
        refreshWorld();
        for (const auto &id : activePersistent)
            if (manager.getSignal(id))
                retainedSignals_.insert(id);
        rewind_.begin(std::move(before), capture(), 0.45f);
        return true;
    }

    bool GameplaySession::tick(const InputFrame &input, bool rewindRequested){
        return simulate(input, rewindRequested, {});
    }

    bool GameplaySession::simulate(const InputFrame &input, bool rewindRequested,
                                   const std::optional<MechanismID> &confirmed){
        runtime_.clearEmitted();
        if (state_ != State::Playing || analysisFrozen_)
            return false;
        rewind_.update(tickSeconds);
        if (noticeTicks_ > 0 && --noticeTicks_ == 0)
            notice_ = RewindNotice::None;
        if (rewindRequested){
            closeInspection();
            if (rewind())
                return true;
        }
        const auto failLaser = [&] {
            closeInspection();
            state_ = State::LaserFailure;
            rewind_.clear();
            notice_ = RewindNotice::None;
            return true;
        };
        // Preserve Game::update ordering, including hazard priority.
        if (world_.intersectsActiveLaser(player_.getBounds()))
            return failLaser();
        world_.beginMovementTick(player_.getBounds(), echo_.getAllBounds());
        echo_.update(tickSeconds, world_);
        refreshWorld();
        if (world_.intersectsActiveLaser(player_.getBounds()))
            return failLaser();
        if (!untimed())
            timeline_.record(input);
        ++simulationTicks_; // Count simulated frames, including the last tick before automatic rewind.
        player_.update(tickSeconds, input, world_);
        if (player_.touchedLaser())
            return failLaser();
        if (inspected_ && !inspectionInRange(*inspected_))
            closeInspection();
        std::vector<InteractionActor> interactions;
        for (const auto &bounds : echo_.getInteractionBounds())
            interactions.push_back({bounds, ActorKind::Echo});
        const auto target = input.interact
                                ? world_.getMechanismManager().nearbyInteractionID(player_.getBounds())
                                : std::optional<MechanismID>{};
        const bool station =
            level().chapter == 9 && level().id == 2 && target && (*target == "release" || *target == "sustain");
        if (input.interact &&
            (!station || (confirmed == target && world_.getMechanismManager().getSignal("monitor_terminal"))))
            interactions.push_back({player_.getBounds(), ActorKind::Player});
        world_.applyActorInteractions(interactions, player_.getBounds(), echo_.getAllBounds());
        if (target && world_.getMechanismManager().getSignal(*target))
            if (const auto *p = terminalProfile({level().chapter, level().id}, *target))
                recoveredIntel_.insert(p->id);
        refreshWorld();
        if (world_.intersectsActiveLaser(player_.getBounds()))
            return failLaser();
        world_.advanceTick();
        if (world_.intersectsActiveLaser(player_.getBounds()))
            return failLaser();
        const auto body = player_.getBounds();
        runtime_.tick(level().runtime,
                      {world_.getMechanismManager().getSignalRegistry().getSignals(),
                       body.position + body.size * .5f, world_.getTileSize(),
                       static_cast<std::size_t>(timeline_.getLoopNumber() - 1), echo_.getEchoCount(),
                       timeline_.getCurrentTickCount(), analysisUsed_, &retainedSignals_});
        if (objectivesReady() && world_.isComplete(body)){
            levels_.completeCurrentLevel();
            closeInspection();
            state_ = State::Victory;
            lifecycle_ = LevelLifecycleNotice{
                LevelLifecycleKind::Completed, {level().chapter, level().id}, level().transition.completionCue};
            rewind_.clear();
            notice_ = RewindNotice::None;
            return true;
        }
        if (!untimed() && timeline_.isLoopExpired()){
            if (timeline_.canRewind())
                return rewind();
            closeInspection();
            state_ = State::TimeFailure;
            rewind_.clear();
            notice_ = RewindNotice::None;
            return true;
        }
        return false;
    }
} // namespace chrono
