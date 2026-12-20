#pragma once

#include "Platform/AssetCatalog.h"

#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace chrono {
    // Construct after AllegroPlatform, destroy before it. All access is on the
    // render thread. Bitmap borrows end at the next beginFrame(). Fonts live
    // until manager destruction. No eviction happens inside a draw or a lookup.
    class AllegroAssetManager {
        public:
            explicit AllegroAssetManager(std::filesystem::path root,
                                         std::size_t sceneBudget = 72 * 1024 * 1024);
            void beginFrame();
            void prepareMenu();

            std::size_t sceneBytes() const{
                return sceneBytes_;
            }

            std::size_t bitmapLoads() const{
                return loads_;
            }

            std::size_t bitmapHits() const{
                return clock_ - loads_;
            }

            std::size_t evictions() const{
                return evicted_;
            }

            AllegroAssetManager(const AllegroAssetManager &) = delete;
            AllegroAssetManager &operator=(const AllegroAssetManager &) = delete;

            // Strict migration audit: every checked-in PNG must load at its expected
            // dimensions, including the retired wall set. Repeated loads reuse handles.
            void loadAllBitmaps();
            ALLEGRO_BITMAP *bitmap(std::string_view id);
            // Allegro TTF fonts are size-specific. Cache by role AND raster pixel size.
            ALLEGRO_FONT *font(std::string_view role, int pixelSize);

            std::size_t bitmapCount() const{
                return bitmaps_.size();
            }

            std::size_t fontCount() const{
                return fonts_.size();
            }

        private:
            using BitmapPtr = std::unique_ptr<ALLEGRO_BITMAP, decltype(&al_destroy_bitmap)>;
            using FontPtr = std::unique_ptr<ALLEGRO_FONT, decltype(&al_destroy_font)>;
            std::filesystem::path root_;

            struct Entry{
                    BitmapPtr image;
                    std::size_t bytes, touched;
            };

            std::unordered_map<std::string, Entry> bitmaps_;
            std::size_t budget_, sceneBytes_ = 0, clock_ = 0, loads_ = 0, evicted_ = 0;
            std::map<std::pair<std::string, int>, FontPtr> fonts_;
    };

} // namespace chrono
