#include "golden.h"
#include "terra/core/fp_env.h"
#include "terra/core/math/aabb.h"
#include "terra/core/math/quat.h"
#include "terra/core/rng.h"

namespace terra::test {
namespace {
template <math::Real T> void record_algebra(GoldenRecorder& g) {
    using namespace terra::math;
    Xoshiro256ss rng(707);
    auto sample = [&]() { return static_cast<T>(uniform_f64(rng) * 2.0 - 1.0); };
    auto put = [&](T x) {
        if constexpr (std::same_as<T, float>)
            g.add_f32(x);
        else
            g.add_f64(x);
    };
    auto vec = [&]<std::size_t N>(Vec<T, N> v) {
        for (std::size_t k = 0; k < N; ++k)
            put(v[k]);
    };
    auto matrix = [&]<std::size_t N>(const Mat<T, N>& m) {
        for (std::size_t c = 0; c < N; ++c)
            vec(m[c]);
        put(determinant(m));
        const auto inv = inverse(m);
        g.add_u64(inv.has_value() ? 1U : 0U);
        if (inv)
            for (std::size_t c = 0; c < N; ++c)
                vec(inv.value()[c]);
    };
    for (unsigned i = 0; i < 32768; ++i) {
        // List initialization sequences each draw from left to right.
        const Vec3<T> a{sample(), sample(), sample()};
        const Vec3<T> b{sample(), sample(), sample()};
        const T angle = sample() * T{3};
        const T t = static_cast<T>(uniform_f64(rng));
        put(dot(a, b));
        put(length_sq(a));
        put(length(a));
        put(distance(a, b));
        vec(cross(a, b));
        vec(normalize(a));
        vec(math::lerp(a, b, t));
        vec(math::clamp(b, -math::abs(a), math::abs(a)));
        vec(math::floor(a));
        const auto m = axis_angle(a, angle) * transpose(euler_pole(b.x, b.y, b.z));
        matrix(m);
        auto h = affine(m, b);
        vec(transform_point(h, a));
        vec(transform_direction(h, b));
        h[0].w = t / T{8};
        matrix(h * transpose(h));
        const auto q = quat_axis_angle(a, angle);
        const auto p = from_mat3(m);
        vec((q * conjugate(p)).components());
        vec(to_mat3(q) * b);
        vec(nlerp(q, p, t).components());
        vec(rotate(slerp(q, p, t), b));
        const Ray3<T> ray{a, b};
        const Aabb3<T> box{math::min(a, b), math::max(a, b)};
        g.add_u64(box.contains(ray.at(t)) ? 1U : 0U);
        const auto delta = static_cast<std::int64_t>(rng.next_u64() >> 32);
        const auto local = lattice_to_local({INT64_MAX - delta, INT64_MIN + delta, delta},
                                            {INT64_MAX, INT64_MIN, 0});
        g.add_f32(local.x);
        g.add_f32(local.y);
        g.add_f32(local.z);
    }
}
} // namespace
std::string algebra_sweep() {
    const FpEnvGuard guard;
    GoldenRecorder g("algebra.operations");
    record_algebra<float>(g);
    record_algebra<double>(g);
    return g.finish("32768 records per precision, seed 707");
}
} // namespace terra::test
