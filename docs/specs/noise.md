# Noise

Internal C++20 API in `terra::noise`. Include `terra/noise/gradient.h` under the module include
directory. Noise and topology are independent modules; neither depends on the other. Nothing in
noise is exported through the M0 C API. This document specifies the 2D and 3D gradient bases;
fractals, warping and flat-map periodic evaluation are added by later M1 batches.

## Gradient API

```cpp
inline constexpr double kMaxGrad2 = 16.0;         // conservative analytic bound, per lattice unit
inline constexpr double kMaxGrad3 = 16.0;         // conservative analytic bound, per lattice unit
inline constexpr double kObservedMaxGrad2 = 3.07; // prototype estimate, informational only
inline constexpr double kObservedMaxGrad3 = 3.66; // prototype estimate, informational only

struct Sample2 {
    double value;
    math::Vec2d grad;
};
struct Sample3 {
    double value;
    math::Vec3d grad;
};
struct Period2 {
    std::int64_t x = 0, y = 0; // lattice cells; 0 disables periodicity on that axis
};

Sample2 gradient2(std::uint64_t key, math::Vec2d p, Period2 period = {}) noexcept;
Sample3 gradient3(std::uint64_t key, math::Vec3d p) noexcept;
```

`value` is in `[-1, 1]` up to arithmetic rounding. `grad` is the analytic derivative with respect
to the input coordinates `p`, in value units per lattice unit. Convert to a physical derivative
only after the lattice-unit scaling defined by the caller. `sample.value` and every `grad`
component are finite for every input satisfying the contract.

The caller must hold an `FpEnvGuard`. Per-sample calls do not install one. Coordinates must be
finite with magnitude at most `2^50`; each 2D period component must be in `[0, 2^40]`. These are
trusted preconditions checked by `TERRA_ASSERT` in Debug builds; Release callers must satisfy
them. No allocation, logging, thread state or global state is used by `gradient2` or `gradient3`.

## 2D algorithm

The lattice index and fractional position are computed from the floored binary64 coordinate:

```text
ix = floor(p.x) as int64, fx = p.x - floor(p.x)
iy = floor(p.y) as int64, fy = p.y - floor(p.y)
```

Corner `c` has offsets `ox = c & 1`, `oy = c >> 1`. On each axis with a nonzero period, only the
integer corner index is wrapped by Euclidean modulo into `[0, P)`. Period zero leaves the corner
index unchanged. The fractional coordinate is never wrapped here; physical flat-map wrapping is
performed by the caller before calling `gradient2`.

Each corner hashes `hash_cell(key, ix + ox, iy + oy)` after wrapping. The high three hash bits
select one of the eight exact integer gradients, in this order:

```text
(1,2) (2,1) (2,-1) (1,-2) (-1,-2) (-2,-1) (-2,1) (-1,2)
```

Interpolation uses the quintic fade `u = fade(fx)`, `w = fade(fy)` and its derivative
`dfade`. With `d[c]` the corner dot products and `g[c]` the selected gradients, the normative
expression order is M1 Appendix B.1:

```text
k1 = d[1] - d[0]
k2 = d[2] - d[0]
k3 = d[0] - d[1] - d[2] + d[3]
value  = d[0] + u*k1 + w*k2 + u*w*k3
grad.a = g[0].a + u*(g[1].a - g[0].a) + w*(g[2].a - g[0].a)
       + u*w*(g[0].a - g[1].a - g[2].a + g[3].a)       // a = x, y
grad.x += dfade(fx) * (k1 + w*k3)
grad.y += dfade(fy) * (k2 + u*k3)
```

Finally `value`, `grad.x` and `grad.y` are each multiplied by `0x1.52cf664144e19p-1`. Do not
replace this with a lerp reformulation or reassociate the sums. Noise is exactly zero at every
lattice point. Tiny rounding may place the value a few ULP outside `[-1, 1]`; the test allowance
is 8 binary64 epsilons. Noise is never clamped.

## 3D algorithm

The same floor split is applied to all three axes, and `gradient3` has no period parameter. Corner
`c` in `0..7` has offsets `ox = c & 1`, `oy = (c >> 1) & 1`, `oz = c >> 2`. Each corner hashes
`hash_cell(key, ix + ox, iy + oy, iz + oz)` independently; hashing prefix optimization is not used
in this batch. The high four hash bits select exactly one of the following 16 entries, including
the four repeats from Appendix B.1:

```text
 0: ( 1, 1, 0)   1: (-1, 1, 0)   2: ( 1,-1, 0)   3: (-1,-1, 0)
 4: ( 1, 0, 1)   5: (-1, 0, 1)   6: ( 1, 0,-1)   7: (-1, 0,-1)
 8: ( 0, 1, 1)   9: ( 0,-1, 1)  10: ( 0, 1,-1)  11: ( 0,-1,-1)
12: ( 1, 1, 0)  13: ( 0,-1, 1)  14: (-1, 1, 0)  15: ( 0,-1,-1)
```

The repetitions make the table non-axis-symmetric even though the mean over all 16 entries is
zero. Under a uniform high-nibble selection the expected nonzero component frequencies are
`x = 10/16`, `y = 12/16`, `z = 10/16`; the bias is disclosed and checked by `table_distribution`,
with visual review deferred to batch 07C. Gradients are exact small integers and are not
normalized. For corner `c`, `d[c] = g[c].x * dx + g[c].y * dy + g[c].z * dz` in that order, with
`dx = fx - ox`, `dy = fy - oy`, `dz = fz - oz`.

The eight coefficients from Appendix B.1 are computed by the same helper for `d` and separately
for each component of `g`:

