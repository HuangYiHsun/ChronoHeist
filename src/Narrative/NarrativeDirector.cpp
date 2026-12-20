#include "Narrative/NarrativeDirector.h"

#include <algorithm>
#include <utility>

namespace chrono {
    NarrativeDirector::NarrativeDirector(NarrativeCatalog catalog) : catalog_(std::move(catalog)){}

    bool NarrativeDirector::isCurrent(LevelID level) const{
        return level_ && level_->chapter == level.chapter && level_->stage == level.stage;
    }

    void NarrativeDirector::cancelPlayback(){
        queue_.clear();
        beat_ = 0;
    }

    void NarrativeDirector::leaveLevel(){
        cancelPlayback();
        visitCompleted_.clear();
        level_.reset();
        story_.leaveAttempt();
    }

    void NarrativeDirector::resetSession(){
        leaveLevel();
        sessionCompleted_.clear();
        story_ = StoryState{};
    }

    bool NarrativeDirector::onLifecycle(const LevelLifecycleNotice &notice){
        if (notice.kind == LevelLifecycleKind::Entered){
            leaveLevel();
            level_ = notice.level;
            return dispatch(NarrativeTrigger::Entry, notice.cue);
        }
        if (!isCurrent(notice.level))
            return false;
        if (notice.kind == LevelLifecycleKind::Restarted){
            cancelPlayback();
            story_.leaveAttempt();
            return false;
        }
        if (notice.kind == LevelLifecycleKind::Completed)
            return dispatch(NarrativeTrigger::Completion, notice.cue);
        return false;
    }

    bool NarrativeDirector::onLevelEvent(LevelID level, const std::string &eventId){
        if (!isCurrent(level))
            return false;
        const bool changed = story_.runtimeEvent(level, eventId);
        // An incomplete bench submission yields the local record, never the coordinates.
        if (level.chapter == 8 && level.stage == 5 && eventId == "discover_h07" && !changed)
            return false;
        return dispatch(NarrativeTrigger::Event, eventId) || changed;
    }

    bool NarrativeDirector::dispatch(NarrativeTrigger trigger, const std::string &cue){
        if (!level_ || cue.empty())
            return false;
        const auto *scene = catalog_.resolve(*level_, trigger, cue);
        if (!scene)
            return false;
        if (scene->repeat == NarrativeRepeat::OncePerVisit && visitCompleted_.count(scene->id))
            return false;
        if (scene->repeat == NarrativeRepeat::OncePerSession && sessionCompleted_.count(scene->id))
            return false;
        if (std::find(queue_.begin(), queue_.end(), scene->id) != queue_.end())
            return false;
        queue_.push_back(scene->id);
        normalizeFront();
        return true;
    }

    const NarrativeScene *NarrativeDirector::activeScene() const{
        return queue_.empty() ? nullptr : catalog_.find(queue_.front());
    }

    const NarrativeBeat *NarrativeDirector::currentBeat() const{
        const auto *scene = activeScene();
        return scene ? &scene->beats[beat_] : nullptr;
    }

    bool NarrativeDirector::eligible(const NarrativeBeat &b) const{
        if (const auto *conditional = std::get_if<ConditionalDialogueBeat>(&b))
            return story_.decision(conditional->decision) == conditional->option;
        return true;
    }

    std::size_t NarrativeDirector::nextEligible(std::size_t start) const{
        const auto *scene = activeScene();
        while (start < scene->beats.size() && !eligible(scene->beats[start]))
            ++start;
        return start;
    }

    void NarrativeDirector::normalizeFront(){
        while (const auto *scene = activeScene()){
            beat_ = nextEligible(beat_);
            if (beat_ < scene->beats.size())
                return;
            if (scene->repeat == NarrativeRepeat::OncePerVisit)
                visitCompleted_.insert(scene->id);
            if (scene->repeat == NarrativeRepeat::OncePerSession)
                sessionCompleted_.insert(scene->id);
            queue_.pop_front();
            beat_ = 0;
        }
    }

    const ChoiceBeat *NarrativeDirector::choice() const{
        const auto *b = currentBeat();
        return b ? std::get_if<ChoiceBeat>(b) : nullptr;
    }

    bool NarrativeDirector::choiceAvailable(std::size_t index) const{
        const auto *c = choice();
        return c && index < c->options.size() && story_.canSelect(c->decision, c->options[index].value);
    }

    NarrativeAdvance NarrativeDirector::choose(std::size_t index){
        if (!choiceAvailable(index))
            return {};
        const auto *c = choice();
        if (!story_.select(c->decision, c->options[index].value))
            return {};
        return step();
    }

    NarrativeAdvance NarrativeDirector::step(){
        if (!activeScene())
            return {};
        const auto next = nextEligible(beat_ + 1);
        if (next < activeScene()->beats.size()){
            beat_ = next;
            return {true, std::nullopt};
        }
        return finish(false);
    }

    NarrativeAdvance NarrativeDirector::advance(){
        return choice() ? NarrativeAdvance{} : step();
    }

    bool NarrativeDirector::canSkip() const{
        return activeScene() && activeScene()->skippable && !choice();
    }

    bool NarrativeDirector::advanceEndsScene() const{
        return activeScene() && !choice() && nextEligible(beat_ + 1) == activeScene()->beats.size();
    }

    bool NarrativeDirector::skipEndsScene() const{
        if (!canSkip())
            return false;
        const auto &beats = activeScene()->beats;
        for (std::size_t i = beat_ + 1; i < beats.size(); ++i)
            if (std::holds_alternative<ChoiceBeat>(beats[i]))
                return false;
        return true;
    }

    NarrativeAdvance NarrativeDirector::skip(){
        if (!canSkip())
            return {};
        if (skipEndsScene())
            return finish(true);
        const auto &beats = activeScene()->beats;
        for (std::size_t i = beat_ + 1; i < beats.size(); ++i)
            if (std::holds_alternative<ChoiceBeat>(beats[i])){
                beat_ = i;
                return {true, std::nullopt};
            }
        return {};
    }

    NarrativeAdvance NarrativeDirector::finish(bool skipped){
        const auto *scene = activeScene();
        const auto id = scene->id;
        if (scene->repeat == NarrativeRepeat::OncePerVisit)
            visitCompleted_.insert(id);
        if (scene->repeat == NarrativeRepeat::OncePerSession)
            sessionCompleted_.insert(id);
        queue_.pop_front();
        beat_ = 0;
        normalizeFront();
        return {true, NarrativeCompletion{id, skipped}};
    }
} // namespace chrono
