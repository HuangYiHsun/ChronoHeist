#pragma once
#include "Platform/AllegroAssetManager.h"

#include <list>

namespace chrono {
    // Menu text only; pixel-art world textures keep their original filtering.
    class AllegroTypographyRenderer {
        public:
            explicit AllegroTypographyRenderer(AllegroAssetManager &assets) : assets_(assets){}

            void draw(const std::string &text, float x, float y, int size, ALLEGRO_COLOR color,
                      const char *role = "ui", float max = 1160, bool highlighted = false,
                      bool centered = false, bool verticallyCentered = false);
            // Populate the same cache as draw, without drawing or presenting a frame.
            void prepare(const std::string &text, int size, ALLEGRO_COLOR color, float scale,
                         const char *role = "ui", float max = 1160);

            std::size_t cacheMisses() const{
                return cacheMisses_;
            }

        private:
            using Bitmap = std::unique_ptr<ALLEGRO_BITMAP, decltype(&al_destroy_bitmap)>;

            struct Entry{
                    std::string text, role;
                    int raster, maxWidth;
                    ALLEGRO_COLOR color;
                    Bitmap bitmap{nullptr, al_destroy_bitmap};
            };

            ALLEGRO_BITMAP *cached(const std::string &, int, ALLEGRO_COLOR, float, const char *, float);
            Bitmap build(const std::string &, const std::string &, int, int, ALLEGRO_COLOR);
            AllegroAssetManager &assets_;
            std::size_t cacheMisses_ = 0;
            std::list<Entry> cache_;
    };
}
