#pragma once
#include "Levels/LevelCatalog.h"
#include "Levels/CampaignProgress.h"
#include "Narrative/TimelineStore.h"
#include "Narrative/ArchiveCatalog.h"
#include "Narrative/ArchiveDocument.h"
#include "Gameplay/AccountForm.h"
#include "Narrative/NarrativePlayback.h"

#include <sstream>
#include "LevelID.h"
#include "SettingsManager.h"
#include "SaveManager.h"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

namespace chrono {
    // Profile progress is canonicalized against the catalog on load.
    enum class TimelinePanel { List, Detail, Rename, Switch, Delete, Branch };
    enum class MenuPage {
        Main,
        Start,
        Chapters,
        Levels,
        Archive,
        Controls,
        About,
        Settings,
        NewGame,
        Exit,
        Playing,
        Pause,
        Victory,
        Failure,
        Authentication,
        Registration,
        Profile,
        ChangePassword,
        DeleteAccount
    };

    class MenuFlow {
        public:
            explicit MenuFlow(bool dev = false) : MenuFlow(LevelCatalog::create(dev), dev){}

            explicit MenuFlow(LevelCatalogData catalog, bool dev = false)
                : catalog_(std::move(catalog)), dev_(dev){
                LevelCatalog::validate(catalog_);
            }

            std::optional<LevelID> nextLevel(LevelID id) const{
                if (dev_)
                    return LevelCatalog::successor(catalog_, id);
                // Replaying a cleared mission should advance locally when its successor is accessible.
                if (completed(id) && ((id.chapter >= 1 && id.chapter <= 9) ||
                                      (replayLevel_ && replayLevel_->chapter == id.chapter &&
                                       replayLevel_->stage == id.stage))){
                    const auto next = LevelCatalog::successor(catalog_, id);
                    if (next && unlocked(*next))
                        return next;
                }
                return CampaignProgress::route(catalog_, progress_.completed);
            }

            std::optional<LevelID> newlyAuthorizedMission() const{
                return newlyAuthorizedMission_;
            }

            bool trainingRequired() const{
                if (dev_)
                    return false;
                auto mission = pendingMission();
                if (!mission)
                    return false;
                for (const auto &l : catalog_.levels)
                    if (l.chapter == mission->chapter && l.id == mission->stage && !l.placeholder)
                        return CampaignProgress::missingTraining(*mission, progress_.completed).has_value();
                return false;
            }

            const char *nextLabel(LevelID id) const{
                auto next = nextLevel(id);
                if (!next)
                    return "PLAY AGAIN";
                if (replayLevel_ && replayLevel_->chapter == id.chapter && replayLevel_->stage == id.stage){
                    const auto successor = LevelCatalog::successor(catalog_, id);
                    if (successor && successor->chapter == next->chapter && successor->stage == next->stage)
                        return next->chapter == id.chapter ? "NEXT LEVEL" : "NEXT CHAPTER";
                }
                if (!dev_ && next->chapter == 0 && trainingRequired())
                    return "TRAINING REQUIRED";
                if (!dev_ && next->chapter >= 1 && id.chapter == 0)
                    return "CONTINUE MISSION";
                if (!dev_ && next->chapter == 0 && id.chapter != 0)
                    return "CONTINUE TRAINING";
                return next->chapter == id.chapter ? "NEXT LEVEL" : "NEXT CHAPTER";
            }

            MenuPage page() const{
                return page_;
            }

            void show(MenuPage page){
                if (page == MenuPage::Archive || page_ == MenuPage::Archive)
                    resetArchiveBrowser();
                if (page == MenuPage::Exit && page_ != MenuPage::Exit)
                    exitReturn_ = page_;
                page_ = page;
                if (page == MenuPage::Levels)
                    trainingPage_ = 0;
                selected = page == MenuPage::NewGame ? 1 : 0;
            }

            void settings(){
                settingsReturn_ = page_;
                show(MenuPage::Settings);
                selected = std::size_t(settingsTab);
            }

            void selectSettingsTab(int tab){
                settingsTab = (tab + 4) % 4;
                selected = std::size_t(settingsTab);
            }

            void moveSettings(int direction, std::size_t count){
                if (count <= 4)
                    return;
                if (selected < 4){
                    if (direction > 0)
                        selected = 4;
                } else if (direction < 0){
                    if (selected == 4)
                        selected = std::size_t(settingsTab);
                    else
                        --selected;
                } else if (selected + 1 < count)
                    ++selected;
            }

            bool accountPage() const{
                return page_ == MenuPage::Authentication || page_ == MenuPage::Registration ||
                       page_ == MenuPage::ChangePassword || page_ == MenuPage::DeleteAccount;
            }

