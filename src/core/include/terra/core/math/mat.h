#pragma once
#include "terra/core/error.h"
#include "terra/core/math/vec.h"
#include <array>
#include <limits>

namespace terra::math {
// Column vectors. m[c][r] addresses row r of column c. A*B applies B first.
template <Real T, std::size_t N>
    requires(N == 3 || N == 4)
struct Mat {
    std::array<Vec<T, N>, N> columns{};
    constexpr auto& operator[](std::size_t c) noexcept {
        return columns[c];
    }
    constexpr const auto& operator[](std::size_t c) const noexcept {
        return columns[c];
    }
    static constexpr Mat identity() noexcept {
        Mat m{};
        for (std::size_t i = 0; i < N; ++i)
            m[i][i] = T{1};
        return m;
    }
    constexpr bool operator==(const Mat&) const noexcept = default;
};

template <Real T> using Mat3 = Mat<T, 3>;
template <Real T> using Mat4 = Mat<T, 4>;
using Mat3f = Mat3<float>;
using Mat3d = Mat3<double>;
using Mat4f = Mat4<float>;
using Mat4d = Mat4<double>;
static_assert(impl::packed<Mat3f, float, 9> && impl::packed<Mat3d, double, 9>);
static_assert(impl::packed<Mat4f, float, 16> && impl::packed<Mat4d, double, 16>);

// Each output starts at k=0 and accumulates in increasing k, without contraction.
template <Real T, std::size_t N>
constexpr Vec<T, N> operator*(const Mat<T, N>& m, Vec<T, N> v) noexcept {
    Vec<T, N> result{};
    for (std::size_t r = 0; r < N; ++r) {
        T sum = m[0][r] * v[0];
        for (std::size_t k = 1; k < N; ++k)
            sum = sum + m[k][r] * v[k];
        result[r] = sum;
    }
    return result;
}

template <Real T, std::size_t N>
constexpr Mat<T, N> operator*(const Mat<T, N>& a, const Mat<T, N>& b) noexcept {
    Mat<T, N> out{};
    for (std::size_t c = 0; c < N; ++c)
        out[c] = a * b[c];
    return out;
}

template <Real T, std::size_t N> constexpr Mat<T, N> transpose(const Mat<T, N>& a) noexcept {
    Mat<T, N> out{};
    for (std::size_t c = 0; c < N; ++c)
        for (std::size_t r = 0; r < N; ++r)
            out[c][r] = a[r][c];
    return out;
}

namespace impl {
// Minor in row order. Expand along its first row.
template <Real T, std::size_t N>
constexpr T cofactor(const Mat<T, N>& a, std::size_t row, std::size_t col) noexcept {
    std::array<T, (N - 1) * (N - 1)> x{};
    std::size_t k = 0;
    for (std::size_t r = 0; r < N; ++r)
        if (r != row)
            for (std::size_t c = 0; c < N; ++c)
                if (c != col)
                    x[k++] = a[c][r];
    T d{};
    if constexpr (N == 3)
        d = x[0] * x[3] - x[1] * x[2];
    else
        d = (x[0] * (x[4] * x[8] - x[5] * x[7]) - x[1] * (x[3] * x[8] - x[5] * x[6])) +
            x[2] * (x[3] * x[7] - x[4] * x[6]);
    return (row + col) % 2 == 0 ? d : -d;
}
} // namespace impl

template <Real T, std::size_t N> constexpr T determinant(const Mat<T, N>& a) noexcept {
    T d = a[0][0] * impl::cofactor(a, 0, 0);
    for (std::size_t c = 1; c < N; ++c)
        d += a[c][0] * impl::cofactor(a, 0, c);
    return d;
}

// B = D^-1 A, where D holds the row maxima in magnitude.
// A^-1 = adj(B) / det(B) * D^-1. Reject unreliable or unrepresentable results.
template <Real T, std::size_t N> Result<Mat<T, N>> inverse(const Mat<T, N>& a) {
    // A large translation must not dominate the row scales of a local frame.
    if constexpr (N == 4) {
        if (a[0].w == 0 && a[1].w == 0 && a[2].w == 0 && a[3].w == 1) {
            Mat3<T> linear{};
            Vec3<T> offset{};
            for (std::size_t r = 0; r < 3; ++r) {
                for (std::size_t c = 0; c < 3; ++c)
                    linear[c][r] = a[c][r];
                offset[r] = a[3][r];
                if (!std::isfinite(offset[r]))
                    return Error{ErrorCode::InvalidArgument, "Nonfinite offset"};
            }
            const auto inv = inverse(linear);
            if (!inv)
                return inv.error();
            const auto translation = -(inv.value() * offset);
            auto result = Mat4<T>::identity();
            for (std::size_t r = 0; r < 3; ++r) {
                if (!std::isfinite(translation[r]))
                    return Error{ErrorCode::OutOfRange, "Offset overflow"};
                for (std::size_t c = 0; c < 3; ++c)
                    result[c][r] = inv.value()[c][r];
                result[3][r] = translation[r];
            }
            return result;
        }
    }
    Mat<T, N> b{}, out{};
    Vec<T, N> scale{};
    for (std::size_t r = 0; r < N; ++r) {
        for (std::size_t c = 0; c < N; ++c) {
            if (!std::isfinite(a[c][r]))
                return Error{ErrorCode::InvalidArgument, "Nonfinite matrix"};
            scale[r] = math::max(scale[r], math::abs(a[c][r]));
        }
        if (scale[r] == 0)
            return Error{ErrorCode::InvalidArgument, "Zero row"};
        for (std::size_t c = 0; c < N; ++c)
            b[c][r] = a[c][r] / scale[r];
    }
    const T d = determinant(b);
    constexpr T eps = std::numeric_limits<T>::epsilon();
    if (math::abs(d) <= T{32} * eps)
        return Error{ErrorCode::InvalidArgument, "Unstable determinant"};
    for (std::size_t c = 0; c < N; ++c)
        for (std::size_t r = 0; r < N; ++r) {
            out[c][r] = (impl::cofactor(b, c, r) / d) / scale[c];
            if (!std::isfinite(out[c][r]))
                return Error{ErrorCode::OutOfRange, "Inverse overflow"};
        }
    const auto check = a * out;
    for (std::size_t c = 0; c < N; ++c)
        for (std::size_t r = 0; r < N; ++r) {
            const T target = r == c ? T{1} : T{0};
            if (!(math::abs(check[c][r] - target) <= T{128} * eps))
                return Error{ErrorCode::OutOfRange, "Inverse residual"};
        }
    return out;
}

template <Real T> constexpr Mat4<T> affine(const Mat3<T>& linear, Vec3<T> offset = {}) noexcept {
    auto m = Mat4<T>::identity();
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c)
            m[c][r] = linear[c][r];
        m[3][r] = offset[r];
    }
    return m;
}

