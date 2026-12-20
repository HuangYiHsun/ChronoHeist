#include "Gameplay/AllegroActorRenderer.h"
#include "Gameplay/ActorVisualMaterial.h"
#include "Platform/AllegroAssetManager.h"

#include <allegro5/allegro_primitives.h>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace chrono {
    namespace {
        constexpr float tau = 6.28318530718f;
        constexpr int frameSize = 64, pad = 2;

        ALLEGRO_COLOR color(Color c, float opacity = 1.f){
            const float a = c.a / 255.f * std::clamp(opacity, 0.f, 1.f);
            return al_map_rgba_f(c.r / 255.f * a, c.g / 255.f * a, c.b / 255.f * a, a);
        }

        Vec2f center(const FloatRect &r){
            return r.position + r.size * .5f;
        }

        FloatRect destination(const RewindPose &p){
            const auto size = p.bounds.size * 1.5f;
            return {center(p.bounds) - size * .5f + Vec2f{0, -6}, size};
        }

        std::string textureID(const RewindPose &p){
            return std::string(p.moving ? "walk_" : "player_") +
                   std::string(spriteDirections.at(static_cast<std::size_t>(p.facing)));
        }

        int frame(const RewindPose &p){
            return p.moving ? std::clamp(p.walkFrame, 0, walkFrameCount - 1) : 0;
        }

        class Lock {
            public:
                Lock(ALLEGRO_BITMAP *b, int x, int y, int w, int h, int mode)
                    : bitmap_(b),
                      region_(al_lock_bitmap_region(b, x, y, w, h, ALLEGRO_PIXEL_FORMAT_ABGR_8888_LE, mode)){
                    if (!region_)
                        throw std::runtime_error("Cannot lock actor bitmap");
                }

                ~Lock(){
                    al_unlock_bitmap(bitmap_);
                }

                Lock(const Lock &) = delete;
                Lock &operator=(const Lock &) = delete;

                unsigned char *pixel(int x, int y) const{
                    return static_cast<unsigned char *>(region_->data) + std::ptrdiff_t(y) * region_->pitch +
                           x * 4;
                }

            private:
                ALLEGRO_BITMAP *bitmap_;
                ALLEGRO_LOCKED_REGION *region_;
        };

        using BitmapPtr = std::unique_ptr<ALLEGRO_BITMAP, decltype(&al_destroy_bitmap)>;

        template<class Pixel> BitmapPtr create(int size, Pixel pixel){
            const int flags = al_get_new_bitmap_flags();
            al_set_new_bitmap_flags(ALLEGRO_VIDEO_BITMAP);
            BitmapPtr b(al_create_bitmap(size, size), al_destroy_bitmap);
            al_set_new_bitmap_flags(flags);
            if (!b)
                throw std::runtime_error("Cannot create actor material bitmap");
            Lock lock(b.get(), 0, 0, size, size, ALLEGRO_LOCK_WRITEONLY);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x){
                    const Color c = pixel(x, y);
                    auto *dst = lock.pixel(x, y);
                    dst[0] = static_cast<unsigned char>((unsigned(c.r) * c.a + 127) / 255);
                    dst[1] = static_cast<unsigned char>((unsigned(c.g) * c.a + 127) / 255);
                    dst[2] = static_cast<unsigned char>((unsigned(c.b) * c.a + 127) / 255);
                    dst[3] = c.a;
                }
            return b;
        }

        void drawPart(ALLEGRO_BITMAP *b, FloatRect dest, int sx, int sy, int sw, int sh, Color c = Color::White,
                      float opacity = 1.f){
            al_draw_tinted_scaled_bitmap(b, color(c, opacity), float(sx), float(sy), float(sw), float(sh),
                                         dest.position.x, dest.position.y, dest.size.x, dest.size.y, 0);
        }

        void shadow(const FloatRect &b){
            float previous = 0;
            for (int i = 0; i < 16; ++i){
                const float progress = float(i + 1) / 16.f, size = 1.f - .45f * float(i) / 15.f;
                const float desired = 145.f / 255.f * progress * progress;
                const float a = (desired - previous) / (1.f - previous);
                previous = desired;
                al_draw_filled_ellipse(center(b).x, b.position.y + b.size.y - 1.f, b.size.x * .575f * size,
                                       b.size.y * .21f * size, al_map_rgba_f(0, 0, 0, a));
            }
        }

        void triangle(std::vector<ALLEGRO_VERTEX> &mesh, Vec2f a, ALLEGRO_COLOR ca, Vec2f b, ALLEGRO_COLOR cb,
                      Vec2f c, ALLEGRO_COLOR cc){
            mesh.push_back({a.x, a.y, 0, 0, 0, ca});
            mesh.push_back({b.x, b.y, 0, 0, 0, cb});
            mesh.push_back({c.x, c.y, 0, 0, 0, cc});
        }

        void ring(Vec2f origin, float rx, float ry, float thickness, Color c, int segments = 48){
            if (rx <= 0 || ry <= 0 || !c.a)
                return;
            std::vector<ALLEGRO_VERTEX> mesh;
            mesh.reserve(segments * 6);
            const auto col = color(c);
            auto point = [&](int i, float scale){
                const float a = tau * i / segments;
                return origin + Vec2f{std::cos(a) * rx * scale, std::sin(a) * ry * scale};
            };
            const float inner = std::max(0.f, 1.f - thickness / rx);
            for (int i = 0; i < segments; ++i){
                auto a = point(i, 1), b = point(i + 1, 1), d = point(i, inner), e = point(i + 1, inner);
                triangle(mesh, a, col, b, col, e, col);
                triangle(mesh, a, col, e, col, d, col);
            }
            al_draw_prim(mesh.data(), nullptr, nullptr, 0, int(mesh.size()), ALLEGRO_PRIM_TRIANGLE_LIST);
        }

        Color alpha(Color c, float a){
            c.a = actorVisual::byte(a / 255.f);
            return c;
        }

        void projection(const FloatRect &b, Color c, float p){
            const auto origin = Vec2f{center(b).x, b.position.y + b.size.y - 1.f};
            const float rx = b.size.x * .7f, ry = b.size.y * .275f;
            const auto middle = color(alpha(c, 65 * .4f * p)), inner = color(alpha(c, 65 * p)),
                       clear = color(Color::Transparent);
            std::vector<ALLEGRO_VERTEX> mesh;
            mesh.reserve(48 * 9);
            auto point = [&](int i, float scale){
                const float a = tau * i / 48;
                return origin + Vec2f{std::cos(a) * rx * scale, std::sin(a) * ry * scale};
            };
            for (int i = 0; i < 48; ++i){
                auto m = point(i, .55f), n = point(i + 1, .55f), a = point(i, 1), d = point(i + 1, 1);
                triangle(mesh, origin, inner, m, middle, n, middle);
                triangle(mesh, m, middle, a, clear, d, clear);
                triangle(mesh, m, middle, d, clear, n, middle);
            }
            al_draw_prim(mesh.data(), nullptr, nullptr, 0, int(mesh.size()), ALLEGRO_PRIM_TRIANGLE_LIST);
            ring(origin, rx * .86f, ry * .86f, rx * .065f, alpha(c, 155 * p));
            ring(origin, rx * .65f, ry * .65f, rx * .035f, alpha(c, 85 * p));
        }

        Color energy(const RewindPose &p){
            return p.echoId ? p.tint : Color{100, 225, 255};
        }

        void particles(const RewindEffect &effect){
            const float p = effect.progress();
            for (const auto &pose : effect.before()){
                const auto origin = center(pose.bounds);
                const auto c = energy(pose);
                if (!pose.echoId)
                    ring(origin, 14 + 58 * p, (14 + 58 * p) * .58f, 1.8f, alpha(c, 160 * (1 - p)), 32);
                const int density = pose.echoId ? 4 : 10;
                for (int i = 0; i < density; ++i){
                    const float a = tau * (i / float(density) + .071f * float(pose.echoId)),
                                r = 10 + (1 - p) * (24 + 3 * (i % 5));
                    const auto pos = origin + Vec2f{std::cos(a) * r, std::sin(a) * r - 12 * p};
                    const float z = (1.2f + .5f * (i % 3)) * (1 - .65f * p);
                    al_draw_filled_rectangle(pos.x - z, pos.y - z, pos.x + z, pos.y + z,
                                             color(alpha(c, 210 * std::sin(tau * .5f * p))));
                }
            }
            if (effect.after().empty())
                return;
            const auto o = center(effect.after().front().bounds);
            const float r = 10 + 90 * p;
            ring(o, r, r * .58f, 1.8f, alpha({110, 230, 255}, 180 * (1 - p)), 32);
            if (p > .12f){
                const float r2 = 10 + 76 * (p - .12f);
                ring(o, r2, r2 * .58f, 1.8f, alpha({180, 245, 255}, 95 * (1 - p)), 32);
            }
            for (int i = 0; i < 16; ++i){
                const float a = tau * i / 16, r3 = 52 * (1 - p) + 5;
                const auto v = o + Vec2f{std::cos(a) * r3, std::sin(a) * r3 * .75f};
                al_draw_filled_rectangle(v.x - 1.5f, v.y - 1.5f, v.x + 1.5f, v.y + 1.5f,
                                         color(alpha({150, 240, 255}, 180 * (1 - p))));
            }
        }

        void overlay(const RewindEffect &effect, Vec2f size){
            const float p = effect.progress(), strength = 1 - p;
            al_draw_filled_rectangle(0, 0, size.x, size.y,
                                     color(alpha({100, 210, 255}, 42 * strength * strength)));
            const float h = std::max(1.f, size.y * .012f), y = (size.y - h) * p;
            al_draw_filled_rectangle(0, y, size.x, y + h, color(alpha({150, 235, 255}, 75 * strength)));
            // Shader-free approximation of the original expanding temporal front.
            Vec2f origin = size * .5f;
            for (const auto &pose : effect.before())
                if (!pose.echoId){
                    origin = center(pose.bounds);
                    break;
                }
            const float reach =
                std::hypot(std::max(origin.x, size.x - origin.x), std::max(origin.y, size.y - origin.y));
            const float radius = 12 + reach * p;
            ring(origin, radius, radius, 12.f, alpha({100, 215, 255}, 75 * strength), 96);
            if (radius > 30)
                ring(origin, radius - 24, radius - 24, 4.f, alpha({180, 245, 255}, 100 * strength), 96);
        }
    } // namespace

    const AllegroActorRenderer::Material &AllegroActorRenderer::material(const RewindPose &p){
        const auto id = textureID(p);
        const auto f = frame(p);
        const auto c = p.tint;
        const Key key{id, f, c.r, c.g, c.b, c.a};
        if (const auto it = cache_.find(key); it != cache_.end())
            return it->second;
        std::array<Color, frameSize * frameSize> source{};
        {
            Lock lock(assets_.bitmap(id), f * frameSize, 0, frameSize, frameSize, ALLEGRO_LOCK_READONLY);
            for (int y = 0; y < frameSize; ++y)
                for (int x = 0; x < frameSize; ++x){
                    auto *b = lock.pixel(x, y);
                    auto straight = [&](int channel){
                        return b[3] ? actorVisual::byte(float(b[channel]) / b[3]) : std::uint8_t(0);
                    };
                    source[y * frameSize + x] = {straight(0), straight(1), straight(2), b[3]};
                }
        }
        auto at = [&](int x, int y){
            return x >= 0 && x < frameSize && y >= 0 && y < frameSize ? source[y * frameSize + x]
                                                                      : Color::Transparent;
        };
        Material m;
        m.body = create(frameSize, [&](int x, int y){ return actorVisual::material(at(x, y), c, y, false); });
        m.trail = create(frameSize, [&](int x, int y){ return actorVisual::material(at(x, y), c, y, true); });
        m.glow = create(frameSize + 2 * pad, [&](int x, int y){
            x -= pad;
            y -= pad;
            if (at(x, y).a > 2)
                return Color::Transparent;
            float near = 0, far = 0;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx){
                    const float a = at(x + dx, y + dy).a / 255.f;
                    far = std::max(far, a);
                    if (std::abs(dx) <= 1 && std::abs(dy) <= 1)
                        near = std::max(near, a);
                }
            return alpha(c, 255 * (near * .65f + std::max(0.f, far - near) * .22f));
        });
        return cache_.emplace(key, std::move(m)).first->second;
    }

    void AllegroActorRenderer::pose(const RewindPose &p, bool historical, float progress, bool reconstruct){
        const auto dest = destination(p);
        const float sx = dest.size.x / frameSize, sy = dest.size.y / frameSize;
        auto *bitmap = assets_.bitmap(textureID(p));
        int offset = frame(p) * frameSize;
        const Material *m = nullptr;
        if (p.echoId){
            // Historical alpha is applied at draw time, not part of the cache key.
            auto stable = p;
            if (historical)
                stable.tint.a = 150;
            m = &material(stable);
            bitmap = historical ? m->trail.get() : m->body.get();
            offset = 0;
        }
        if (historical){
            drawPart(bitmap, dest, offset, 0, 64, 64, Color::White, p.tint.a / 255.f);
            return;
        }
        if (progress < 0){
            if (m){
                const FloatRect glow{dest.position - Vec2f{pad * sx, pad * sy},
                                     dest.size + Vec2f{2 * pad * sx, 2 * pad * sy}};
                drawPart(m->glow.get(), glow, 0, 0, 68, 68, Color::White, std::min(1.f, glowPulse_));
            }
            drawPart(bitmap, dest, offset, 0, 64, 64);
            return;
        }
        const float pCut = std::clamp(reconstruct ? 1 - progress : progress, 0.f, 1.f);
        if (pCut >= 1)
            return;
        // Batched stable 3px dissolve cells; no random state or GPU shader.
        al_hold_bitmap_drawing(true);
        for (int y = 0; y < 64; y += 3)
            for (int x = 0; x < 64; x += 3){
                const float threshold = actorVisual::dissolveThreshold(x / 3, y / 3);
                if (threshold < pCut)
                    continue;
                const int w = std::min(3, 64 - x), h = std::min(3, 64 - y);
                const float edge =
                    (1 - actorVisual::smooth(0, .12f, threshold - pCut)) * actorVisual::smooth(0, .08f, pCut);
                const auto c = energy(p);
                const Color tint{actorVisual::byte(actorVisual::mix(1.f, c.r / 255.f, .35f * pCut)),
                                 actorVisual::byte(actorVisual::mix(1.f, c.g / 255.f, .35f * pCut)),
                                 actorVisual::byte(actorVisual::mix(1.f, c.b / 255.f, .35f * pCut))};
                drawPart(bitmap, {dest.position + Vec2f{x * sx, y * sy}, {w * sx, h * sy}}, offset + x, y, w, h,
                         tint, (1 - actorVisual::smooth(.65f, 1.f, pCut)) * (.80f + .20f * edge));
            }
        al_hold_bitmap_drawing(false);
    }

    void AllegroActorRenderer::draw(const Player &player, const EchoPlayer &echoes, const RewindEffect &rewind,
                                    Vec2f worldSize, bool reducedRewind, double worldVisualTime,
                                    const RewindPose *extraction, bool projected){
        glowPulse_ = 1.f + .12f * std::sin(float(std::fmod(worldVisualTime, 2.0) * tau / 2.0));
        if (rewind.isActive()){
            if (!reducedRewind)
                particles(rewind);
            if (!reducedRewind)
                for (const auto &old : rewind.before())
                    pose(old, false, rewind.progress());
        }
        // Preserve the original global projection -> trails -> bodies -> labels passes.
        echoes.visitVisuals([&](const Player &p, const auto &, Color c, std::size_t){
            projection(p.getBounds(), c, glowPulse_);
        });
        echoes.visitVisuals([&](const Player &, const auto &images, Color c, std::size_t id){
            for (const auto &i : images){
                c.a = i.alpha();
                if (c.a)
                    pose({i.bounds, i.facing, i.moving, i.walkFrame, c, id}, true);
            }
        });
        echoes.visitVisuals([&](const Player &p, const auto &, Color c, std::size_t id){
            pose(RewindPose::capture(p, c, id), false, rewind.reconstruction(), true);
        });
        if (echoes.isActive()){
            auto *font = assets_.font("menu", 14);
            echoes.visitVisuals([&](const Player &p, const auto &, Color c, std::size_t id){
                const auto b = p.getBounds();
                const auto label = std::to_string(id);
                c.a = 255;
                float x = center(b).x, y = b.position.y - 20.f;
                // Share a compact row at the spawn point; keep each HUD colour.
                int count = 0, rank = 0;
                echoes.visitVisuals([&](const Player &other, const auto &, Color, std::size_t k){
                    auto d = center(other.getBounds()) - center(b);
                    if (std::abs(d.x) < 18 && std::abs(d.y) < 16){
                        ++count;
                        if (k < id)
                            ++rank;
                    }
                });
                const int row = rank / 4, n = std::min(4, count - row * 4);
                const float margin = (n - 1) * 10.f + 10;
                x = std::clamp(x, margin, worldSize.x - margin) + 20.f * ((rank % 4) - .5f * (n - 1));
                y = std::max(3.f + 16.f * ((count - 1) / 4), y) - row * 16.f;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (dx || dy)
                            al_draw_text(font, color({18, 18, 28, 230}), x + dx, y + dy, ALLEGRO_ALIGN_CENTER,
                                         label.c_str());
                al_draw_text(font, color(c), x, y, ALLEGRO_ALIGN_CENTER, label.c_str());
            });
        }
        if (extraction){
            shadow(extraction->bounds);
            pose(*extraction, false);
        } else{
            shadow(player.getBounds());
            pose(RewindPose::capture(player), false, rewind.reconstruction(), true);
        }
        if (rewind.isActive() && !reducedRewind && !projected)
            overlay(rewind, worldSize);
    }
} // namespace chrono