            void back(){
                switch (page_){
                    case MenuPage::Start:
                    case MenuPage::Controls:
                    case MenuPage::About:
                        show(MenuPage::Main);
                        break;
                    case MenuPage::Exit:
                        show(exitReturn_);
                        break;
                    case MenuPage::Archive:
                        if (reviewingIntel()){
                            show(MenuPage::Victory);
                            break;
                        }
                        if (timelinePanel_ != TimelinePanel::List){
                            if (timelinePanel_ == TimelinePanel::Detail){
                                timelinePanel_ = TimelinePanel::List;
                                timelineIndex_.reset();
                                selected = 0;
                            } else{
                                timelinePanel_ = TimelinePanel::Detail;
                                selected = 0;
                            }
                            status.clear();
                        } else if (!archiveRecord_.empty()){
                            archiveRecord_.clear();
                            selected = 0;
                        } else
                            show(MenuPage::Start);
                        break;
                    case MenuPage::Chapters:
                        show(MenuPage::Start);
                        break;
                    case MenuPage::NewGame:
                        show(MenuPage::Profile);
                        break;
                    case MenuPage::Levels:
                        show(chapter == 0 ? MenuPage::Start : MenuPage::Chapters);
                        break;
                    case MenuPage::Settings:
                        show(settingsReturn_);
                        break;
                    case MenuPage::Pause:
                        show(MenuPage::Playing);
                        break;
                    case MenuPage::Victory:
                    case MenuPage::Failure:
                        show(MenuPage::Main);
                        break;
                    case MenuPage::Main:
                        show(MenuPage::Exit);
                        break;
                    case MenuPage::Playing:
                        show(MenuPage::Pause);
                        break;
                    case MenuPage::Authentication:
                        show(MenuPage::Exit);
                        break;
                    case MenuPage::Registration:
                        show(MenuPage::Authentication);
                        break;
                    case MenuPage::Profile:
                        show(MenuPage::Main);
                        break;
                    case MenuPage::ChangePassword:
                    case MenuPage::DeleteAccount:
                        show(MenuPage::Profile);
                        break;
                }
            }

            const LevelCatalogData &catalog() const{
                return catalog_;
            }

            // Timeline-local projection, never serialized into the campaign progress file.
            void syncStoryAccess(const StoryState &story){
                discoveredSecrets_.clear();
                completedSecrets_.clear();
                if (dev_)
                    return;
                for (int id = 1; id <= 7; ++id){
                    if (story.secretDiscovered(id))
                        discoveredSecrets_.insert({10, id});
                    if (story.secretCompleted(id))
                        completedSecrets_.insert({10, id});
                }
                if (timelines_.endings.secretEpilogueAvailable()){
                    discoveredSecrets_.insert({10, 8});
                    if (timelines_.epilogueCleared)
                        completedSecrets_.insert({10, 8});
                }
            }

            std::vector<const LevelData *> levels(int ch) const{
                std::vector<const LevelData *> result;
                for (const auto &l : catalog_.levels)
                    if (l.chapter == ch &&
                        (ch != 10 || dev_ || (!l.placeholder && discoveredSecrets_.count({10, l.id}))))
                        result.push_back(&l);
                return result;
            }

            bool chapterAccessible(int ch) const{
                return std::any_of(catalog_.levels.begin(), catalog_.levels.end(), [&](const LevelData &l){
                    return l.chapter == ch && unlocked({l.chapter, l.id});
                });
            }

            bool unlocked(LevelID id) const{
                if (dev_)
                    return std::any_of(catalog_.levels.begin(), catalog_.levels.end(), [&](const LevelData &l){
                        return l.chapter == id.chapter && l.id == id.stage;
                    });
                if (id.chapter == 10)
                    return discoveredSecrets_.count(id) &&
                           std::any_of(catalog_.levels.begin(), catalog_.levels.end(), [&](const LevelData &l){
                               return l.chapter == 10 && l.id == id.stage && !l.placeholder;
                           });
                return CampaignProgress::playable(catalog_, id, progress_.completed);
            }

            std::optional<LevelID> pendingMission() const{
                return CampaignProgress::pendingMission(catalog_, progress_.completed);
            }

            std::optional<LevelID> nextTraining() const{
                return CampaignProgress::frontier(catalog_, progress_.completed, true);
            }

            std::optional<LevelID> optionalTraining() const{
                if (dev_ || saveError)
                    return {};
                const auto next = CampaignProgress::route(catalog_, progress_.completed),
                           training = nextTraining();
                if (next && next->chapter >= 1 && training && unlocked(*training))
                    return training;
                return {};
            }

            const char *resumeLabel() const{
                if (!hasPlayed())
                    return "BEGIN OPERATION";
                if (!dev_ && resume().chapter >= 1 && resume().chapter <= 9 && pendingMission())
                    return "CONTINUE MISSION";
                if (trainingRequired())
                    if (auto target = CampaignProgress::route(catalog_, progress_.completed))
                        if (target->chapter == 0)
                            return "TRAINING REQUIRED";
                return "CONTINUE";
            }
            enum class Access { Available, Cleared, Unknown, ContentPending, StoryLocked, TrainingRequired };