```text
k0 = e[0]
k1 = e[1] - e[0]
k2 = e[2] - e[0]
k3 = e[4] - e[0]
k4 = e[0] - e[1] - e[2] + e[3]
k5 = e[0] - e[2] - e[4] + e[6]
k6 = e[0] - e[1] - e[4] + e[5]
k7 = -e[0] + e[1] + e[2] - e[3] + e[4] - e[5] - e[6] + e[7]
P(k) = k0 + u*k1 + v*k2 + w*k3 + u*v*k4 + v*w*k5 + w*u*k6 + u*v*w*k7
```

With `u = fade(fx)`, `v = fade(fy)`, `w = fade(fz)`, `value = P(kd)` and each `grad` component is
`P(kx)`, `P(ky)` or `P(kz)`, followed by the derivative corrections below using `kd`:

```text
grad.x += dfade(fx) * (k1 + v*k4 + w*k6 + v*w*k7)
grad.y += dfade(fy) * (k2 + w*k5 + u*k4 + w*u*k7)
grad.z += dfade(fz) * (k3 + u*k6 + v*k5 + u*v*k7)
```

Finally `value`, `grad.x`, `grad.y` and `grad.z` are each multiplied by
`0x1.ee0a2e6d64d75p-1`. Use fixed local 8-element arrays and explicit double operations in this
order; do not replace the polynomial, regroup the sums, or normalize the gradients.

`kMaxGrad2 = kMaxGrad3 = 16.0` are the published conservative analytic Euclidean bounds on `|grad|`
in lattice units (amendment D01). They are for correctness-sensitive callers such as future
culling. The prototype estimates `kObservedMaxGrad2` and `kObservedMaxGrad3` are informational and
are not used by the implementation. The deterministic 1,000,000-sample property corpora in
`tests/noise/gradient2_test.cpp` and `tests/noise/gradient3_test.cpp` record observed extrema. An
independent x86-64 GCC 15.2 Release check measured, for the 2D corpus, value extrema
`-0.99757795494398116` and `0.99611869188496283`, and maximum gradient magnitude
`3.0605409422271692`; for the 3D corpus it measured value extrema
`-0.94453978272263939` and `0.9128127091113325`, and maximum gradient magnitude
`3.0164123524368627`. These are sample observations, not claimed tight extrema.

## Periodicity

`Period2` is independent per axis. For any exact representable input and integral period shift,
wrapping by the period gives bit-identical value and gradients; periods `1` and `2`, X-only,
Y-only, both axes and the maximum period `2^40` are covered by tests. Bit equality is promised
only when the translated input and wrapped coordinates are exactly representable; large arbitrary
translations that already round to different binary64 positions are not promised. 3D gradient
noise is non-toroidal and has no period parameter.

## Determinism and tests

The implementation uses only integer hashing, binary64 arithmetic in the specified order,
`terra::math::floor` and module FP flags (`-fno-fast-math -ffp-contract=off`; MSVC
`/fp:precise`). It uses no platform transcendental function and does not install an FP guard per
sample. Generator version remains `0`; no M0 golden line or C ABI symbol changes.

`tests/noise/gradient2_test.cpp` checks:

- all three Appendix A.1 2D value and gradient bit patterns;
- exact zero at lattice points, positive and negative lattice-boundary continuity and one-sided
  derivatives, including the `2^50` coordinate limit;
- zero period equivalence, independent X/Y periods, periods 1 and 2, the maximum period and exact
  periodic translations;
- a 1,000,000-sample seeded property corpus containing axis, diagonal and repeated quarter-fraction
  patterns, finite outputs, range tolerance and the conservative gradient bound;
- central differences with `h = 1e-5` for ordinary coordinates (`|p| <= 16`), with an explicit
  check that every perturbation is representable and distinct, and adaptive ULP-scaled steps for
  intermediate magnitudes; the `2^50` case checks exact representable fractional positions and
  four direct known-answer bit patterns rather than demanding `1e-6` derivative accuracy from a
  `0.25` spacing.

`tests/noise/gradient3_test.cpp` checks:

- all three Appendix A.1 3D value and gradient bit patterns;
- exact zero at lattice points, positive and negative lattice-boundary continuity and one-sided
  derivatives on each axis, including the `2^50` coordinate limit;
- a 1,000,000-sample seeded property corpus containing face, edge, diagonal and repeated
  quarter-fraction patterns, finite outputs, range tolerance and the conservative gradient bound;
- the 16-entry table selection distribution over 1,000,000 fixed cells, including the sampled
  nonzero-axis rates and near-zero component means that disclose the table's axis bias;
- central differences with `h = 1e-5` for ordinary coordinates (`|p| <= 16`) on all three axes,
  adaptive ULP-scaled steps for six intermediate points, and exact representable `2^50` positions
  with four direct known-answer bit patterns; every perturbation is checked to be representable
  and distinct.

Normal golden entries `noise.gradient2`, `noise.gradient3` and `noise.periodic2` record 4,096
samples each through `GoldenRecorder`, including inputs, period where applicable, value and all
gradient components. Each corpus has 16 explicit boundary cases followed by 4,080 positions drawn
from Xoshiro256**; `noise.gradient2` and `noise.periodic2` use seed `0x6732616469656e74`, while
`noise.gradient3` uses seed `0x6733616469656e74`, all in cells `[-4096, 4096)` using the derived
key `derive_key(42, "test.noise.golden")`. `noise.periodic2` cycles through 10 period patterns
including X-only, Y-only, both axes, `1`, `2` and `2^40`. Their hashes and changelog entries are
generated by `tools/golden.py update` only after the known-answer and property tests pass. The
normal entries also appear in the nightly output; long nightly noise sweeps are added with the
later probe/nightly batch.
