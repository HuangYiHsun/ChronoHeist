#pragma once
#include "Narrative/NarrativeDirector.h"
#include "Gameplay/GameplaySession.h"

#include <algorithm>
#include <cmath>

namespace chrono {
    // Session-local story and presentation state; no persistent campaign writes.
    // Completion is explicitly requested from Victory; navigation stays independent.
    NarrativeCatalog trainingNarrative(const LevelCatalogData &levels);

    class NarrativePlayback {
        public:
            explicit NarrativePlayback(NarrativeCatalog catalog) : director_(std::move(catalog)){}

            void resetSession(){
                core_.reset();
                director_.resetSession();
                pendingEnding_.reset();
                pending_.reset();
                debriefSeen_ = false;
                history_.clear();
                resetBeat();
            }

            void restoreStory(const StoryState &state){
                resetSession();
                director_.restoreStory(state);
            }

            void leaveLevel(){
                core_.reset();
                director_.leaveLevel();
                pendingEnding_.reset();
                pending_.reset();
                debriefSeen_ = false;
                resetBeat();
            }

            void lifecycle(GameplaySession &session){
                if (auto n = session.takeLifecycleNotice()){
                    core_.reset();
                    if (n->kind == LevelLifecycleKind::Completed){
                        if (!session.level().placeholder){
                            if (n->level.chapter == 9 && n->level.stage == 3)
                                pendingEnding_ = session.finaleVariant();
                            else
                                director_.completeSector(n->level);
                        }
                        pending_ = std::move(*n);
                    } else{
                        pendingEnding_.reset();
                        pending_.reset();
                        debriefSeen_ = false;
                        if (n->kind == LevelLifecycleKind::Restarted){
                            n->kind = LevelLifecycleKind::Entered;
                            n->cue = session.level().transition.entryCue;
                        }
                        director_.onLifecycle(*n);
                        resetBeat();
                    }
                }
            }

            const std::optional<MechanismID> &corePreview() const{
                return core_;
            }

            void cancelCore(){
                core_.reset();
            }

            bool coreAllowed() const{
                return core_ && story().canSelect(StoryDecision::Finale, *core_ == "release"
                                                                             ? StoryOption::ShutdownCore
                                                                             : StoryOption::MaintainCore);
            }

            bool tick(GameplaySession &session, const InputFrame &input, bool rewind, bool confirm = false){
                if (active() || core_){
                    if (active() || !confirm || !coreAllowed() || session.analysisFrozen() ||
                        session.state() != GameplaySession::State::Playing)
                        return false;
                    const auto station = core_;
                    cancelCore();
                    InputFrame action{};
                    action.interact = true;
                    const bool changed = session.simulate(action, false, station);
                    afterTick(session);
                    return changed;
                }
                if (session.level().chapter == 9 && session.level().id == 2 && input.interact && !rewind &&
                    !session.analysisFrozen() && session.state() == GameplaySession::State::Playing){
                    const auto &m = session.world().getMechanismManager();
                    const auto id = m.nearbyInteractionID(session.player().getBounds());
                    if (id && (*id == "release" || *id == "sustain") && m.getSignal("monitor_terminal")){
                        if (!m.getSignal("release") && !m.getSignal("sustain"))
                            core_ = id;
                        return false;
                    }
                }
                const bool discontinuity = session.tick(input, rewind);
                afterTick(session);
                return discontinuity;
            }

        private:
            // Only called immediately after an actual GameplaySession::tick.
            void afterTick(GameplaySession &session){
                const bool was = active();
                if (!session.level().placeholder && (session.state() == GameplaySession::State::Playing ||
                                                     session.state() == GameplaySession::State::Victory))
                    for (const auto &e : session.runtime().emitted())
                        director_.onLevelEvent({session.level().chapter, session.level().id}, e);
                lifecycle(session);
                if (!was && active())
                    resetBeat();
            }

        public:
            bool hasCompletion() const{
                return pending_.has_value() && !pending_->cue.empty();
            }