            Access access(LevelID id) const{
                for (const auto &l : catalog_.levels)
                    if (l.chapter == id.chapter && l.id == id.stage){
                        if (unlocked(id))
                            return completed(id) ? Access::Cleared : Access::Available;
                        if (l.placeholder)
                            return Access::ContentPending;
                        if (auto prev = LevelCatalog::predecessor(catalog_, id))
                            if (!completed(*prev))
                                return Access::StoryLocked;
                        if (CampaignProgress::missingTraining(id, progress_.completed))
                            return Access::TrainingRequired;
                        return Access::StoryLocked;
                    }
                return Access::Unknown;
            }

            const char *accessLabel(LevelID id) const{
                switch (access(id)){
                    case Access::Available:
                        return "AVAILABLE";
                    case Access::Cleared:
                        return "CLEARED";
                    case Access::ContentPending:
                        return "NOT YET AVAILABLE";
                    case Access::TrainingRequired:
                        return "TRAINING REQUIRED";
                    case Access::StoryLocked:
                        return "PRIOR SECTOR REQUIRED";
                    default:
                        return "ACCESS DENIED";
                }
            }

            std::optional<LevelID> missingQualification(LevelID id) const{
                if (dev_ || id.chapter < 1 || id.chapter > 9)
                    return {};
                return CampaignProgress::missingTraining(id, progress_.completed);
            }

            std::optional<LevelID> requiredTrainingTarget() const{
                if (!trainingRequired())
                    return {};
                auto id = pendingMission();
                if (!id)
                    return {};
                auto target = missingQualification(*id);
                return target && unlocked(*target) ? target : std::nullopt;
            }

            bool returnMissionAvailable() const{
                const auto id = pendingMission();
                return !dev_ && id && unlocked(*id);
            }

            static constexpr std::size_t trainingPageSize = 5;

            std::size_t trainingPageCount() const{
                return std::max<std::size_t>(1, (levels(chapter).size() + trainingPageSize - 1) /
                                                    trainingPageSize);
            }

            std::size_t trainingPage() const{
                return trainingPage_;
            }

            std::vector<const LevelData *> visibleLevels() const{
                auto ls = levels(chapter);
                const auto begin = std::min(trainingPage_ * trainingPageSize, ls.size());
                const auto end = std::min(begin + trainingPageSize, ls.size());
                return {ls.begin() + begin, ls.begin() + end};
            }

            void changeTrainingPage(int direction){
                if (direction == 0)
                    return;
                if (direction < 0 && trainingPage_ > 0)
                    --trainingPage_;
                else if (direction > 0 && trainingPage_ + 1 < trainingPageCount())
                    ++trainingPage_;
                else
                    return;
                selected = 0;
            }

            std::size_t levelNavigationCount() const{
                return visibleLevels().size() + 2 + ((chapter == 0 || trainingPageCount() > 1) ? 2 : 0) +
                       (chapter == 0 && returnMissionAvailable() ? 1 : 0);
            }

            std::size_t qualificationCount() const{
                std::size_t n = 0;
                for (int i = 1; i <= 14; ++i)
                    if (completed({0, i}))
                        ++n;
                return n;
            }

            std::optional<LevelID> selectionTarget(int ch) const{
                const auto next = ch == 0 ? nextTraining() : pendingMission();
                if (progress_.lastPlayed && progress_.lastPlayed->chapter == ch &&
                    unlocked(*progress_.lastPlayed) && !completed(*progress_.lastPlayed))
                    return progress_.lastPlayed;
                if (next && next->chapter == ch && unlocked(*next))
                    return next;
                if (progress_.lastPlayed && progress_.lastPlayed->chapter == ch &&
                    unlocked(*progress_.lastPlayed))
                    return progress_.lastPlayed;
                for (const auto *l : levels(ch))
                    if (unlocked({ch, l->id}))
                        return LevelID{ch, l->id};
                return {};
            }

            int campaignFocus() const{
                if (progress_.lastPlayed && progress_.lastPlayed->chapter > 0 &&
                    chapterAccessible(progress_.lastPlayed->chapter) && !completed(*progress_.lastPlayed))
                    return progress_.lastPlayed->chapter;
                if (auto next = pendingMission(); next && chapterAccessible(next->chapter))
                    return next->chapter;
                if (progress_.lastPlayed && progress_.lastPlayed->chapter > 0 &&
                    chapterAccessible(progress_.lastPlayed->chapter))
                    return progress_.lastPlayed->chapter;
                for (const auto &c : catalog_.chapters)
                    if (c.id > 0 && chapterAccessible(c.id))
                        return c.id;
                return 0;
            }

            void openTraining(){
                chapter = 0;
                show(MenuPage::Levels);
                if (auto next = selectionTarget(0))
                    selectSector(*next);
            }

            void selectSector(LevelID id){
                if (id.chapter != chapter)
                    return;
                const auto ls = levels(id.chapter);
                for (std::size_t i = 0; i < ls.size(); ++i)
                    if (ls[i]->id == id.stage){
                        trainingPage_ = i / trainingPageSize;
                        selected = i % trainingPageSize;
                        return;
                    }
            }

