#pragma once
#include "Core/Types.h"

#include <cmath>
#include <cstdint>

namespace chrono::actorVisual {
    // All material math is presentation-only. Input and output are straight RGBA;
    // the Allegro adapter converts to and from premultiplied bitmap storage.
    inline float smooth(float lo, float hi, float x){
        const float t = std::clamp((x - lo) / (hi - lo), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }

    inline std::uint8_t byte(float x){
        return static_cast<std::uint8_t>(std::lround(std::clamp(x, 0.f, 1.f) * 255.f));
    }

    inline float mix(float a, float b, float t){
        return a + (b - a) * t;
    }

    inline Color material(Color source, Color energy, int row, bool historical){
        if (!source.a)
            return Color::Transparent;
        const float r = source.r / 255.f, g = source.g / 255.f, b = source.b / 255.f;
        const float er = energy.r / 255.f, eg = energy.g / 255.f, eb = energy.b / 255.f;
        const float brightness = std::max(g, b);
        const float mask = smooth(.12f, .38f, std::min(g, b) - r) * smooth(.25f, .60f, brightness);
        if (historical){
            const float intensity = .8f + .2f * (.299f * r + .587f * g + .114f * b);
            return {byte(mix(r, er * intensity, .95f)), byte(mix(g, eg * intensity, .95f)),
                    byte(mix(b, eb * intensity, .95f)), source.a};
        }
        const float scan = row % 3 == 0 ? .92f : 1.f;
        auto channel = [&](float base, float e){
            return byte(mix(std::min(1.f, base * 1.15f) * scan, std::min(1.f, e * brightness * 1.10f), mask));
        };
        return {channel(r, er), channel(g, eg), channel(b, eb),
                byte(source.a / 255.f * mix(energy.a / 255.f, 240.f / 255.f, mask))};
    }

    inline float dissolveThreshold(int x, int y){
        // Stable three-source-pixel cells; deterministic across platforms/ticks.
        std::uint32_t h = std::uint32_t(x) * 0x9e3779b9u ^ std::uint32_t(y) * 0x85ebca6bu;
        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        h *= 0x846ca68bu;
        h ^= h >> 16;
        const float noise = float(h & 0xffffu) / 65536.f;
        return .78f * noise + .22f * std::clamp((y * 3.f + 1.5f) / 64.f, 0.f, 1.f);
    }
} // namespace chrono::actorVisual
