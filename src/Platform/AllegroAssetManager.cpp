#include "Platform/AllegroAssetManager.h"

#include <allegro5/allegro_image.h>
#include <allegro5/allegro_ttf.h>
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace chrono {
    namespace {
        // The bitmap creation flags are thread-local Allegro state; restore them on
        // every path, including a failed image load or an exception.
        class BitmapFlagsScope {
            public:
                explicit BitmapFlagsScope(bool smooth) : previous_(al_get_new_bitmap_flags()){
                    al_set_new_bitmap_flags(ALLEGRO_VIDEO_BITMAP |
                                            (smooth ? ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR : 0));
                }

                ~BitmapFlagsScope(){
                    al_set_new_bitmap_flags(previous_);
                }

                BitmapFlagsScope(const BitmapFlagsScope &) = delete;
                BitmapFlagsScope &operator=(const BitmapFlagsScope &) = delete;

            private:
                int previous_;
        };
    }

    AllegroAssetManager::AllegroAssetManager(std::filesystem::path root, std::size_t sceneBudget)
        : root_(std::move(root)), budget_(sceneBudget){}

    void AllegroAssetManager::beginFrame(){
        // Only at a presentation boundary, never between two layers of a fade.
        // The budget counts RGBA8 pixels, not driver allocations. Allow the live
        // frame to exceed it and retry if an offscreen pass still owns a target.
        while (sceneBytes_ > budget_){
            auto oldest = bitmaps_.end();
            for (auto it = bitmaps_.begin(); it != bitmaps_.end(); ++it){
                const auto &item = it->second;
                if (!item.bytes || item.image.get() == al_get_target_bitmap() ||
                    al_is_bitmap_locked(item.image.get()))
                    continue;
                if (oldest == bitmaps_.end() || item.touched < oldest->second.touched)
                    oldest = it;
            }
            if (oldest == bitmaps_.end())
                break;
            sceneBytes_ -= oldest->second.bytes;
            bitmaps_.erase(oldest);
            ++evicted_;
        }
    }

    void AllegroAssetManager::prepareMenu(){
        bitmap("ui_title");
        bitmap("ui_logo");
    }

    void AllegroAssetManager::loadAllBitmaps(){
        for (const auto &spec : bitmapCatalog)
            bitmap(spec.id);
    }

    ALLEGRO_BITMAP *AllegroAssetManager::bitmap(std::string_view id){
        const std::string key(id);
        if (auto found = bitmaps_.find(key); found != bitmaps_.end()){
            found->second.touched = ++clock_;
            return found->second.image.get();
        }
        const auto spec = std::find_if(bitmapCatalog.begin(), bitmapCatalog.end(),
                                       [id](const BitmapSpec &item){ return item.id == id; });
        if (spec == bitmapCatalog.end())
            throw std::runtime_error("Unknown bitmap: " + key);
        const auto path = (root_ / std::string(spec->path)).u8string();
        BitmapFlagsScope flags(spec->smooth);
        BitmapPtr image(al_load_bitmap(path.c_str()), al_destroy_bitmap);
        if (!image){
            // Preserve resolution on drivers that cannot allocate another video texture.
            // Never turn corrupt data into a successful lookup.
            al_set_new_bitmap_flags(ALLEGRO_MEMORY_BITMAP);
            image.reset(al_load_bitmap(path.c_str()));
            if (!image)
                throw std::runtime_error("Cannot load bitmap: " + path);
            std::cerr << "Video allocation unavailable, using memory bitmap: " << path << '\n';
        }
        if (al_get_bitmap_width(image.get()) != spec->width ||
            al_get_bitmap_height(image.get()) != spec->height)
            throw std::runtime_error("Unexpected bitmap dimensions: " + path);
        const bool transient = spec->path.find("textures/scenes/") == 0 ||
                               spec->path.find("ui/narrative/") == 0 || spec->path.find("ui/portraits/") == 0;
        const auto bytes = transient ? std::size_t(spec->width) * spec->height * 4 : 0;
        auto entry = bitmaps_.emplace(key, Entry{std::move(image), bytes, ++clock_}).first;
        sceneBytes_ += bytes;
        ++loads_;
        return entry->second.image.get();
    }

    ALLEGRO_FONT *AllegroAssetManager::font(std::string_view role, int pixelSize){
        if (pixelSize <= 0)
            throw std::invalid_argument("Font size must be positive");
        const auto key = std::make_pair(std::string(role), pixelSize);
        const auto found = fonts_.find(key);
        if (found != fonts_.end())
            return found->second.get();
        const auto spec = std::find_if(fontCatalog.begin(), fontCatalog.end(),
                                       [role](const FontSpec &item){ return item.id == role; });
        if (spec == fontCatalog.end())
            throw std::runtime_error("Unknown font role: " + std::string(role));
        const auto path = (root_ / std::string(spec->path)).u8string();
        FontPtr face(al_load_ttf_font(path.c_str(), pixelSize, 0), al_destroy_font);
        if (!face)
            throw std::runtime_error("Cannot load font: " + path);
        return fonts_.emplace(key, std::move(face)).first->second.get();
    }

} // namespace chrono