            bool completed(LevelID id) const{
                return !dev_ && id.chapter == 10 ? completedSecrets_.count(id) != 0
                                                 : progress_.completed.count(id) != 0;
            }

            bool markPlayed(LevelID id, bool direct = false){
                (void)direct;
                if (!unlocked(id))
                    return false;
                if (!dev_ && id.chapter == 10){
                    replayLevel_.reset();
                    return true;
                }
                const bool replay = completed(id);
                auto old = progress_;
                progress_.lastPlayed = id;
                if (!persist()){
                    progress_ = std::move(old);
                    return false;
                }
                replayLevel_ = replay ? std::optional<LevelID>{id} : std::nullopt;
                newlyAuthorizedMission_.reset();
                return true;
            }

            // An ordinary TIMELINES 5 snapshot, appended after the real decision points.
            // No progress, awards or ending records change until playback has finished.
            bool saveFinaleVictory(const GameplaySession &s){
                if (dev_ || !timelinePath_ || timelineBlocked_ || !unlocked({9, 3}) ||
                    s.state() != GameplaySession::State::Victory || !s.objectivesReady() ||
                    !s.finaleVariant() || s.finaleVariant() != timelineStory().resolvedEnding())
                    return false;
                if (timelineStory().completedEnding())
                    return true;
                const auto stats = s.completionStats();
                if (!stats || !stats->intel.empty())
                    return false; // No intel terminals in current variants.
                auto next = timelines_;
                auto &points = next.timelines[next.active].checkpoints;
                if (!points.empty() && finaleReceipt(points.back().id))
                    points.pop_back();
                const auto key = "victory93-" + std::to_string(int(*s.finaleVariant())) + "-" +
                                 std::to_string(stats->rewinds) + "-" + std::to_string(stats->peakEchoes) +
                                 "-" + std::to_string(stats->simulationTicks) + "-" +
                                 std::to_string(stats->objectivesCompleted);
                return next.checkpoint(key) && commitTimeline(std::move(next));
            }

            bool resumeFinale(GameplaySession &s, NarrativePlayback &n) const{
                if (dev_ || !timelinePath_ || timelineBlocked_ || !unlocked({9, 3}) || completed({9, 3}) ||
                    !s.finaleVariant() || s.finaleVariant() != timelineStory().resolvedEnding() ||
                    timelineStory().completedEnding() || s.state() != GameplaySession::State::Playing ||
                    s.simulationTicks())
                    return false;
                const auto &points = timelines_.timelines[timelines_.active].checkpoints;
                if (points.empty() || !finaleReceipt(points.back().id))
                    return false;
                const auto &proof = points.back().snapshot;
                if (proof.story.resolvedEnding() != s.finaleVariant() || proof.story.completedEnding() ||
                    !proof.progress.completed.count({9, 2}) || proof.progress.completed.count({9, 3}))
                    return false;
                AttemptStats stats{};
                stats.level = {9, 3};
                stats.objectivesTotal = s.level().runtime.objectives.size();
                std::istringstream in(points.back().id.substr(10));
                int route;
                char a, b, c, d;
                if (!(in >> route >> a >> stats.rewinds >> b >> stats.peakEchoes >> c >>
                      stats.simulationTicks >> d >> stats.objectivesCompleted) ||
                    a != '-' || b != '-' || c != '-' || d != '-' || !in.eof() ||
                    route != int(*s.finaleVariant()) || stats.rewinds < 0 || stats.rewinds > 2 ||
                    stats.peakEchoes > std::size_t(stats.rewinds) || !stats.simulationTicks ||
                    stats.simulationTicks > 3600 || stats.objectivesCompleted != stats.objectivesTotal ||
                    !n.resumeDebrief(s))
                    return false;
                s.restoredDebrief_ = stats;
                return true;
            }

            bool complete(LevelID id, const StoryState *story = nullptr,
                          std::optional<AttemptStats> stats = {}){
                if (stats &&
                    (stats->level.chapter != id.chapter || stats->level.stage != id.stage ||
                     stats->rewinds < 0 || stats->peakEchoes > static_cast<std::size_t>(stats->rewinds)))
                    return false;
                if (!unlocked(id))
                    return false;
                if (!dev_ && id.chapter == 9 && id.stage >= 2){
                    if (!story || !story->resolvedEnding() ||
                        (id.stage == 3 && story->completedEnding() != story->resolvedEnding())){
                        saveError = true;
                        return false;
                    }
                }
                if (!dev_ && id.chapter == 10){
                    if (id.stage == 8){
                        if (!timelinePath_ || timelineBlocked_ || !timelines_.endings.secretEpilogueAvailable())
                            return false;
                        auto next = timelines_;
                        next.epilogueCleared = true;
                        return commitTimeline(std::move(next));
                    }
                    if (!completed(id))
                        return false;
                    return persist(story, stats);
                }
                auto old = progress_;
                const bool firstClear = progress_.completed.insert(id).second;
                if (!progress_.lastPlayed)
                    progress_.lastPlayed = id;
                if (!persist(story, stats)){
                    progress_ = std::move(old);
                    return false;
                }
                if (firstClear){
                    newlyAuthorizedMission_.reset();
                    if (!dev_ && id.chapter == 0){
                        const auto mission = pendingMission();
                        if (mission && unlocked(*mission) &&
                            !CampaignProgress::playable(catalog_, *mission, old.completed))
                            newlyAuthorizedMission_ = mission;
                    }
                }
                return true;
            }

