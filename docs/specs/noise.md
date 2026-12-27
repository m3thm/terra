# Noise

Internal C++20 API in `terra::noise`. Include `terra/noise/gradient.h` under the module include
directory. Noise and topology are independent modules; neither depends on the other. Nothing in
noise is exported through the M0 C API. This batch specifies the 2D gradient basis; 3D gradient,
fractals, warping and flat-map periodic evaluation are added by later M1 batches.

## 2D gradient API

```cpp
inline constexpr double kMaxGrad2 = 16.0;         // conservative analytic bound, per lattice unit
inline constexpr double kObservedMaxGrad2 = 3.07; // prototype estimate, informational only

struct Sample2 {
    double value;
    math::Vec2d grad;
};
struct Period2 {
    std::int64_t x = 0, y = 0; // lattice cells; 0 disables periodicity on that axis
};

Sample2 gradient2(std::uint64_t key, math::Vec2d p, Period2 period = {}) noexcept;
