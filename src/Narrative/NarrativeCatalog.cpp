#include "Narrative/NarrativeCatalog.h"
#include "Levels/LevelCatalog.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace chrono {
    namespace {
        bool present(const std::string &s){
            return std::any_of(s.begin(), s.end(), [](unsigned char c){ return !std::isspace(c); });
        }

        void require(bool valid, const char *message){
            if (!valid)
                throw std::invalid_argument(message);
        }

        bool validTrigger(NarrativeTrigger t){
            return t == NarrativeTrigger::Entry || t == NarrativeTrigger::Event ||
                   t == NarrativeTrigger::Completion;
        }
    }

    NarrativeCatalog::NarrativeCatalog(std::vector<NarrativeScene> scenes,
                                       std::vector<NarrativeBinding> bindings){
        for (auto &scene : scenes){
            require(present(scene.id) && !scene.beats.empty(), "Narrative scene needs ID and beats");
            require(scene.repeat == NarrativeRepeat::EveryTrigger ||
                        scene.repeat == NarrativeRepeat::OncePerVisit ||
                        scene.repeat == NarrativeRepeat::OncePerSession,
                    "Invalid narrative repeat policy");
            for (const auto &beat : scene.beats)
                std::visit(
                    [](const auto &b){
                        using T = std::decay_t<decltype(b)>;
                        if constexpr (std::is_same_v<T, DialogueBeat>)
                            require(present(b.text), "Empty dialogue text");
                        else if constexpr (std::is_same_v<T, TitleBeat>)
                            require(present(b.title), "Empty title");
                        else if constexpr (std::is_same_v<T, ArchiveBeat>)
                            require(present(b.recordId), "Empty archive reference");
                        else if constexpr (std::is_same_v<T, ChoiceBeat>){
                            require(present(b.prompt) && b.options.size() >= 2 && b.options.size() <= 4,
                                    "Choice needs prompt and 2-4 options");
                            std::set<StoryOption> values;
                            for (const auto &option : b.options){
                                require(validOption(b.decision, option.value) && present(option.label),
                                        "Invalid choice option");
                                require(values.insert(option.value).second, "Duplicate choice option");
                            }
                            // Every legal value must be represented so revisiting a scene
                            // never deadlocks on a previously confirmed choice.
                            require(values.size() == 2u, "Incomplete decision options");
                        } else
                            require(validOption(b.decision, b.option) && present(b.dialogue.text),
                                    "Invalid conditional dialogue");
                    },
                    beat);
            const auto id = scene.id;
            require(scenes_.emplace(id, std::move(scene)).second, "Duplicate narrative scene ID");
        }
        for (const auto &b : bindings){
            require(b.level.chapter >= 0 && b.level.stage > 0 && validTrigger(b.trigger) && present(b.cue),
                    "Invalid narrative binding");
            require(find(b.sceneId) != nullptr, "Narrative binding references unknown scene");
            require(bindings_.emplace(Key{b.level, b.trigger, b.cue}, b.sceneId).second,
                    "Duplicate narrative trigger binding");
        }
    }

    const NarrativeScene *NarrativeCatalog::find(const std::string &id) const{
        const auto it = scenes_.find(id);
        return it == scenes_.end() ? nullptr : &it->second;
    }

    const NarrativeScene *NarrativeCatalog::resolve(LevelID level, NarrativeTrigger trigger,
                                                    const std::string &cue) const{
        const auto it = bindings_.find(Key{level, trigger, cue});
        return it == bindings_.end() ? nullptr : find(it->second);
    }

    void NarrativeCatalog::validateAgainst(const LevelCatalogData &levels) const{
        for (const auto &item : bindings_){
            const auto &[id, trigger, cue] = item.first;
            const auto it = std::find_if(levels.levels.begin(), levels.levels.end(), [&](const LevelData &l){
                return l.chapter == id.chapter && l.id == id.stage;
            });
            require(it != levels.levels.end(), "Narrative binding references unknown level");
            auto matches = [&](const LevelData &data){
                const auto *it = &data;
                bool exists = false;
                switch (trigger){
                    case NarrativeTrigger::Entry:
                        exists = it->transition.entryCue == cue;
                        break;
                    case NarrativeTrigger::Completion:
                        exists = it->transition.completionCue == cue;
                        break;
                    case NarrativeTrigger::Event:
                        exists = std::any_of(it->runtime.events.begin(), it->runtime.events.end(),
                                             [&](const LevelEvent &e){ return e.id == cue; });
                        break;
                }
                return exists;
            };
            bool exists = matches(*it);
            if (id.chapter == 9 && id.stage == 3)
                for (const auto &op : levels.finaleVariants)
                    exists = exists || matches(op.second);
            require(exists, "Narrative binding references unknown level cue/event");
            // Final core action is a gameplay event in the campaign, not a dialogue menu.
            if (id.chapter != 99)
                for (const auto &beat : find(item.second)->beats)
                    if (const auto *choice = std::get_if<ChoiceBeat>(&beat))
                        require(choice->decision != StoryDecision::Finale,
                                "Finale choice UI is developer-only");
        }
    }
} // namespace chrono