            LevelID resume() const{
                if (dev_)
                    return progress_.lastPlayed.value_or(
                        LevelCatalog::first(catalog_, true).value_or(LevelID{99, 1}));
                return CampaignProgress::resume(catalog_, progress_);
            }

            bool hasPlayed() const{
                return progress_.lastPlayed.has_value();
            }

            bool newGame(){
                newlyAuthorizedMission_.reset();
                if (timelinePath_){
                    if (timelineBlocked_ || timelines_.timelines.size() >= 128)
                        return false;
                    auto next = timelines_;
                    next.timelines.push_back({});
                    next.active = next.timelines.size() - 1;
                    if (!commitTimeline(std::move(next)))
                        return false;
                    show(MenuPage::Start);
                    status = "New timeline initialized. Select an operation to begin.";
                    return true;
                }
                auto old = progress_;
                progress_ = {};
                if (!persist()){
                    progress_ = std::move(old);
                    return false;
                }
                discoveredSecrets_.clear();
                completedSecrets_.clear();
                show(MenuPage::Start);
                status = "Progress reset. Select an operation to begin.";
                return true;
            }

            void switchProfile(std::optional<std::filesystem::path> path){
                replayLevel_.reset();
                newlyAuthorizedMission_.reset();
                resetArchiveBrowser();
                timelinePath_.reset();
                timelineBlocked_ = false;
                timelines_ = TimelineStore{};
                save_.reset();
                progress_ = {};
                saveError = false;
                status.clear();
                discoveredSecrets_.clear();
                completedSecrets_.clear();
                if (!path || dev_)
                    return;
                save_.emplace(*path);
                progress_ = CampaignProgress::restore(catalog_, save_->load());
            }

            // Runtime uses one authoritative file; legacy profile API remains available
            // for migration/tools. Never fall back to stale progress if timelines exist.
            void switchTimelineProfile(std::optional<std::filesystem::path> path){
                switchProfile(std::nullopt);
                if (!path || dev_)
                    return;
                timelinePath_ = *path;
                *timelinePath_ += ".timelines";
                std::error_code ec;
                auto bak = *timelinePath_;
                bak += ".bak";
                const bool exists = std::filesystem::exists(*timelinePath_, ec);
                if (ec){
                    timelineBlocked_ = saveError = true;
                    status = "Unable to read operation records.";
                    return;
                }
                const bool backupExists = std::filesystem::exists(bak, ec);
                if (ec){
                    timelineBlocked_ = saveError = true;
                    return;
                }
                if (auto loaded = TimelineStore::load(*timelinePath_)){
                    timelines_ = std::move(*loaded);
                    projectTimeline();
                    return;
                }
                if (exists || backupExists){
                    timelineBlocked_ = saveError = true;
                    status = "Unable to recover operation records.";
                    return;
                }
                auto legacyBak = *path;
                legacyBak += ".bak";
                const bool legacyExists = std::filesystem::exists(*path, ec);
                if (ec){
                    timelineBlocked_ = saveError = true;
                    status = "Unable to read previous progress.";
                    return;
                }
                const bool legacyBackupExists = std::filesystem::exists(legacyBak, ec);
                SaveManager legacy(*path);
                if (ec || ((legacyExists || legacyBackupExists) && !legacy.hasValidSave())){
                    timelineBlocked_ = saveError = true;
                    status = "Unable to recover previous progress.";
                    return;
                }
                timelines_.timelines[0].current.progress = CampaignProgress::restore(catalog_, legacy.load());
                projectTimeline();
                if (!timelines_.save(*timelinePath_)){
                    timelineBlocked_ = saveError = true;
                    status = "Unable to initialize operation records.";
                }
            }

            const StoryState &timelineStory() const{
                return timelines_.timelines[timelines_.active].current.story;
            }

            const TimelineStore &timelineStore() const{
                return timelines_;
            }

            bool saveStory(const StoryState &story){
                if (!timelinePath_ || dev_)
                    return true;
                if (timelineBlocked_)
                    return false;
                if (timelineStory().samePersistentState(story) && !saveError)
                    return true;
                return persist(&story);
            }