template <Real T> constexpr Vec3<T> transform_direction(const Mat4<T>& m, Vec3<T> v) noexcept {
    const auto u = m * Vec4<T>{v.x, v.y, v.z, T{0}};
    return {u.x, u.y, u.z};
}

template <Real T> constexpr Vec3<T> transform_point(const Mat4<T>& m, Vec3<T> v) noexcept {
    const auto u = m * Vec4<T>{v.x, v.y, v.z, T{1}};
    return {u.x, u.y, u.z};
}

// Rodrigues rotation. A zero axis denotes identity.
template <Real T> inline Mat3<T> axis_angle(Vec3<T> axis, T angle_rad) noexcept {
    const auto u = normalize(axis);
    if (u == Vec3<T>{})
        return Mat3<T>::identity();
    const T c = math::cos(angle_rad), s = math::sin(angle_rad), t = T{1} - c;
    Mat3<T> m{};
    for (std::size_t i = 0; i < 3; ++i) {
        Vec3<T> e{};
        e[i] = T{1};
        m[i] = (e * c + cross(u, e) * s) + u * (t * u[i]);
    }
    return m;
}

template <Real T> inline Mat3<T> euler_pole(T lat_rad, T lon_rad, T angle_rad) noexcept {
    const T h = math::cos(lat_rad);
    return axis_angle(Vec3<T>{h * math::cos(lon_rad), h * math::sin(lon_rad), math::sin(lat_rad)},
                      angle_rad);
}
} // namespace terra::math
