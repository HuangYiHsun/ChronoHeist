#pragma once
#include "Core/Types.h"

#include <cmath>

namespace chrono::temporalVisual {
    struct Sample {
            Vec2f uv, split;
            float light, glow;
    };

    inline float smooth(float a, float b, float x){
        const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }

    inline Sample sample(Vec2f uv, Vec2f origin, float aspect, float progress){
        const float p = std::clamp(progress, 0.f, 1.f), fade = (1 - p) * (1 - p),
                    burst = 1 - smooth(0, .48f, p);
        const Vec2f delta{(uv.x - origin.x) * aspect, uv.y - origin.y};
        const float r = std::hypot(delta.x, delta.y);
        const Vec2f dir{delta.x / std::max(r, .001f) / aspect, delta.y / std::max(r, .001f)};
        const float reach =
            std::hypot(std::max(origin.x, 1 - origin.x) * aspect, std::max(origin.y, 1 - origin.y)) + .12f;
        const float front = .02f + (reach - .02f) * (1 - smooth(0, .9f, p)), wave = (r - front) / .075f,
                    second = (r - front + .13f) / .055f;
        const float ring = std::exp(-wave * wave), inner = std::exp(-second * second);
        Vec2f q = uv + dir * ((.025f * std::sin((r - front) * 75) * ring - .012f * inner) * (1 - p)) -
                  (uv - origin) * (.055f * burst);
        // Approximate the original temporal scan-band displacement on the mesh.
        const auto hash = [](float x){
            const float n = std::sin(x * 127.1f + 19.7f) * 43758.5453f;
            return n - std::floor(n);
        };
        const float band = std::floor(uv.y * 34), tick = std::floor(p * 18);
        if (hash(band + tick * 71) > .76f)
            q.x += (hash(band * 3 + tick * 19) - .5f) * .028f * burst;
        const float edge = smooth(.28f, .70f, std::hypot(uv.x - .5f, (uv.y - .5f) * .86f));
        return {q, dir * (.004f * burst + .004f * ring * (1 - p)), 1 - .21f * edge * fade,
                (ring * .34f + inner * .15f) * (1 - p) + .18f * edge * (1 - p) + .06f * fade};
    }
}