            // Save the pre-decision snapshot and the new decision in one transaction.
            bool confirmStoryChoice(const StoryState &before, StoryDecision key, StoryOption option){
                if (!timelinePath_ || dev_)
                    return true;
                if (timelineBlocked_)
                    return false;
                auto next = timelines_;
                auto &current = next.timelines[next.active].current;
                // Keep earned intel and its read state in both the checkpoint and the live branch.
                current.story = before;
                current.story.leaveAttempt();
                current.progress = progress_;
                if (!before.decision(key) && !ensureCheckpoint(next, key))
                    return false;
                if (!current.story.select(key, option))
                    return false;
                return commitTimeline(std::move(next));
            }

            bool forkTimeline(const std::string &id){
                if (!timelinePath_ || timelineBlocked_)
                    return false;
                auto next = timelines_;
                if (!next.fork(id))
                    return false;
                // A checkpoint fork retains qualifications from its source run, not unrelated new games.
                for (auto level : progress_.completed)
                    if (level.chapter == 0)
                        next.timelines[next.active].current.progress.completed.insert(level);
                return commitTimeline(std::move(next));
            }

            bool activateTimeline(std::size_t index){
                if (!timelinePath_ || timelineBlocked_)
                    return false;
                auto next = timelines_;
                if (!next.activate(index))
                    return false;
                return commitTimeline(std::move(next));
            }

            // Read only earned records; reading is an account transaction, never a story event.
            std::vector<ArchiveView> archive(ArchiveSection section) const{
                if (reviewingIntel())
                    return missionRecords_;
                if (dev_ || !timelinePath_ || timelineBlocked_)
                    return {};
                return archiveView(timelines_, section);
            }

            bool readArchive(const std::string &id){
                if (dev_ || !timelinePath_ || timelineBlocked_)
                    return false;
                const auto *e = archiveEntry(id);
                if (const auto *profile = intelProfile(id)){
                    (void)profile;
                    const auto &current = timelines_.timelines[timelines_.active].current;
                    if (!current.intel.count(id))
                        return false;
                    if (current.intelRead.count(id))
                        return true;
                    auto next = timelines_;
                    next.timelines[next.active].current.intelRead.insert(id);
                    return commitTimeline(std::move(next));
                }
                if (!e || !archiveEarned(timelines_, *e))
                    return false;
                if (timelines_.archiveRead.count(id))
                    return true;
                auto next = timelines_;
                next.archiveRead.insert(id);
                return commitTimeline(std::move(next));
            }

            std::vector<TimelineArchiveView> timelineArchive() const{
                if (dev_ || !timelinePath_ || timelineBlocked_)
                    return {};
                return timelineArchiveView(timelines_);
            }

            TimelinePanel timelinePanel() const{
                return timelinePanel_;
            }

            std::optional<std::size_t> timelineIndex() const{
                return timelineIndex_;
            }

            AccountForm timelineName;

            bool openTimeline(std::size_t index){
                if (page_ != MenuPage::Archive || archiveSection_ != ArchiveSection::Timeline ||
                    timelinePanel_ != TimelinePanel::List || index / 5 != archivePage_ ||
                    index >= timelineArchive().size())
                    return false;
                timelineIndex_ = index;
                timelinePanel_ = TimelinePanel::Detail;
                selected = 0;
                status.clear();
                return true;
            }

            bool requestTimeline(TimelinePanel action, std::size_t checkpoint = 0){
                if (page_ != MenuPage::Archive || timelinePanel_ != TimelinePanel::Detail || !timelineIndex_ ||
                    *timelineIndex_ >= timelineArchive().size())
                    return false;
                auto i = *timelineIndex_;
                const auto &t = timelines_.timelines[i];
                if ((action == TimelinePanel::Switch || action == TimelinePanel::Delete) &&
                    i == timelines_.active)
                    return false;
                if (action == TimelinePanel::Branch &&
                    (checkpoint >= t.checkpoints.size() || timelines_.timelines.size() >= 128))
                    return false;
                if (action != TimelinePanel::Switch && action != TimelinePanel::Delete &&
                    action != TimelinePanel::Rename && action != TimelinePanel::Branch)
                    return false;
                timelineCheckpoint_ = checkpoint;
                timelinePanel_ = action;
                selected = action == TimelinePanel::Rename ? 0 : 1;
                status.clear();
                timelineName.clear();
                timelineName.setName(t.name);
                return true;
            }

