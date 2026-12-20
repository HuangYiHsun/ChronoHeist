#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>

namespace chrono {
    // World-space coordinates and tile indices do not depend on a renderer.
    template<typename T> struct Vec2 {
            T x{};
            T y{};

            constexpr Vec2() = default;

            constexpr Vec2(T xValue, T yValue) : x(xValue), y(yValue){}

            template<typename U>
            explicit constexpr Vec2(const Vec2<U> &other)
                : x(static_cast<T>(other.x)), y(static_cast<T>(other.y)){}

            constexpr Vec2 &operator+=(Vec2 rhs){
                x += rhs.x;
                y += rhs.y;
                return *this;
            }

            constexpr Vec2 &operator-=(Vec2 rhs){
                x -= rhs.x;
                y -= rhs.y;
                return *this;
            }

            constexpr Vec2 &operator*=(T scalar){
                x *= scalar;
                y *= scalar;
                return *this;
            }

            // The caller must supply a nonzero divisor.
            constexpr Vec2 &operator/=(T scalar){
                x /= scalar;
                y /= scalar;
                return *this;
            }

            friend constexpr Vec2 operator+(Vec2 lhs, Vec2 rhs){
                return lhs += rhs;
            }

            friend constexpr Vec2 operator-(Vec2 lhs, Vec2 rhs){
                return lhs -= rhs;
            }

            friend constexpr Vec2 operator-(Vec2 v){
                return {-v.x, -v.y};
            }

            friend constexpr Vec2 operator*(Vec2 v, T scalar){
                return v *= scalar;
            }

            friend constexpr Vec2 operator*(T scalar, Vec2 v){
                return v *= scalar;
            }

            friend constexpr Vec2 operator/(Vec2 v, T scalar){
                return v /= scalar;
            }

            friend constexpr bool operator==(Vec2 lhs, Vec2 rhs){
                return lhs.x == rhs.x && lhs.y == rhs.y;
            }

            friend constexpr bool operator!=(Vec2 lhs, Vec2 rhs){
                return !(lhs == rhs);
            }
    };

    using Vec2f = Vec2<float>;
    using Vec2i = Vec2<int>;
    using Vec2u = Vec2<unsigned int>;

    // Axis-aligned rectangle. Right and bottom edges are excluded, as in the
    // original collision queries. Edge contact alone is not an intersection.
    template<typename T> struct Rect {
            Vec2<T> position{};
            Vec2<T> size{};

            constexpr Rect() = default;

            constexpr Rect(Vec2<T> origin, Vec2<T> extent) : position(origin), size(extent){}

            template<typename U>
            explicit constexpr Rect(const Rect<U> &other)
                : position(Vec2<T>(other.position)), size(Vec2<T>(other.size)){}

            constexpr bool contains(Vec2<T> point) const{
                const T left = std::min(position.x, T(position.x + size.x));
                const T right = std::max(position.x, T(position.x + size.x));
                const T top = std::min(position.y, T(position.y + size.y));
                const T bottom = std::max(position.y, T(position.y + size.y));
                return point.x >= left && point.x < right && point.y >= top && point.y < bottom;
            }

            constexpr std::optional<Rect> findIntersection(const Rect &other) const{
                const T left = std::max(std::min(position.x, T(position.x + size.x)),
                                        std::min(other.position.x, T(other.position.x + other.size.x)));
                const T right = std::min(std::max(position.x, T(position.x + size.x)),
                                         std::max(other.position.x, T(other.position.x + other.size.x)));
                const T top = std::max(std::min(position.y, T(position.y + size.y)),
                                       std::min(other.position.y, T(other.position.y + other.size.y)));
                const T bottom = std::min(std::max(position.y, T(position.y + size.y)),
                                          std::max(other.position.y, T(other.position.y + other.size.y)));
                if (left >= right || top >= bottom)
                    return std::nullopt;
                return Rect{{left, top}, {right - left, bottom - top}};
            }

            friend constexpr bool operator==(const Rect &lhs, const Rect &rhs){
                return lhs.position == rhs.position && lhs.size == rhs.size;
            }

            friend constexpr bool operator!=(const Rect &lhs, const Rect &rhs){
                return !(lhs == rhs);
            }
    };

    using FloatRect = Rect<float>;
    using IntRect = Rect<int>;

    // Straight (unpremultiplied) RGBA. The presentation layer will handle
    // conversion to Allegro's color/blending conventions.
    struct Color {
            std::uint8_t r = 0;
            std::uint8_t g = 0;
            std::uint8_t b = 0;
            std::uint8_t a = 255;

            constexpr Color() = default;

            constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255)
                : r(red), g(green), b(blue), a(alpha){}

            friend constexpr bool operator==(Color lhs, Color rhs){
                return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
            }

            friend constexpr bool operator!=(Color lhs, Color rhs){
                return !(lhs == rhs);
            }

            static const Color White;
            static const Color Black;
            static const Color Transparent;
    };

    inline constexpr Color Color::White{255, 255, 255};
    inline constexpr Color Color::Black{0, 0, 0};
    inline constexpr Color Color::Transparent{0, 0, 0, 0};

} // namespace chrono
