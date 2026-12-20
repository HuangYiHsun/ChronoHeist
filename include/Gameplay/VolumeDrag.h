#pragma once
#include "Platform/ViewportLayout.h"

namespace chrono {
    // Shared track geometry: hit test and painting must use the same coordinates.
    struct VolumeDrag {
            static constexpr float trackX = 620.f, trackWidth = 420.f;
            int index = -1;
            std::size_t epoch = 0;

            void cancel(){
                index = -1;
            }

            void begin(int channel, std::size_t generation){
                index = channel;
                epoch = generation;
            }

            bool active(std::size_t generation) const{
                return index >= 0 && index < 4 && epoch == generation;
            }

            static int value(const Viewport &view, Vec2i pixel){
                if (!view.valid())
                    return 0;
                const float x = view.logical.position.x + (pixel.x + .5f - view.offset.x) / view.scale;
                return int(std::lround(std::clamp((x - trackX) / trackWidth, 0.f, 1.f) * 100));
            }
    };
}