            bool confirmTimeline(){
                if (page_ != MenuPage::Archive || !timelineIndex_ || !timelinePath_ || timelineBlocked_ ||
                    *timelineIndex_ >= timelines_.timelines.size())
                    return false;
                auto next = timelines_;
                auto i = *timelineIndex_;
                auto action = timelinePanel_;
                if (action == TimelinePanel::Rename){
                    if (!TimelineStore::validName(timelineName.values[0])){
                        status = "Enter a name (1-24 letters, digits, hyphens or underscores).";
                        return false;
                    }
                    next.timelines[i].name = timelineName.values[0];
                } else if (action == TimelinePanel::Switch){
                    if (i == next.active || !next.activate(i))
                        return false;
                } else if (action == TimelinePanel::Delete){
                    if (i == next.active || next.timelines.size() <= 1)
                        return false;
                    for (const auto &e : archiveEntries)
                        if (archiveEarned(next, e))
                            next.permanentRecords.insert(e.id);
                    next.timelines.erase(next.timelines.begin() + i);
                    if (i < next.active)
                        --next.active;
                } else if (action == TimelinePanel::Branch){
                    if (timelineCheckpoint_ >= next.timelines[i].checkpoints.size())
                        return false;
                    auto id = next.timelines[i].checkpoints[timelineCheckpoint_].id;
                    auto progress = next.timelines[i].current.progress;
                    if (!next.activate(i) || !next.fork(id))
                        return false;
                    for (auto level : progress.completed)
                        if (level.chapter == 0)
                            next.timelines[next.active].current.progress.completed.insert(level);
                } else
                    return false;
                if (!commitTimeline(std::move(next))){
                    status = "Unable to save timeline changes. Try again.";
                    return false;
                }
                if (action == TimelinePanel::Switch || action == TimelinePanel::Branch){
                    show(MenuPage::Start);
                    status = "Timeline synchronized. Select an operation.";
                } else{
                    timelineIndex_.reset();
                    timelinePanel_ = TimelinePanel::List;
                    archivePage_ = std::min(archivePage_, archivePageCount() - 1);
                    selected = 0;
                    status = action == TimelinePanel::Delete ? "Timeline removed." : "Timeline renamed.";
                }
                return true;
            }

            bool reviewingIntel() const{
                return !missionRecords_.empty();
            }

            bool reviewIntel(const AttemptStats &stats){
                if (page_ != MenuPage::Victory || saveError)
                    return false;
                std::vector<ArchiveView> records;
                for (const auto &p : terminalProfiles){
                    if (p.chapter != stats.level.chapter || p.stage != stats.level.stage ||
                        !stats.intel.count(p.id))
                        continue;
                    bool read = false;
                    if (timelineEnabled()){
                        const auto &snapshot = timelines_.timelines.at(timelines_.active).current;
                        if (!snapshot.intel.count(p.id))
                            continue;
                        read = snapshot.intelRead.count(p.id) != 0;
                    }
                    records.push_back({p.id, p.title, p.body, true, read});
                }
                if (records.empty())
                    return false;
                show(MenuPage::Archive);
                missionRecords_ = std::move(records);
                return true;
            }

            ArchiveSection archiveSection() const{
                return archiveSection_;
            }

            std::size_t archivePage() const{
                return archivePage_;
            }

            std::size_t archivePageCount() const{
                auto n = archiveSection_ == ArchiveSection::Timeline ? timelineArchive().size()
                                                                     : archive(archiveSection_).size();
                return std::max<std::size_t>(1, (n + 4) / 5);
            }

            void selectArchiveSection(int section){
                if (reviewingIntel() || page_ != MenuPage::Archive || timelinePanel_ != TimelinePanel::List ||
                    section < 0 || section > 4)
                    return;
                timelinePanel_ = TimelinePanel::List;
                timelineIndex_.reset();
                archiveSection_ = ArchiveSection(section);
                archivePage_ = 0;
                archiveRecord_.clear();
                selected = std::size_t(section);
                status.clear();
            }

            void changeArchivePage(int direction){
                if (page_ != MenuPage::Archive || timelinePanel_ != TimelinePanel::List)
                    return;
                if (direction < 0 && archivePage_ > 0)
                    --archivePage_;
                if (direction > 0 && archivePage_ + 1 < archivePageCount())
                    ++archivePage_;
                archiveRecord_.clear();
                selected = 0;
                status.clear();
            }

            bool openArchiveRecord(std::size_t index){
                if (page_ != MenuPage::Archive || archiveSection_ == ArchiveSection::Timeline)
                    return false;
                auto entries = archive(archiveSection_);
                if (index >= entries.size() || index / 5 != archivePage_ || !entries[index].unlocked)
                    return false;
                if ((!reviewingIntel() || timelineEnabled()) && !readArchive(entries[index].id)){
                    status = "Unable to save record access. Try again.";
                    return false;
                }
                if (reviewingIntel())
                    missionRecords_[index].read = true;
                archiveRecord_ = entries[index].id;
                documentPage_ = 0;
                selected = index % 5;
                status.clear();
                return true;
            }

            std::optional<ArchiveView> currentArchiveRecord() const{
                if (page_ != MenuPage::Archive || archiveRecord_.empty())
                    return {};
                for (auto v : archive(archiveSection_))
                    if (v.unlocked && v.id == archiveRecord_)
                        return v;
                return {};
            }

            std::size_t documentPage() const{
                return documentPage_;
            }

            std::size_t documentPageCount() const{
                const auto v = currentArchiveRecord();
                return v ? std::max<std::size_t>(1, archiveDocument(*v).pages.size()) : 1;
            }

            void changeDocumentPage(int direction){
                if (!currentArchiveRecord())
                    return;
                if (direction < 0 && documentPage_ > 0)
                    --documentPage_;
                if (direction > 0 && documentPage_ + 1 < documentPageCount())
                    ++documentPage_;
            }

