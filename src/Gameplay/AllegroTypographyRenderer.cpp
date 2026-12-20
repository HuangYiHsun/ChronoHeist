#include "Gameplay/AllegroTypographyRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace chrono {
    namespace {
        struct StateScope {
                ALLEGRO_STATE state{};

                StateScope(){
                    al_store_state(&state, ALLEGRO_STATE_BITMAP | ALLEGRO_STATE_TRANSFORM |
                                               ALLEGRO_STATE_PROJECTION_TRANSFORM | ALLEGRO_STATE_BLENDER);
                }

                ~StateScope(){
                    al_restore_state(&state);
                }
        };

        struct Locked {
                ALLEGRO_BITMAP *bitmap;
                ALLEGRO_LOCKED_REGION *region;

                Locked(ALLEGRO_BITMAP *b, int mode)
                    : bitmap(b), region(al_lock_bitmap(b, ALLEGRO_PIXEL_FORMAT_ABGR_8888_LE, mode)){}

                ~Locked(){
                    if (region)
                        al_unlock_bitmap(bitmap);
                }

                std::uint8_t *row(int y) const{
                    return static_cast<std::uint8_t *>(region->data) + std::ptrdiff_t(y) * region->pitch;
                }
        };

        bool same(ALLEGRO_COLOR a, ALLEGRO_COLOR b){
            return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
        }

        std::uint8_t byte(float n){
            return static_cast<std::uint8_t>(std::lround(std::clamp(n, 0.f, 1.f) * 255));
        }
    }

    AllegroTypographyRenderer::Bitmap AllegroTypographyRenderer::build(const std::string &value,
                                                                       const std::string &role, int raster,
                                                                       int maxWidth, ALLEGRO_COLOR color){
        constexpr int samples = 2;
        const bool metal = role == "menu" || (role == "display" && raster >= 28);
        const std::string face = role == "menu" || role == "display" ? "heading" : role;
        const bool ascii = std::all_of(value.begin(), value.end(), [](unsigned char c){ return c < 128; });
        const float spacing = ascii ? (role == "menu"      ? .045f
                                       : role == "display" ? .02f
                                       : role == "data"    ? .015f
                                                           : 0.f)
                                    : 0.f;
        int actual = raster * samples, bx = 0, by = 0, bw = 0, bh = 0;
        ALLEGRO_FONT *font = nullptr;
        float advance = 0;
        // Measure advances (including kerning) before allocating the mask.
        for (;;){
            font = assets_.font(face, actual);
            al_get_text_dimensions(font, value.c_str(), &bx, &by, &bw, &bh);
            advance = float(bw);
            if (spacing > 0){
                float a = 0;
                for (std::size_t i = 0; i < value.size(); ++i){
                    const int cur = static_cast<unsigned char>(value[i]);
                    const int next = i + 1 < value.size() ? int(static_cast<unsigned char>(value[i + 1]))
                                                          : int(ALLEGRO_NO_KERNING);
                    a += al_get_glyph_advance(font, cur, next) + spacing * actual;
                }
                advance = std::max(advance + spacing * actual * value.size(), a - bx);
            }
            if (actual <= samples || advance <= maxWidth * samples)
                break;
            actual = std::max(
                samples, std::min(actual - 1, int(actual * (maxWidth * samples) / std::max(1.f, advance))));
        }
        if (bw <= 0 || bh <= 0)
            return {nullptr, al_destroy_bitmap};
        const int width = std::max(1, int(std::ceil(advance / samples)) + 4),
                  height = (bh + samples - 1) / samples + 4;
        if (width > 4096 || height > 1024)
            throw std::runtime_error("Typography bitmap too large");
        Bitmap mask(nullptr, al_destroy_bitmap);
        StateScope state;
        // Oversampled alpha mask. Memory bitmap avoids GPU max-texture limits.
        al_set_new_bitmap_flags(ALLEGRO_MEMORY_BITMAP);
        mask.reset(al_create_bitmap(width * samples, height * samples));
        if (!mask)
            throw std::runtime_error("Cannot allocate text mask");
        al_set_target_bitmap(mask.get());
        ALLEGRO_TRANSFORM identity;
        al_identity_transform(&identity);
        al_use_transform(&identity);
        al_reset_clipping_rectangle();
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);
        al_clear_to_color(al_map_rgba(0, 0, 0, 0));
        const auto white = al_map_rgb(255, 255, 255);
        const float x = 2 * samples - bx, y = 2 * samples - by;
        if (spacing == 0)
            al_draw_text(font, white, x, y, 0, value.c_str());
        else{
            float at = x;
            for (std::size_t i = 0; i < value.size(); ++i){
                const int cur = static_cast<unsigned char>(value[i]);
                const int next = i + 1 < value.size() ? int(static_cast<unsigned char>(value[i + 1]))
                                                      : int(ALLEGRO_NO_KERNING);
                al_draw_glyph(font, white, at, y, cur);
                at += al_get_glyph_advance(font, cur, next) + spacing * actual;
            }
        }
        al_set_new_bitmap_flags(ALLEGRO_VIDEO_BITMAP | ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);
        Bitmap out(al_create_bitmap(width, height), al_destroy_bitmap);
        if (!out)
            throw std::runtime_error("Cannot allocate text bitmap");
        {
            Locked src(mask.get(), ALLEGRO_LOCK_READONLY), dst(out.get(), ALLEGRO_LOCK_WRITEONLY);
            if (!src.region || !dst.region)
                throw std::runtime_error("Cannot lock typography bitmap");
            for (int j = 0; j < height; ++j){
                auto *d = dst.row(j);
                const float t = std::clamp(float(j - 2) / std::max(1.f, float(bh) / samples), 0.f, 1.f);
                // Continuous metal profile, no clipped bands or doubled glyph edges.
                const float shade = metal ? (.96f + .21f * std::exp(-std::pow((t - .14f) / .25f, 2.f)) -
                                             .19f * std::exp(-std::pow((t - .55f) / .13f, 2.f)) +
                                             .10f * std::exp(-std::pow((t - .77f) / .16f, 2.f)))
                                          : 1.f;
                for (int i = 0; i < width; ++i){
                    unsigned sum = 0;
                    for (int dy = 0; dy < samples; ++dy)
                        for (int dx = 0; dx < samples; ++dx)
                            sum += src.row(j * samples + dy)[4 * (i * samples + dx) + 3];
                    const float coverage = sum / (255.f * samples * samples);
                    const float alpha = coverage * color.a;
                    d[4 * i] = byte(coverage * std::min(color.a, color.r * shade));
                    d[4 * i + 1] = byte(coverage * std::min(color.a, color.g * shade));
                    d[4 * i + 2] = byte(coverage * std::min(color.a, color.b * shade));
                    d[4 * i + 3] = byte(alpha);
                }
            }
        }
        return out;
    }

    ALLEGRO_BITMAP *AllegroTypographyRenderer::cached(const std::string &value, int size, ALLEGRO_COLOR color,
                                                      float scale, const char *role, float max){
        if (value.empty())
            return nullptr;
        scale = std::max(.01f, scale);
        const int raster = std::clamp(int(std::lround(size * scale)), 1, 512),
                  maxWidth = std::clamp(int(std::floor(max * scale)), 1, 4092);
        auto found = std::find_if(cache_.begin(), cache_.end(), [&](const Entry &e){
            return e.text == value && e.role == role && e.raster == raster && e.maxWidth == maxWidth &&
                   same(e.color, color);
        });
        if (found == cache_.end()){
            ++cacheMisses_;
            auto bitmap = build(value, role, raster, maxWidth, color);
            if (!bitmap)
                return nullptr;
            if (cache_.size() >= 128)
                cache_.pop_front();
            cache_.push_back({value, role, raster, maxWidth, color, std::move(bitmap)});
            found = std::prev(cache_.end());
        } else{
            // Keep frequently used result labels from being evicted by a new level.
            cache_.splice(cache_.end(), cache_, found);
        }
        return found->bitmap.get();
    }

    void AllegroTypographyRenderer::prepare(const std::string &value, int size, ALLEGRO_COLOR color,
                                            float scale, const char *role, float max){
        cached(value, size, color, scale, role, max);
    }

    void AllegroTypographyRenderer::draw(const std::string &value, float x, float y, int size,
                                         ALLEGRO_COLOR color, const char *role, float max, bool highlighted,
                                         bool centered, bool verticallyCentered){
        if (value.empty())
            return;
        const auto original = *al_get_current_transform();
        float px = x, py = y;
        al_transform_coordinates(&original, &px, &py);
        // Use the linear transform directly: subtraction of translated points can
        // round the same scale differently and miss a prepared cache entry.
        auto *bitmap = cached(value, size, color, std::hypot(original.m[0][0], original.m[0][1]), role, max);
        if (!bitmap)
            return;
        StateScope state;
        ALLEGRO_TRANSFORM identity;
        al_identity_transform(&identity);
        al_use_transform(&identity);
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);
        const float left = centered ? std::round(px - float(al_get_bitmap_width(bitmap)) * .5f)
                                    : std::round(px) - 2,
                    top = verticallyCentered ? std::round(py - float(al_get_bitmap_height(bitmap)) * .5f)
                                             : std::round(py) - 2;
        al_draw_bitmap(bitmap, left, top, 0);
        if (highlighted){
            int cx, cy, cw, ch;
            al_get_clipping_rectangle(&cx, &cy, &cw, &ch);
            const float w = float(al_get_bitmap_width(bitmap));
            const int band = int(left + (w + 48) * std::fmod(al_get_time() * .28, 1.0)) - 24;
            const int lo = std::max(cx, band), hi = std::min(cx + cw, band + 24);
            if (hi > lo){
                al_set_clipping_rectangle(lo, cy, hi - lo, ch);
                al_draw_tinted_bitmap(bitmap, al_map_rgba_f(.12f, .18f, .22f, .22f), left, top, 0);
                al_set_clipping_rectangle(cx, cy, cw, ch);
            }
        }
    }
}
