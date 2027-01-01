#pragma once
#include "terra/core/math/detmath.h"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace terra::math {
template <class T>
concept Component = Real<T> || std::same_as<T, std::int32_t> || std::same_as<T, std::int64_t>;
template <Component T, std::size_t N> struct Vec;
namespace impl {
template <class V, class T, std::size_t N>
inline constexpr bool packed = std::is_trivially_copyable_v<V> && std::is_standard_layout_v<V> &&
                               sizeof(V) == N * sizeof(T) && alignof(V) == alignof(T);
}

// Indices must be in [0,N). Named members are not an array.
template <Component T> struct Vec<T, 2> {
    T x{}, y{};
    constexpr T& operator[](std::size_t i) noexcept {
        return i == 0 ? x : y;
    }
    constexpr const T& operator[](std::size_t i) const noexcept {
        return i == 0 ? x : y;
    }
    constexpr bool operator==(const Vec&) const noexcept = default;
};

template <Component T> using Vec2 = Vec<T, 2>;
using Vec2f = Vec2<float>;
static_assert(impl::packed<Vec2f, float, 2>);
using Vec2d = Vec2<double>;
static_assert(impl::packed<Vec2d, double, 2>);
using Vec2i = Vec2<std::int32_t>;
static_assert(impl::packed<Vec2i, std::int32_t, 2>);
using Vec2l = Vec2<std::int64_t>;
static_assert(impl::packed<Vec2l, std::int64_t, 2>);

template <Component T> struct Vec<T, 3> {
    T x{}, y{}, z{};
    constexpr T& operator[](std::size_t i) noexcept {
        return i == 0 ? x : i == 1 ? y : z;
    }
    constexpr const T& operator[](std::size_t i) const noexcept {
        return i == 0 ? x : i == 1 ? y : z;
    }
    constexpr bool operator==(const Vec&) const noexcept = default;
};

template <Component T> using Vec3 = Vec<T, 3>;
using Vec3f = Vec3<float>;
static_assert(impl::packed<Vec3f, float, 3>);
using Vec3d = Vec3<double>;
static_assert(impl::packed<Vec3d, double, 3>);
using Vec3i = Vec3<std::int32_t>;
static_assert(impl::packed<Vec3i, std::int32_t, 3>);
using Vec3l = Vec3<std::int64_t>;
static_assert(impl::packed<Vec3l, std::int64_t, 3>);

template <Component T> struct Vec<T, 4> {
    T x{}, y{}, z{}, w{};
    constexpr T& operator[](std::size_t i) noexcept {
        return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
    }
    constexpr const T& operator[](std::size_t i) const noexcept {
        return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
    }
    constexpr bool operator==(const Vec&) const noexcept = default;
};

template <Component T> using Vec4 = Vec<T, 4>;
using Vec4f = Vec4<float>;
static_assert(impl::packed<Vec4f, float, 4>);
using Vec4d = Vec4<double>;
static_assert(impl::packed<Vec4d, double, 4>);
using Vec4i = Vec4<std::int32_t>;
static_assert(impl::packed<Vec4i, std::int32_t, 4>);
using Vec4l = Vec4<std::int64_t>;
static_assert(impl::packed<Vec4l, std::int64_t, 4>);

// Integer intermediates must fit. Division requires valid nonzero divisors.
template <Component T, std::size_t N>
constexpr Vec<T, N> operator+(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] += b[i];
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator+(Vec<T, N> a, std::type_identity_t<T> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] += b;
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator-(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] -= b[i];
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator-(Vec<T, N> a, std::type_identity_t<T> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] -= b;
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator*(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] *= b[i];
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator*(Vec<T, N> a, std::type_identity_t<T> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] *= b;
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator/(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] /= b[i];
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator/(Vec<T, N> a, std::type_identity_t<T> b) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] /= b;
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> operator*(std::type_identity_t<T> s, Vec<T, N> v) noexcept {
    return v * s;
}

template <Component T, std::size_t N> constexpr Vec<T, N> operator-(Vec<T, N> a) noexcept {
    for (std::size_t i = 0; i < N; ++i)
        a[i] = -a[i];
    return a;
}

// Start with x*x' and add y*y', z*z', w*w' in order. No leading zero.
template <Component T, std::size_t N> constexpr T dot(Vec<T, N> a, Vec<T, N> b) noexcept {
    T sum = a.x * b.x;
    for (std::size_t i = 1; i < N; ++i)
        sum = sum + a[i] * b[i];
    return sum;
}

