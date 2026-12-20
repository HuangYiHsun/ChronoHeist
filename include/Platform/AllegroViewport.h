#pragma once

#include "Platform/ViewportLayout.h"

#include <allegro5/allegro.h>

namespace chrono {
    // Backbuffer-only view scope: restores the previous transform and clip on exit.
    // Do not change target bitmaps within this scope.
    class AllegroViewScope {
        public:
            explicit AllegroViewScope(const Viewport &view){
                previous_ = *al_get_current_transform();
                al_get_clipping_rectangle(&x_, &y_, &w_, &h_);
                ALLEGRO_TRANSFORM transform;
                al_identity_transform(&transform);
                al_translate_transform(&transform, -view.logical.position.x, -view.logical.position.y);
                al_scale_transform(&transform, view.scale, view.scale);
                al_translate_transform(&transform, view.offset.x, view.offset.y);
                al_use_transform(&transform);
                const auto rect = view.clip();
                al_set_clipping_rectangle(rect.position.x, rect.position.y, rect.size.x, rect.size.y);
            }

            ~AllegroViewScope(){
                al_use_transform(&previous_);
                al_set_clipping_rectangle(x_, y_, w_, h_);
            }

            AllegroViewScope(const AllegroViewScope &) = delete;
            AllegroViewScope &operator=(const AllegroViewScope &) = delete;

        private:
            ALLEGRO_TRANSFORM previous_{};
            int x_ = 0, y_ = 0, w_ = 0, h_ = 0;
    };

} // namespace chrono