            bool completionPending() const{
                return hasCompletion() && !debriefSeen_;
            }

            bool beginCompletion(){
                if (!hasCompletion() || active())
                    return false;
                const bool started = director_.onLifecycle(*pending_);
                if (started){
                    debriefSeen_ = true;
                    resetBeat();
                }
                return started;
            }

            bool active() const{
                return director_.blocksGameplay();
            }

            const NarrativeBeat *beat() const{
                return director_.currentBeat();
            }

            std::size_t beatIndex() const{
                return director_.beatIndex();
            }

            const NarrativeScene *scene() const{
                return director_.activeScene();
            }

            bool historyOpen() const{
                return historyOpen_;
            }

            const std::vector<std::string> &history() const{
                return history_;
            }

            std::string text() const;
            std::string speaker() const;
            NarrativeChannel channel() const;
            std::string visibleText() const;

            float presentationSeconds() const{
                return elapsed_;
            }

            void update(float seconds){
                if (active() && !historyOpen_ && std::isfinite(seconds) && seconds > 0)
                    elapsed_ += seconds;
            }

            void toggleHistory(){
                if (active())
                    historyOpen_ = !historyOpen_;
            }

            const StoryState &story() const{
                return director_.story();
            }

            const ChoiceBeat *choice() const{
                return director_.choice();
            }

            bool choiceAvailable(std::size_t index) const{
                return director_.choiceAvailable(index);
            }

            std::size_t selectedChoice() const{
                return selectedChoice_;
            }

            void moveChoice(int direction);

            bool focusChoice(std::size_t index){
                if (historyOpen_ || !choiceAvailable(index))
                    return false;
                selectedChoice_ = index;
                return true;
            }

            bool choose(std::size_t index);
            bool choiceEndsPlayback(std::size_t index) const;

            bool canSkip() const{
                return !historyOpen_ && director_.canSkip();
            }

            bool advanceEndsPlayback() const{
                return active() && !historyOpen_ && director_.queuedCount() == 1 &&
                       director_.advanceEndsScene() && visibleText() == text();
            }

            bool skipEndsPlayback() const{
                return !historyOpen_ && director_.queuedCount() == 1 && director_.skipEndsScene();
            }

            void advance();
            void skip();

        private:
            friend class MenuFlow;

            bool resumeDebrief(GameplaySession &session){
                if (active() || session.finaleVariant() != story().resolvedEnding())
                    return false;
                leaveLevel();
                director_.onLifecycle({LevelLifecycleKind::Entered, {9, 3}, {}});
                pendingEnding_ = session.finaleVariant();
                pending_ = LevelLifecycleNotice{
                    LevelLifecycleKind::Completed, {9, 3}, session.level().transition.completionCue};
                if (beginCompletion()){
                    session.takeLifecycleNotice();
                    return true;
                }
                leaveLevel();
                return false;
            }

            // Only a real Victory supplies a variant. Viewing or skipping the last beat
            // consumes that authorization once, including when debrief is replayable.
            std::optional<Ending> pendingEnding_;

            void finishEnding(){
                if (!active() && debriefSeen_ && pending_ && pendingEnding_){
                    director_.completeSector(pending_->level, pendingEnding_);
                    pendingEnding_.reset();
                }
            }

            void resetBeat(){
                elapsed_ = 0;
                revealed_ = false;
                historyOpen_ = false;
                selectedChoice_ = 0;
                if (const auto *c = choice())
                    while (selectedChoice_ < c->options.size() && !choiceAvailable(selectedChoice_))
                        ++selectedChoice_;
            }

            std::size_t selectedChoice_ = 0;
            void remember();
            std::optional<MechanismID> core_;
            NarrativeDirector director_;
            std::optional<LevelLifecycleNotice> pending_;
            std::vector<std::string> history_;
            float elapsed_ = 0;
            bool revealed_ = false, historyOpen_ = false, debriefSeen_ = false;
    };
}