            bool timelineEnabled() const{
                return timelinePath_.has_value();
            }

            bool persistent() const{
                return save_.has_value() || timelineEnabled();
            }

            bool saveError = false;
            std::string status;
            DisplaySettings display{};

            bool developer() const{
                return dev_;
            }

            std::size_t selected = 0;
            int chapter = 0;
            int settingsTab = 0;
            PersonalSettings personal{};
            AccountForm auth;
            std::string agent;

        private:
            ArchiveSection archiveSection_ = ArchiveSection::Research;
            std::size_t archivePage_ = 0;
            std::string archiveRecord_;
            std::size_t documentPage_ = 0;
            std::vector<ArchiveView> missionRecords_;
            TimelinePanel timelinePanel_ = TimelinePanel::List;
            std::optional<std::size_t> timelineIndex_;
            std::size_t timelineCheckpoint_ = 0;

            void resetArchiveBrowser(){
                missionRecords_.clear();
                timelinePanel_ = TimelinePanel::List;
                timelineIndex_.reset();
                timelineName.clear();
                archiveSection_ = ArchiveSection::Research;
                archivePage_ = 0;
                archiveRecord_.clear();
            }

            LevelCatalogData catalog_;
            bool dev_;
            std::optional<LevelID> replayLevel_;
            std::optional<LevelID> newlyAuthorizedMission_;
            std::set<LevelID> discoveredSecrets_, completedSecrets_;
            std::size_t trainingPage_ = 0;
            MenuPage page_ = MenuPage::Main, settingsReturn_ = MenuPage::Main, exitReturn_ = MenuPage::Main;

            void projectTimeline(){
                auto raw = timelines_.timelines[timelines_.active].current.progress;
                // A fresh New Game starts with no training or campaign completion.
                progress_ = CampaignProgress::restore(catalog_, raw);
                syncStoryAccess(timelineStory());
            }

            static bool ensureCheckpoint(TimelineStore &store, StoryDecision key){
                const auto id = "decision-" + std::to_string(int(key));
                auto &branch = store.timelines[store.active];
                for (auto &checkpoint : branch.checkpoints)
                    if (checkpoint.id == id){
                        // A fork can earn new evidence before signing. Refresh only its own
                        // unsigned snapshot, never the original or a resolved replay.
                        if (key == StoryDecision::Finale && !branch.current.story.decision(key)){
                            checkpoint.snapshot = branch.current;
                            checkpoint.snapshot.story.leaveAttempt();
                        }
                        return true;
                    }
                return store.checkpoint(id);
            }

            bool commitTimeline(TimelineStore next){
                for (const auto &e : archiveEntries)
                    if (archiveEarned(next, e))
                        next.permanentRecords.insert(e.id);
                if (timelineBlocked_ || !timelinePath_ || !next.save(*timelinePath_)){
                    saveError = true;
                    return false;
                }
                timelines_ = std::move(next);
                saveError = false;
                projectTimeline();
                return true;
            }

            bool persist(const StoryState *story = nullptr, std::optional<AttemptStats> stats = {}){
                if (dev_)
                    return true;
                CampaignProgress::refresh(catalog_, progress_);
                if (timelinePath_){
                    auto next = timelines_;
                    auto &current = next.timelines[next.active].current;
                    if (story){
                        // Runtime decisions (e.g. 9-2 core operation) have no ChoiceBeat.
                        // Snapshot the previous committed state before publishing the event.
                        for (auto key : {StoryDecision::Energy, StoryDecision::Trust, StoryDecision::Finale})
                            if (!current.story.decision(key) && story->decision(key) &&
                                !ensureCheckpoint(next, key)){
                                saveError = true;
                                return false;
                            }
                        current.story = *story;
                        current.story.leaveAttempt();
                        next.endings.record(current.story);
                        auto &points = next.timelines[next.active].checkpoints;
                        if (story->completedEnding() && !points.empty() && finaleReceipt(points.back().id))
                            points.pop_back();
                    }
                    current.progress = progress_;
                    if (stats)
                        for (const auto &key : stats->intel)
                            if (const auto *p = intelProfile(key);
                                p && p->chapter == stats->level.chapter && p->stage == stats->level.stage)
                                current.intel.insert(key);
                    if (stats && stats->level.chapter >= 0 && stats->level.chapter <= 10){
                        next.gameplayAwards.insert(stats->rewinds ? GameplayAward::RewindClear
                                                                  : GameplayAward::NoRewind);
                        if (stats->peakEchoes >= 2)
                            next.gameplayAwards.insert(GameplayAward::EchoTeam);
                    }
                    return commitTimeline(std::move(next));
                }
                if (!save_)
                    return true;
                saveError = !save_->save(progress_);
                return !saveError;
            }

            TimelineStore timelines_;
            std::optional<std::filesystem::path> timelinePath_;
            bool timelineBlocked_ = false;
            std::optional<SaveManager> save_;
            SaveData progress_;
    };
} // namespace chrono
