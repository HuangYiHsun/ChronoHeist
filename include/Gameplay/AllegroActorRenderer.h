#pragma once
#include "RewindEffect.h"
#include "EchoPlayer.h"

#include <allegro5/allegro.h>
#include <map>
#include <memory>
#include <string>
#include <tuple>

namespace chrono {
    class AllegroAssetManager;

    // Owns only derived bitmaps, never the simulation or source PNGs.
    class AllegroActorRenderer {
        public:
            explicit AllegroActorRenderer(AllegroAssetManager &assets) : assets_(assets){}

            void draw(const Player &player, const EchoPlayer &echoes, const RewindEffect &rewind,
                      Vec2f worldSize, bool reducedRewind, double worldVisualTime,
                      const RewindPose *extraction = nullptr, bool projected = false);

        private:
            using BitmapPtr = std::unique_ptr<ALLEGRO_BITMAP, decltype(&al_destroy_bitmap)>;

            struct Material {
                    BitmapPtr body{nullptr, al_destroy_bitmap};
                    BitmapPtr trail{nullptr, al_destroy_bitmap};
                    BitmapPtr glow{nullptr, al_destroy_bitmap};
            };

            using Key = std::tuple<std::string, int, unsigned, unsigned, unsigned, unsigned>;
            const Material &material(const RewindPose &pose);
            void pose(const RewindPose &p, bool historical, float progress = -1.f, bool reconstruct = false);
            float glowPulse_ = 1.f;
            AllegroAssetManager &assets_;
            std::map<Key, Material> cache_;
    };
} // namespace chrono
