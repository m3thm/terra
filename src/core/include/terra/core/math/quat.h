#pragma once
#include "terra/core/math/mat.h"

namespace terra::math {
// Hamilton product, vector part first. Default is identity.
template <Real T> struct Quat {
    T x{}, y{}, z{}, w{1};
    constexpr Vec3<T> xyz() const noexcept {
        return {x, y, z};
    }
    constexpr Vec4<T> components() const noexcept {
        return {x, y, z, w};
    }
    constexpr bool operator==(const Quat&) const noexcept = default;
};

using Quatf = Quat<float>;
using Quatd = Quat<double>;
static_assert(impl::packed<Quatf, float, 4> && impl::packed<Quatd, double, 4>);
template <Real T> constexpr Quat<T> conjugate(Quat<T> q) noexcept {
    return {-q.x, -q.y, -q.z, q.w};
}

template <Real T> constexpr Quat<T> operator*(Quat<T> a, Quat<T> b) noexcept {
    const auto v = (a.w * b.xyz() + b.w * a.xyz()) + cross(a.xyz(), b.xyz());
    return {v.x, v.y, v.z, a.w * b.w - dot(a.xyz(), b.xyz())};
}

namespace impl {
template <Real T> constexpr Quat<T> quaternion(Vec4<T> v) noexcept {
    return {v.x, v.y, v.z, v.w};
}
} // namespace impl

template <Real T> inline Quat<T> normalize(Quat<T> q) noexcept {
    return impl::quaternion(normalize_or(q.components(), Quat<T>{}.components()));
}

template <Real T> inline Quat<T> quat_axis_angle(Vec3<T> axis, T angle_rad) noexcept {
    const auto u = normalize(axis);
    if (u == Vec3<T>{})
        return {};
    const T half = angle_rad / T{2};
    const auto v = u * math::sin(half);
    return normalize(Quat<T>{v.x, v.y, v.z, math::cos(half)});
}

// Unit quaternion required for rotate and to_mat3.
template <Real T> constexpr Vec3<T> rotate(Quat<T> q, Vec3<T> v) noexcept {
    const auto t = T{2} * cross(q.xyz(), v);
    return (v + q.w * t) + cross(q.xyz(), t);
}

template <Real T> constexpr Mat3<T> to_mat3(Quat<T> q) noexcept {
    auto m = Mat3<T>::identity();
    for (std::size_t c = 0; c < 3; ++c)
        m[c] = rotate(q, m[c]);
    return m;
}

// Proper orthonormal rotation only. Use w for positive trace, otherwise the largest spatial
// component.
template <Real T> inline Quat<T> from_mat3(const Mat3<T>& m) noexcept {
    const T trace = (m[0][0] + m[1][1]) + m[2][2];
    if (trace > 0) {
        const T s = T{2} * math::sqrt(T{1} + trace);
        return normalize(Quat<T>{(m[1][2] - m[2][1]) / s, (m[2][0] - m[0][2]) / s,
                                 (m[0][1] - m[1][0]) / s, s / T{4}});
    }
    std::size_t i = m[1][1] > m[0][0] ? 1U : 0U;
    if (m[2][2] > m[i][i])
        i = 2;
    const auto j = (i + 1) % 3, k = (i + 2) % 3;
    const T s = T{2} * math::sqrt(((T{1} + m[i][i]) - m[j][j]) - m[k][k]);
    Vec3<T> v{};
    v[i] = s / T{4};
    v[j] = (m[i][j] + m[j][i]) / s;
    v[k] = (m[i][k] + m[k][i]) / s;
    return normalize(Quat<T>{v.x, v.y, v.z, (m[j][k] - m[k][j]) / s});
}

template <Real T> inline Quat<T> nlerp(Quat<T> a, Quat<T> b, T t) noexcept {
    const auto u = normalize(a).components(), v = normalize(b).components();
    return normalize(impl::quaternion(math::lerp(u, dot(u, v) < 0 ? -v : v, t)));
}

template <Real T> inline Quat<T> slerp(Quat<T> a, Quat<T> b, T t) noexcept {
    const auto u = normalize(a).components();
    auto v = normalize(b).components();
    T d = dot(u, v);
    if (d < 0) {
        v = -v;
        d = -d;
    }
    if (t == 0)
        return impl::quaternion(u);
    if (t == 1)
        return impl::quaternion(v);
    if (T{1} - d <= T{16} * std::numeric_limits<T>::epsilon())
        return nlerp(a, b, t);
    const T theta = math::atan2(length(v - u * d), d);
    const auto sum = u * math::sin((T{1} - t) * theta) + v * math::sin(t * theta);
    return normalize(impl::quaternion(sum));
}
} // namespace terra::math
