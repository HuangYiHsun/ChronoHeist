#pragma once

#include "LevelID.h"
#include "Narrative/StoryState.h"

#include <map>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

struct LevelCatalogData;

namespace chrono {
    // Presentation-neutral beats. Archive references are resolved by the archive catalog.
    struct DialogueBeat {
            std::string speaker, text;
    };

    struct TitleBeat {
            std::string title, subtitle;
    };

    struct ArchiveBeat {
            std::string recordId;
    };

    struct ChoiceOption {
            StoryOption value;
            std::string label;
    };

    struct ChoiceBeat {
            StoryDecision decision;
            std::string speaker, prompt;
            std::vector<ChoiceOption> options;
    };

    struct ConditionalDialogueBeat {
            StoryDecision decision;
            StoryOption option;
            DialogueBeat dialogue;
    };

    using NarrativeBeat =
        std::variant<DialogueBeat, TitleBeat, ArchiveBeat, ChoiceBeat, ConditionalDialogueBeat>;
    enum class NarrativeRepeat { EveryTrigger, OncePerVisit, OncePerSession };
    enum class NarrativeTrigger { Entry, Event, Completion };
    enum class NarrativeChannel { Local, Secure, Archive, Override };

    struct NarrativeScene {
            std::string id;
            std::vector<NarrativeBeat> beats;
            NarrativeRepeat repeat = NarrativeRepeat::OncePerVisit;
            bool skippable = true;
            NarrativeChannel channel = NarrativeChannel::Local;
            std::string background = "ui_bg01_training";
    };

    struct NarrativeBinding {
            LevelID level;
            NarrativeTrigger trigger;
            std::string cue, sceneId;
    };

    class NarrativeCatalog {
        public:
            NarrativeCatalog(std::vector<NarrativeScene> scenes = {},
                             std::vector<NarrativeBinding> bindings = {});
            const NarrativeScene *find(const std::string &id) const;
            const NarrativeScene *resolve(LevelID level, NarrativeTrigger trigger,
                                          const std::string &cue) const;
            // Validate against the relevant campaign or lab catalog at content registration time.
            void validateAgainst(const LevelCatalogData &levels) const;

        private:
            using Key = std::tuple<LevelID, NarrativeTrigger, std::string>;
            std::map<std::string, NarrativeScene> scenes_;
            std::map<Key, std::string> bindings_;
    };
} // namespace chrono