template <Component T> constexpr Vec3<T> cross(Vec3<T> a, Vec3<T> b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

template <Component T, std::size_t N> constexpr T length_sq(Vec<T, N> v) noexcept {
    return dot(v, v);
}

template <Component T, std::size_t N> constexpr Vec<T, N> min(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i) {
        if constexpr (Real<T>)
            a[i] = math::min(a[i], b[i]);
        else if (b[i] < a[i])
            a[i] = b[i];
    }
    return a;
}

template <Component T, std::size_t N> constexpr Vec<T, N> max(Vec<T, N> a, Vec<T, N> b) noexcept {
    for (std::size_t i = 0; i < N; ++i) {
        if constexpr (Real<T>)
            a[i] = math::max(a[i], b[i]);
        else if (b[i] > a[i])
            a[i] = b[i];
    }
    return a;
}

template <Component T, std::size_t N> constexpr Vec<T, N> abs(Vec<T, N> a) noexcept {
    for (std::size_t i = 0; i < N; ++i) {
        if constexpr (Real<T>)
            a[i] = math::abs(a[i]);
        else if (a[i] < 0)
            a[i] = -a[i];
    }
    return a;
}

template <Real T, std::size_t N> inline Vec<T, N> floor(Vec<T, N> a) noexcept {
    for (std::size_t i = 0; i < N; ++i) {
        a[i] = math::floor(a[i]);
    }
    return a;
}

template <Real T, std::size_t N> inline Vec<T, N> lerp(Vec<T, N> a, Vec<T, N> b, T t) noexcept {
    for (std::size_t i = 0; i < N; ++i) {
        a[i] = math::lerp(a[i], b[i], t);
    }
    return a;
}

template <Component T, std::size_t N>
constexpr Vec<T, N> clamp(Vec<T, N> v, Vec<T, N> lo, Vec<T, N> hi) noexcept {
    return math::min(hi, math::max(lo, v));
}

namespace impl {
template <Real T, std::size_t N> inline T scale_of(Vec<T, N> v) noexcept {
    T s = 0;
    for (std::size_t i = 0; i < N; ++i)
        s = math::max(s, math::abs(v[i]));
    return s;
}
} // namespace impl

template <Real T, std::size_t N> inline T length(Vec<T, N> v) noexcept {
    const T s = impl::scale_of(v);
    return s == 0 ? T{0} : s * math::sqrt(length_sq(v / s));
}

template <Real T, std::size_t N> inline T distance(Vec<T, N> a, Vec<T, N> b) noexcept {
    return length(a - b);
}

template <Real T, std::size_t N>
inline Vec<T, N> normalize_or(Vec<T, N> v, Vec<T, N> fallback) noexcept {
    const T s = impl::scale_of(v);
    if (s == 0)
        return fallback;
    const auto u = v / s;
    return u / math::sqrt(length_sq(u));
}

template <Real T, std::size_t N> inline Vec<T, N> normalize(Vec<T, N> v) noexcept {
    return normalize_or(v, Vec<T, N>{});
}

// Ordered unsigned difference gives the exact magnitude even across INT64_MIN.
// Round the magnitude explicitly to binary32, ties to even, then restore sign.
namespace impl {
constexpr float local_delta(std::int64_t x, std::int64_t origin) noexcept {
    const auto a = static_cast<std::uint64_t>(x), b = static_cast<std::uint64_t>(origin);
    const auto d = x < origin ? b - a : a - b;
    const int shift = static_cast<int>(std::bit_width(d)) - 24;
    if (shift <= 0)
        return x < origin ? -static_cast<float>(d) : static_cast<float>(d);
    auto top = d >> shift;
    const auto rest = d - (top << shift), half = std::uint64_t{1} << (shift - 1);
    if (rest > half || (rest == half && (top & 1U) != 0))
        ++top;
    const float result = static_cast<float>(top) * static_cast<float>(std::uint64_t{1} << shift);
    return x < origin ? -result : result;
}
} // namespace impl

constexpr Vec3f lattice_to_local(Vec3l lattice, Vec3l origin) noexcept {
    return {impl::local_delta(lattice.x, origin.x), impl::local_delta(lattice.y, origin.y),
            impl::local_delta(lattice.z, origin.z)};
}
} // namespace terra::math
