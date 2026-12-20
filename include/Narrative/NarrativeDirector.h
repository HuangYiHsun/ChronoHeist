#pragma once

#include "Narrative/NarrativeCatalog.h"
#include "Levels/LevelTransition.h"

#include <deque>
#include <optional>
#include <set>

namespace chrono {
    struct NarrativeCompletion {
            std::string sceneId;
            bool skipped;
    };

    struct NarrativeAdvance {
            bool changed = false;
            std::optional<NarrativeCompletion> completion;
    };

    // Owns immutable scene data and the current playback queue, independent of simulation and Allegro.
    // The caller forwards each lifecycle notice and emitted level event exactly once (N5).
    class NarrativeDirector {
        public:
            explicit NarrativeDirector(NarrativeCatalog catalog = {});
            bool onLifecycle(const LevelLifecycleNotice &notice);
            bool onLevelEvent(LevelID level, const std::string &eventId);
            void leaveLevel();   // Cancel unfinished scenes; preserve session history.
            void resetSession(); // For a new profile/session; no persistent writes here.
            const NarrativeScene *activeScene() const;
            const NarrativeBeat *currentBeat() const;

            std::size_t beatIndex() const{
                return beat_;
            }

            std::size_t queuedCount() const{
                return queue_.size();
            } // Includes active scene.

            bool blocksGameplay() const{
                return !queue_.empty();
            }

            NarrativeAdvance advance();
            NarrativeAdvance skip(); // Stops at mandatory choices, never decides.

            const StoryState &story() const{
                return story_;
            }

            void restoreStory(const StoryState &state){
                resetSession();
                story_ = state;
                story_.leaveAttempt();
            }

            bool developerScene() const{
                return level_ && level_->chapter == 99;
            }

            bool completeSector(LevelID level, std::optional<Ending> variant = {}){
                if (!isCurrent(level))
                    return false;
                if (level.chapter == 10 && level.stage == 8)
                    return true; // Account-scoped completion is authorized by MenuFlow.
                if (level.chapter == 9 && level.stage == 3)
                    return variant && story_.completeFinale(level, *variant);
                return story_.completeSector(level);
            }

            const ChoiceBeat *choice() const;
            bool choiceAvailable(std::size_t index) const;
            NarrativeAdvance choose(std::size_t index);
            bool canSkip() const;
            bool advanceEndsScene() const;
            bool skipEndsScene() const;

        private:
            bool dispatch(NarrativeTrigger trigger, const std::string &cue);
            NarrativeAdvance finish(bool skipped);
            bool isCurrent(LevelID level) const;
            void cancelPlayback();
            bool eligible(const NarrativeBeat &b) const;
            std::size_t nextEligible(std::size_t start) const;
            NarrativeAdvance step();
            void normalizeFront();
            NarrativeCatalog catalog_;
            StoryState story_;
            std::optional<LevelID> level_;
            std::deque<std::string> queue_;
            std::size_t beat_ = 0;
            std::set<std::string> visitCompleted_, sessionCompleted_;
    };
} // namespace chrono
