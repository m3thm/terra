#pragma once
#include "terra/core/math/vec.h"

namespace terra::math {
// Closed intervals. A reversed interval on any axis is empty.
template <Real T> struct Aabb3 {
    Vec3<T> lo{}, hi{};
    constexpr bool empty() const noexcept {
        return lo.x > hi.x || lo.y > hi.y || lo.z > hi.z;
    }
    constexpr bool contains(Vec3<T> p) const noexcept {
        for (std::size_t i = 0; i < 3; ++i)
            if (!(lo[i] <= p[i] && p[i] <= hi[i]))
                return false;
        return true;
    }
    constexpr bool overlaps(const Aabb3& b) const noexcept {
        if (empty() || b.empty())
            return false;
        for (std::size_t i = 0; i < 3; ++i)
            if (hi[i] < b.lo[i] || b.hi[i] < lo[i])
                return false;
        return true;
    }
};

template <Real T> struct Ray3 {
    Vec3<T> origin{}, direction{};
    constexpr Vec3<T> at(T t) const noexcept {
        return origin + t * direction;
    }
};

using Aabb3f = Aabb3<float>;
using Aabb3d = Aabb3<double>;
using Ray3f = Ray3<float>;
using Ray3d = Ray3<double>;
static_assert(impl::packed<Aabb3f, float, 6> && impl::packed<Aabb3d, double, 6>);
static_assert(impl::packed<Ray3f, float, 6> && impl::packed<Ray3d, double, 6>);
} // namespace terra::math
