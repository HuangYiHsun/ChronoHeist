#pragma once
#include "Narrative/NarrativePlayback.h"
#include "Platform/AllegroAssetManager.h"
#include "Platform/AllegroViewport.h"

namespace chrono {
    class AllegroNarrativeRenderer {
        public:
            explicit AllegroNarrativeRenderer(AllegroAssetManager &assets) : assets_(assets){}

            inline static const FloatRect skipButton{{1100, 28}, {140, 42}};
            inline static const FloatRect historyButton{{928, 28}, {156, 42}};

            static FloatRect choiceButton(std::size_t index){
                return {{220.f, 286.f + float(index) * 78.f}, {840.f, 60.f}};
            }

            inline static const FloatRect confirmChoiceButton{{830, 608}, {230, 40}};
            void draw(const NarrativePlayback &, Vec2i screen, bool saveFailed = false);

            void scroll(int direction){
                historyOffset_ = std::max(0, historyOffset_ + direction);
            }

            void resetHistoryScroll(){
                historyOffset_ = 0;
            }

        private:
            AllegroAssetManager &assets_;
            int historyOffset_ = 0;
    };
}
