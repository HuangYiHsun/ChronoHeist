#include "Gameplay/AllegroMechanismRenderer.h"
#include "Mechanisms/TimedSwitch.h"
#include "Mechanisms/SequenceLock.h"
#include "Mechanisms/LaserBarrier.h"
#include "Platform/AllegroAssetManager.h"

#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace chrono {
    namespace {
        ALLEGRO_COLOR color(Color c){
            const float a = c.a / 255.f;
            return al_map_rgba_f(c.r / 255.f * a, c.g / 255.f * a, c.b / 255.f * a, a);
        }

        void rectangle(const FloatRect &r, Color c){
            al_draw_filled_rectangle(r.position.x, r.position.y, r.position.x + r.size.x,
                                     r.position.y + r.size.y, color(c));
        }
    }

    // Identity color is independent of the green/blue/amber output indicators.
    Color actorAuthorityColor(ActorFilter filter){
        return filter == ActorFilter::EchoOnly     ? Color(190, 151, 249)
               : filter == ActorFilter::PlayerOnly ? Color(94, 226, 247)
                                                   : Color(155, 173, 187);
    }

    void drawEchoOnlyOutline(const FloatRect &housing, ActorFilter filter){
        if (filter != ActorFilter::EchoOnly)
            return;
        const float unit = std::min(housing.size.x, housing.size.y);
        if (unit <= 0.f)
            return;
        const float x = housing.position.x, y = housing.position.y;
        const float right = x + housing.size.x, bottom = y + housing.size.y;
        const float margin = .045f * unit;
        const float radius = .10f * unit;
        // A restrained purple rim, outside the housing: no badge, no filled overlay.
        // The original center indicator remains visible in both output states.
        al_draw_rounded_rectangle(x - margin, y - margin, right + margin, bottom + margin, radius, radius,
                                  color(Color(124, 84, 218, 65)), std::max(2.f, .115f * unit));
        al_draw_rounded_rectangle(x - margin, y - margin, right + margin, bottom + margin, radius, radius,
                                  color(Color(190, 151, 249)), std::max(1.5f, .062f * unit));
    }

    void drawSequenceLock(const SequenceLock &object, AllegroAssetManager &assets, InspectionPolicy policy){
        const auto b = object.getBounds();
        const float u = std::min(b.size.x, b.size.y);
        if (u <= 0.f)
            return;
        const auto c = b.position + b.size * .5f;
        const Color status = object.isActive()   ? Color(69, 225, 155)
                             : object.hasError() ? Color(255, 86, 105)
                                                 : Color(190, 151, 249);
        const auto rect = [&](float x, float y, float w, float h, Color col){
            rectangle({c + Vec2f{x * u, y * u}, {w * u, h * u}}, col);
        };
        // Reuse the existing pixel-art steel enclosure (fasteners, rails and trims).
        // Mount it horizontally and replace only its central switch face with a
        // recessed multi-step readout.  No new bitmap or per-frame allocation.
        auto *housing = assets.bitmap("mechanism_switch_off");
        const float w = float(al_get_bitmap_width(housing));
        const float h = float(al_get_bitmap_height(housing));
        al_draw_scaled_rotated_bitmap(housing, w * .5f, h * .5f, c.x, c.y, 1.6f * u / w, 1.35f * u / h,
                                      1.57079632679f, 0);
        // Keep the original machined ends and side rails visible.
        rect(-.39f, -.245f, .78f, .49f, Color(17, 23, 30));
        rect(-.375f, -.23f, .75f, .46f, Color(78, 88, 96));
        rect(-.35f, -.205f, .70f, .41f, Color(10, 18, 24));
        rect(-.35f, -.205f, .70f, .035f, Color(110, 119, 125));
        if (!revealsChannels(policy)){
            rect(-.22f, -.055f, .44f, .11f, object.isActive() ? Color(69, 225, 155) : Color(190, 151, 249));
            return;
        }
        const auto count = object.getSequence().size();
        if (count == 0)
            return;
        const float pitch = .66f / float(count);
        const float lampWidth = pitch * .76f;
        for (std::size_t i = 0; i < count; ++i){
            const float x = -.33f + float(i) * pitch + (pitch - lampWidth) * .5f;
            const Color lamp = i < object.getProgress()    ? Color(69, 225, 155)
                               : i == object.getProgress() ? status
                                                           : Color(44, 56, 64);
            // Recessed LED sockets, rather than large flat UI blocks.
            rect(x, -.125f, lampWidth, .24f, Color(3, 9, 14));
            const float inset = std::min(.025f, lampWidth * .19f);
            rect(x + inset, -.095f, lampWidth - 2.f * inset, .18f, lamp);
        }
        rect(-.22f, .145f, .44f, .032f, status);
    }

    void drawTimedSwitch(const TimedSwitch &object){
        const auto bounds_ = object.getBounds();
        const float unit = std::min(bounds_.size.x, bounds_.size.y);
        if (unit <= 0.f)
            return;
        const auto center = bounds_.position + bounds_.size * 0.5f;
        const float fraction = std::clamp(static_cast<float>(object.getRemainingTicks()) /
                                              static_cast<float>(object.getDurationTicks()),
                                          0.f, 1.f);
        const Color active(69, 225, 155);
        const Color amber(240, 190, 70);
        const Color blue(92, 166, 255);
        const Color indicator = !object.isActive() ? blue : (fraction <= 0.25f ? amber : active);
        const auto rect = [&](float x, float y, float w, float h, Color fill){
            rectangle({center + Vec2f{x * unit, y * unit}, {w * unit, h * unit}}, fill);
        };
        const auto disc = [&](float x, float y, float radius, Color fill){
            al_draw_filled_circle(center.x + x * unit, center.y + y * unit, radius * unit, color(fill));
        };
        rect(-0.39f, -0.37f, 0.82f, 0.82f, Color(8, 14, 21, 120));
        rect(-0.41f, -0.42f, 0.82f, 0.82f, Color(111, 130, 145));
        rect(-0.37f, -0.38f, 0.74f, 0.74f, Color(45, 60, 73));
        rect(-0.32f, -0.34f, 0.64f, 0.65f, Color(17, 27, 37));
        for (float x : {-0.35f, 0.35f}){
            for (float y : {-0.36f, 0.34f}){
                disc(x, y, 0.027f, Color(157, 173, 183));
            }
        }
        disc(0.f, -0.035f, 0.275f, Color(65, 82, 96));
        disc(0.f, -0.035f, 0.245f, Color(9, 18, 27));
        constexpr int segments = 16;
        constexpr float tau = 6.28318530718f;
        const int lit = static_cast<int>(std::ceil(fraction * segments));
        for (int i = 0; i < segments; ++i){
            const float angle = -tau * 0.25f + tau * static_cast<float>(i) / segments;
            const float x = std::cos(angle) * 0.201f;
            const float y = -0.035f + std::sin(angle) * 0.201f;
            disc(x, y, 0.026f, i < lit ? indicator : Color(51, 66, 80));
        }
        disc(0.f, -0.035f, 0.105f, Color(42, 57, 70));
        disc(0.f, -0.035f, 0.072f, indicator);
        // Two small status strips: retrigger availability and actor eligibility.
        rect(-0.23f, 0.265f, 0.20f, 0.045f, object.isRetriggerable() ? blue : Color(72, 83, 94));
        rect(0.03f, 0.265f, 0.20f, 0.045f, actorAuthorityColor(object.getActorFilter()));
        drawEchoOnlyOutline({center + Vec2f{-.41f * unit, -.42f * unit}, {.82f * unit, .82f * unit}},
                            object.getActorFilter());
    }

    void drawLaserBarrier(const LaserBarrier &object){
        const bool active = object.isActive(), warning = object.isWarning();
        const float t = static_cast<float>(object.getTransitionTicks()) / 10.f;
        const float smooth = t * t * (3.f - 2.f * t);
        const auto alpha = [](float a){ return static_cast<std::uint8_t>(std::clamp(a, 0.f, 255.f)); };
        const float pulse =
            warning ? .55f + .45f * std::sin(static_cast<float>(object.getPhaseTicks() % 30) * .20943951f)
                    : 0.f;
        for (const auto &span : object.getBeamSpans()){
            const auto area = span.area;
            const float length = span.vertical ? area.size.y : area.size.x;
            const float width = span.vertical ? area.size.x : area.size.y;
            auto rect = [&](float x, float y, float dx, float dy, Color c){
                if (dx <= 0.f || dy <= 0.f)
                    return;
                rectangle({area.position + (span.vertical ? Vec2f{y, x} : Vec2f{x, y}),
                           span.vertical ? Vec2f{dy, dx} : Vec2f{dx, dy}},
                          c);
            };
            const auto edge = active    ? Color(255, 75, 88, 180)
                              : warning ? Color(240, 190, 70, alpha(100.f + 100.f * pulse))
                                        : Color(69, 225, 155, 90);
            // Full collision footprint stays visible from the first lethal tick.
            rect(0, 0, length, width,
                 active    ? Color(210, 30, 45, alpha(35.f + 12.f * smooth))
                 : warning ? Color(240, 175, 55, alpha(14.f + 16.f * pulse))
                           : Color(69, 225, 155, 8));
            rect(0, 0, length, 1.f, edge);
            rect(0, width - 1.f, length, 1.f, edge);
            rect(0, 0, 1.f, width, edge);
            rect(length - 1.f, 0, 1.f, width, edge);
            const float cap = std::min(width * .15f, length * .18f);
            const float beamLength = length - 2.f * cap;
            const auto lamp = active    ? Color(255, 96, 103)
                              : warning ? Color(240, 190, 70)
                                        : Color(69, 225, 155);
            // Low-profile machined emitter and receiver at the two ends only.
            for (float x : {0.f, length - cap}){
                rect(x, 1.f, cap, width - 2.f, Color(20, 26, 32));
                rect(x + .6f, 2.f, cap - 1.2f, width - 4.f, Color(70, 80, 88));
                rect(x + 1.f, 3.f, cap - 2.f, width - 6.f, Color(37, 45, 53));
                rect(x + .8f, 2.f, cap - 1.6f, 1.f, Color(130, 139, 145));
                for (float y : {3.f, width - 5.f})
                    rect(x + 1.f, y, 1.5f, 1.5f, Color(168, 176, 181));
                for (int i = 1; i <= 3; ++i){
                    const float y = width * static_cast<float>(i) / 4.f;
                    const float aperture = std::min(3.f, cap * .6f);
                    const float start = x == 0.f ? cap - aperture : x;
                    rect(start, y - 2.4f, aperture, 4.8f, Color(13, 19, 23));
                    rect(start, y - .9f, aperture, 1.8f, lamp);
                }
            }
            for (int i = 1; i <= 3; ++i){
                const float y = width * static_cast<float>(i) / 4.f;
                if (active){
                    // Continuous core is already connected when collision becomes lethal.
                    rect(cap, y - 4.f, beamLength, 8.f, Color(255, 35, 50, alpha(18.f + 20.f * smooth)));
                    rect(cap, y - 2.f, beamLength, 4.f, Color(255, 50, 64, alpha(80.f + 65.f * smooth)));
                    rect(cap, y - .9f, beamLength, 1.8f, Color(255, 84, 96));
                    rect(cap, y - .3f, beamLength, .6f, Color(255, 228, 223));
                } else if (warning){
                    rect(cap, y - .45f, beamLength, .9f, Color(240, 190, 70, alpha(35.f + 100.f * pulse)));
                } else if (object.getTransitionTicks() < 10){
                    // Disconnected, dim afterglow retracts to both emitters. Not lethal.
                    const float tail = beamLength * .44f * (1.f - smooth);
                    const auto after = Color(255, 65, 75, alpha(80.f * (1.f - smooth)));
                    rect(cap, y - .7f, tail, 1.4f, after);
                    rect(length - cap - tail, y - .7f, tail, 1.4f, after);
                }
            }
        }
    }

} // namespace chrono
