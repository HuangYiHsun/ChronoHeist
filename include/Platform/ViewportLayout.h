#pragma once

#include "Core/Types.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace chrono {
    // The legacy menu is 1280x720. Gameplay has a variable-height canvas:
    // HUD + aspect-preserved world + tutorial (whose local y starts at 636).
    struct Viewport {
            FloatRect logical{};
            Vec2f offset{}; // physical pixel position of logical.position
            float scale = 0.f;
            IntRect physicalClip{};

            bool valid() const{
                return scale > 0.f;
            }

            // A logical one-pixel outline can disappear when the view shrinks.
            // Preserve at least the requested physical width independently of scale.
            float strokeWidth(float logicalWidth, float minPixels = 2.f) const{
                return valid() ? std::max(logicalWidth, minPixels / scale) : logicalWidth;
            }

            Vec2f toPixel(Vec2f point) const{
                return offset + (point - logical.position) * scale;
            }

            IntRect clip() const{
                return physicalClip;
            }

            std::optional<Vec2f> fromPixel(Vec2i point) const{
                if (!valid() || !clip().contains(point))
                    return std::nullopt;
                // Pixel centers are used for hit testing. Rounded clips define the
                // actual visible pixels; clamp subpixel rounding at their edges.
                auto value = logical.position + (Vec2f(point) + Vec2f{0.5f, 0.5f} - offset) / scale;
                const auto end = logical.position + logical.size;
                value.x = std::clamp(value.x, logical.position.x, std::nextafter(end.x, logical.position.x));
                value.y = std::clamp(value.y, logical.position.y, std::nextafter(end.y, logical.position.y));
                return value;
            }
    };

    struct ViewportLayout {
            static constexpr float uiWidth = 1280.f, uiHeight = 720.f;
            static constexpr float hudHeight = 105.f, tutorialHeight = 84.f;
            Viewport menu, canvas, hud, world, tutorial;

            static ViewportLayout calculate(Vec2i screen, Vec2f worldSize){
                ViewportLayout result;
                if (screen.x <= 0 || screen.y <= 0)
                    return result;
                const Vec2f pixels(screen);
                const auto fit = [&](Vec2f size){
                    const float scale = std::min(pixels.x / size.x, pixels.y / size.y);
                    const Vec2f offset = (pixels - size * scale) * 0.5f;
                    const auto end = offset + size * scale;
                    const Vec2i a{int(std::lround(offset.x)), int(std::lround(offset.y))};
                    const Vec2i b{int(std::lround(end.x)), int(std::lround(end.y))};
                    return Viewport{{{0.f, 0.f}, size}, offset, scale, {a, b - a}};
                };
                result.menu = fit({uiWidth, uiHeight});
                if (!(worldSize.x > 0.f && worldSize.y > 0.f) || !std::isfinite(worldSize.x) ||
                    !std::isfinite(worldSize.y))
                    return result;
                const float worldScale = uiWidth / worldSize.x;
                const float worldHeight = worldSize.y * worldScale;
                const float canvasHeight = hudHeight + worldHeight + tutorialHeight;
                if (!std::isfinite(canvasHeight) || !(worldHeight > 0.f) || !std::isfinite(worldScale))
                    return result;
                result.canvas = fit({uiWidth, canvasHeight});
                const auto &c = result.canvas;
                // Calculate shared pixel boundaries once; independent float products
                // can otherwise round a common edge differently at half-pixel ties.
                const auto all = c.clip();
                const int top = all.position.y, bottom = top + all.size.y;
                const int hudEnd = std::clamp(int(std::lround(c.toPixel({0.f, hudHeight}).y)), top, bottom);
                const int worldEnd =
                    std::clamp(int(std::lround(c.toPixel({0.f, hudHeight + worldHeight}).y)), hudEnd, bottom);
                const auto band = [&](int y0, int y1) -> IntRect {
                    return {{all.position.x, y0}, {all.size.x, y1 - y0}};
                };
                result.hud = {{{0.f, 0.f}, {uiWidth, hudHeight}}, c.offset, c.scale, band(top, hudEnd)};
                result.world = {{{0.f, 0.f}, worldSize},
                                c.toPixel({0.f, hudHeight}),
                                c.scale * worldScale,
                                band(hudEnd, worldEnd)};
                result.tutorial = {{{0.f, uiHeight - tutorialHeight}, {uiWidth, tutorialHeight}},
                                   c.toPixel({0.f, hudHeight + worldHeight}),
                                   c.scale,
                                   band(worldEnd, bottom)};
                return result;
            }
    };

} // namespace chrono
