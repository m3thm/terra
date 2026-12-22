#include "properties.h"
#include "terra/core/fp_env.h"
#include "terra/core/math/aabb.h"
#include "terra/core/math/quat.h"
#include <limits>

namespace {
using namespace terra::math;
namespace math = terra::math;
using terra::FpEnvGuard;
static_assert(cross(Vec3i{1, 0, 0}, Vec3i{0, 1, 0}) == Vec3i{0, 0, 1});
static_assert(dot(Vec2l{2, 3}, Vec2l{4, 5}) == 23);
static_assert(determinant(Mat4d::identity()) == 1);
static_assert(lattice_to_local({INT64_MAX, INT64_MIN, 7}, {INT64_MAX - 1, INT64_MIN + 1, 7}) ==
              Vec3f{1, -1, 0});

template <Real T> void vectors() {
    using V = Vec3<T>;
    const V x{1, 0, 0}, zero{};
    REQUIRE((normalize(zero) == zero));
    REQUIRE((normalize_or(zero, x) == x));
    REQUIRE((normalize(x * std::numeric_limits<T>::denorm_min()) == x));
    REQUIRE((normalize(x * std::numeric_limits<T>::max()) == x));
    REQUIRE_BITS_EQ(distance(zero, (V{3, 4, 0})), T{5});
    const Vec2<T> v{-T{1} / T{2}, T{3}};
    REQUIRE((math::floor(v) == Vec2<T>{-1, 3}));
    REQUIRE((math::abs(v) == Vec2<T>{T{1} / T{2}, 3}));
    REQUIRE((math::clamp(v, Vec2<T>{}, Vec2<T>{1, 1}) == Vec2<T>{0, 1}));
    REQUIRE((math::lerp(zero, x, T{1}) == x));
    REQUIRE((v * v / v == v));
    const T big = static_cast<T>(0x1p60);
    const V a{big, -big, 1}, ones{1, 1, 1};
    REQUIRE_BITS_EQ(dot(a, ones), T{1});
    REQUIRE_BITS_EQ(length_sq(a), dot(a, a));
    Mat3<T> m{}, n{};
    m[0].x = big;
    m[1].x = -big;
    m[2].x = 1;
    n[0] = ones;
    REQUIRE_BITS_EQ((m * n)[0].x, T{1});
    Mat4<T> h{}, k{};
    h[0].x = big;
    h[1].x = 1;
    h[2].x = -big;
    h[3].x = 2;
    k[0] = {1, 1, 1, 1};
    REQUIRE_BITS_EQ((h * k)[0].x, T{2});
    REQUIRE_BITS_EQ(dot(transpose(h)[0], k[0]), T{2});
    const Aabb3<T> box{zero, ones}, empty{ones, zero};
    REQUIRE(box.contains(ones));
    REQUIRE((box.overlaps(Aabb3<T>{ones, ones})));
    REQUIRE_FALSE(empty.overlaps(box));
    REQUIRE((Ray3<T>{x, ones}.at(T{2}) == V{3, 2, 2}));
}
TEST_CASE("core/algebra/vectors", "[unit]") {
    const FpEnvGuard guard;
    vectors<float>();
    vectors<double>();
    REQUIRE((math::abs(Vec4i{-2, 1, 0, -3}) == Vec4i{2, 1, 0, 3}));
    REQUIRE((math::min(Vec2l{-3, 4}, Vec2l{1, 2}) == Vec2l{-3, 2}));
}
TEST_CASE("core/algebra/lattice", "[unit]") {
    const FpEnvGuard guard;
    constexpr std::int64_t p = INT64_C(1) << 60;
    REQUIRE((lattice_to_local({p + 3, -p - 5, p}, {p, -p, p}) == Vec3f{3, -5, 0}));
    REQUIRE((lattice_to_local({INT64_MAX, INT64_MIN, 0}, {INT64_MIN, INT64_MAX, 0}) ==
             Vec3f{0x1p64f, -0x1p64f, 0}));
    REQUIRE((lattice_to_local({16777217, 16777219, -16777219}, {}) ==
             Vec3f{16777216.0f, 16777220.0f, -16777220.0f}));
}
template <Real T, std::size_t N> bool close_identity(const Mat<T, N>& m) {
    const auto id = Mat<T, N>::identity();
    for (std::size_t c = 0; c < N; ++c)
        if (!(distance(m[c], id[c]) <= T{64} * std::numeric_limits<T>::epsilon()))
            return false;
    return true;
}
template <Real T> void matrices() {
    using M = Mat3<T>;
    using H = Mat4<T>;
    using V = Vec3<T>;
    auto m = M::identity();
    m[0] = {2, 1, 0};
    m[1] = {3, 2, 0};
    m[2] = {1, 0, 4};
    REQUIRE_BITS_EQ(determinant(m), T{4});
    const auto inv = inverse(m);
    REQUIRE(inv.has_value());
    REQUIRE(close_identity(m * inv.value()));
    REQUIRE(close_identity(inv.value() * m));
    const auto h = affine(m, V{4, 5, 6});
    REQUIRE((transform_point(h, V{1, 0, 0}) == V{6, 6, 6}));
    REQUIRE((transform_direction(h, V{1, 0, 0}) == m[0]));
    const auto large = affine(M::identity(), V{6371000, -6371000, 6371000});
    const auto back = inverse(large);
    REQUIRE(back.has_value());
    REQUIRE(close_identity(large * back.value()));
    auto general = H::identity();
    general[0].w = 2;
    general[3].x = 3;
    REQUIRE_BITS_EQ(determinant(general), T{-5});
    const auto gi = inverse(general);
    REQUIRE(gi.has_value());
    REQUIRE(close_identity(general * gi.value()));
    general[2] = general[1];
    REQUIRE_FALSE(inverse(general).has_value());
    m[2] = m[1];
    REQUIRE_FALSE(inverse(m).has_value());
    m = M::identity();
    m[0].x = std::numeric_limits<T>::min();
    REQUIRE(inverse(m).has_value());
    m[0].x = std::numeric_limits<T>::infinity();
    REQUIRE_FALSE(inverse(m).has_value());
    m = M::identity();
    m[1] = {1, T{1} + std::numeric_limits<T>::epsilon(), 0};
    m[0].y = T{1};
    REQUIRE_FALSE(inverse(m).has_value());
}
TEST_CASE("core/algebra/inverse", "[unit]") {
    const FpEnvGuard guard;
    matrices<float>();
    matrices<double>();
}
template <Real T> void rotations() {
    using V = Vec3<T>;
    using Q = Quat<T>;
    const T tol = T{32} * std::numeric_limits<T>::epsilon();
    const T half_pi = static_cast<T>(0x1.921fb54442d18p+0);
    const V x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
    const auto q = quat_axis_angle(z, half_pi);
    REQUIRE((axis_angle(V{}, half_pi) == Mat3<T>::identity()));
    REQUIRE((normalize(Q{0, 0, 0, 0}) == Q{}));
    REQUIRE(distance(euler_pole(half_pi, T{0}, half_pi) * x, y) <= tol);
    REQUIRE(distance(euler_pole(T{0}, half_pi, half_pi) * z, x) <= tol);
    REQUIRE(distance(rotate(q, x), y) <= tol);
    REQUIRE(distance(rotate(conjugate(q), y), x) <= tol);
    REQUIRE(distance(rotate(q * quat_axis_angle(x, half_pi), y), z) <= tol);
    const Q opposite{-q.x, -q.y, -q.z, -q.w};
    const T half = T{1} / T{2};
    REQUIRE(distance(rotate(nlerp(q, opposite, half), x), y) <= tol);
    REQUIRE(distance(rotate(slerp(q, opposite, half), x), y) <= tol);
    REQUIRE(distance(rotate(slerp(Q{}, Q{0, 0, 1, 0}, half), x), y) <= tol);
    REQUIRE(distance(rotate(slerp(Q{}, q, T{0}), x), x) <= tol);
    REQUIRE(distance(rotate(slerp(Q{}, q, T{1}), x), y) <= tol);
    for (const V axis : {x, y, z}) {
        const auto r = axis_angle(axis, half_pi * T{2});
        REQUIRE(close_identity(to_mat3(from_mat3(r)) * transpose(r)));
    }
}
TEST_CASE("core/algebra/rotations", "[unit]") {
    const FpEnvGuard guard;
    rotations<float>();
    rotations<double>();
}
template <Real T> void properties() {
    terra::test::TestInputs seeds(701);
    terra::test::for_all(
        1024, [&]() { return seeds.next_u64(); },
        [](std::uint64_t seed) {
            terra::test::TestInputs rng(seed);
            auto draw = [&]() { return static_cast<T>(terra::uniform_f64(rng) * 2.0 - 1.0); };
            const Vec3<T> a{draw(), draw(), draw()}, b{draw(), draw(), draw()};
            const T angle = draw() * T{4}, tol = T{64} * std::numeric_limits<T>::epsilon();
            const auto r = axis_angle(a, angle);
            const auto q = quat_axis_angle(a, angle);
            const auto h = affine(r, b);
            const auto inv = inverse(h);
            auto dense = Mat4<T>::identity();
            for (std::size_t c = 0; c < 4; ++c)
                for (std::size_t j = 0; j < 4; ++j)
                    dense[c][j] += draw() / T{8};
            const auto di = inverse(dense);
            return inv.has_value() && di.has_value() && close_identity(dense * di.value()) &&
                   close_identity(di.value() * dense) && close_identity(transpose(r) * r) &&
                   math::abs(dot(cross(a, b), a)) <= tol &&
                   math::abs(determinant(r) - T{1}) <= tol &&
                   distance(r * b, rotate(q, b)) <= tol &&
                   distance(r * b, rotate(from_mat3(r), b)) <= tol &&
                   distance(transform_point(inv.value(), transform_point(h, a)), a) <= tol;
        });
}
TEST_CASE("core/algebra/properties", "[unit]") {
    const FpEnvGuard guard;
    properties<float>();
    properties<double>();
}
} // namespace
