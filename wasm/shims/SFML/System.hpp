/*
** R-Type — cible WebAssembly
**
** Remplace <SFML/System.hpp>. Voir wasm/README.md pour la démarche.
**
** Vecteurs, rectangles et horloges : tout est ici sans dépendance, seul
** Clock touche à SDL pour lire le temps.
*/

#ifndef WASM_SHIM_SFML_SYSTEM_HPP_
    #define WASM_SHIM_SFML_SYSTEM_HPP_

#include <cmath>
#include <cstdint>
#include <ostream>

namespace sf {

// ------------------------------------------------------------------ Vector2

template <typename T>
class Vector2 {
    public:
        constexpr Vector2() = default;
        constexpr Vector2(T x_, T y_) : x(x_), y(y_) {}

        template <typename U>
        constexpr explicit Vector2(const Vector2<U> &other)
            : x(static_cast<T>(other.x)), y(static_cast<T>(other.y)) {}

        T x{};
        T y{};
};

template <typename T>
constexpr Vector2<T> operator+(const Vector2<T> &a, const Vector2<T> &b)
{
    return {a.x + b.x, a.y + b.y};
}

template <typename T>
constexpr Vector2<T> operator-(const Vector2<T> &a, const Vector2<T> &b)
{
    return {a.x - b.x, a.y - b.y};
}

template <typename T>
constexpr Vector2<T> operator-(const Vector2<T> &v)
{
    return {-v.x, -v.y};
}

template <typename T>
constexpr Vector2<T> operator*(const Vector2<T> &v, T scalar)
{
    return {v.x * scalar, v.y * scalar};
}

template <typename T>
constexpr Vector2<T> operator*(T scalar, const Vector2<T> &v)
{
    return {v.x * scalar, v.y * scalar};
}

template <typename T>
constexpr Vector2<T> operator/(const Vector2<T> &v, T scalar)
{
    return {v.x / scalar, v.y / scalar};
}

template <typename T>
constexpr Vector2<T> &operator+=(Vector2<T> &a, const Vector2<T> &b)
{
    a.x += b.x; a.y += b.y; return a;
}

template <typename T>
constexpr Vector2<T> &operator-=(Vector2<T> &a, const Vector2<T> &b)
{
    a.x -= b.x; a.y -= b.y; return a;
}

template <typename T>
constexpr bool operator==(const Vector2<T> &a, const Vector2<T> &b)
{
    return a.x == b.x && a.y == b.y;
}

template <typename T>
constexpr bool operator!=(const Vector2<T> &a, const Vector2<T> &b)
{
    return !(a == b);
}

template <typename T>
std::ostream &operator<<(std::ostream &os, const Vector2<T> &v)
{
    return os << '(' << v.x << ", " << v.y << ')';
}

using Vector2f = Vector2<float>;
using Vector2i = Vector2<int>;
using Vector2u = Vector2<unsigned int>;

// --------------------------------------------------------------------- Rect

template <typename T>
class Rect {
    public:
        constexpr Rect() = default;
        constexpr Rect(T left_, T top_, T width_, T height_)
            : left(left_), top(top_), width(width_), height(height_) {}
        constexpr Rect(const Vector2<T> &position, const Vector2<T> &size)
            : left(position.x), top(position.y), width(size.x), height(size.y) {}

        template <typename U>
        constexpr explicit Rect(const Rect<U> &other)
            : left(static_cast<T>(other.left)), top(static_cast<T>(other.top)),
              width(static_cast<T>(other.width)), height(static_cast<T>(other.height)) {}

        constexpr bool contains(T px, T py) const
        {
            // Bornes normalisées : SFML accepte les rectangles à dimensions
            // négatives, et le menu s'en sert sans le savoir.
            const T minX = width < T() ? left + width : left;
            const T maxX = width < T() ? left : left + width;
            const T minY = height < T() ? top + height : top;
            const T maxY = height < T() ? top : top + height;
            return px >= minX && px < maxX && py >= minY && py < maxY;
        }

        constexpr bool contains(const Vector2<T> &point) const
        {
            return contains(point.x, point.y);
        }

        constexpr bool intersects(const Rect<T> &other) const
        {
            const T r1MinX = width < T() ? left + width : left;
            const T r1MaxX = width < T() ? left : left + width;
            const T r1MinY = height < T() ? top + height : top;
            const T r1MaxY = height < T() ? top : top + height;

            const T r2MinX = other.width < T() ? other.left + other.width : other.left;
            const T r2MaxX = other.width < T() ? other.left : other.left + other.width;
            const T r2MinY = other.height < T() ? other.top + other.height : other.top;
            const T r2MaxY = other.height < T() ? other.top : other.top + other.height;

            return r1MinX < r2MaxX && r1MaxX > r2MinX &&
                   r1MinY < r2MaxY && r1MaxY > r2MinY;
        }

        constexpr Vector2<T> getPosition() const { return {left, top}; }
        constexpr Vector2<T> getSize() const { return {width, height}; }

        T left{};
        T top{};
        T width{};
        T height{};
};

using IntRect = Rect<int>;
using FloatRect = Rect<float>;

// --------------------------------------------------------------- Time/Clock

class Time {
    public:
        constexpr Time() = default;
        constexpr explicit Time(std::int64_t microseconds) : _micro(microseconds) {}

        constexpr float asSeconds() const { return static_cast<float>(_micro) / 1000000.f; }
        constexpr std::int32_t asMilliseconds() const
        {
            return static_cast<std::int32_t>(_micro / 1000);
        }
        constexpr std::int64_t asMicroseconds() const { return _micro; }

        static const Time Zero;

    private:
        std::int64_t _micro{};
};

inline const Time Time::Zero{};

constexpr Time seconds(float amount)
{
    return Time(static_cast<std::int64_t>(amount * 1000000.f));
}

constexpr Time milliseconds(std::int32_t amount)
{
    return Time(static_cast<std::int64_t>(amount) * 1000);
}

constexpr Time microseconds(std::int64_t amount) { return Time(amount); }

constexpr bool operator<(Time a, Time b) { return a.asMicroseconds() < b.asMicroseconds(); }
constexpr bool operator>(Time a, Time b) { return a.asMicroseconds() > b.asMicroseconds(); }
constexpr bool operator<=(Time a, Time b) { return a.asMicroseconds() <= b.asMicroseconds(); }
constexpr bool operator>=(Time a, Time b) { return a.asMicroseconds() >= b.asMicroseconds(); }
constexpr bool operator==(Time a, Time b) { return a.asMicroseconds() == b.asMicroseconds(); }
constexpr Time operator-(Time a, Time b) { return Time(a.asMicroseconds() - b.asMicroseconds()); }
constexpr Time operator+(Time a, Time b) { return Time(a.asMicroseconds() + b.asMicroseconds()); }

class Clock {
    public:
        Clock();
        Time getElapsedTime() const;
        Time restart();

    private:
        std::int64_t _start;
};

/** Sans effet dans un navigateur : le fil principal ne doit jamais dormir. */
void sleep(Time duration);

}

#endif /* !WASM_SHIM_SFML_SYSTEM_HPP_ */
