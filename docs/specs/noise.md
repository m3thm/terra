# Noise

Internal C++20 API in `terra::noise`. Include `terra/noise/gradient.h` under the module include
directory. Noise and topology are independent modules; neither depends on the other. Nothing in
noise is exported through the M0 C API. This document specifies the 2D and 3D gradient bases and
prepared 3D fBm, ridged and domain-warped fractals; 2D prepared/periodic fractals and flat-map
periodic evaluation are added by later M1 batches.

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

## Prepared 3D fBm and ridged fractals

Include `terra/noise/fractal.h`. The 3D fractal API is:

```cpp
inline constexpr int kMaxOctaves = 24;
inline constexpr double kRidgedMean3 = 0x1.49374bc6a7efap-1;

struct FractalParams {
    double wavelength_m; // longest octave wavelength, in metres
    std::int32_t octaves; // [1, 24]
    double gain;          // (0, 1]
};

Result<void> validate(const FractalParams& params) noexcept;

class PreparedFractal3 {
  public:
    // Caller must hold an FpEnvGuard. Each coordinate must be finite and within
    // the max_abs_position_m declared to prepare3(). Invalid positions abort.
    Sample3 fbm(math::Vec3d pos_m) const noexcept;
    Sample3 ridged(math::Vec3d pos_m) const noexcept;
    double fbm_grad_bound_per_m() const noexcept;
    double ridged_grad_bound_per_m() const noexcept;
};

Result<PreparedFractal3> prepare3(std::uint64_t key, const FractalParams& params,
                                  double min_wavelength_m,
                                  double max_abs_position_m) noexcept;

// Trusted convenience wrappers. Caller must hold an FpEnvGuard. Invalid
// parameters, cutoffs or positions abort in Release as well as Debug.
Sample3 fbm3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
             double min_wavelength_m) noexcept;
Sample3 ridged3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
                double min_wavelength_m) noexcept;
```

`PreparedFractal3` owns 24 fixed octave records inline: derived key, offsets, wavelength, amplitude
and band weight. Fields are private and construction is only through `prepare3`; the object is
trivially copyable, does not allocate on the heap and has no dependency on topology. `prepare3`
is intended to run once per batch; batch callers keep the prepared result and call `fbm` or
`ridged` per sample. The free functions are trusted wrappers that prepare for the supplied
position and are not the hot-loop interface. All entry points require the caller to hold one
`FpEnvGuard` for the batch.

### Validation and bounds

`validate` checks that `wavelength_m` is finite and positive, `octaves` is in `[1, 24]`, and
`gain` is finite and in `(0, 1]`. It computes total amplitude `A` in ascending octave order and
walks every configured octave using only repeated multiplication: wavelength by `0.5` and
amplitude by `gain`. Every configured wavelength must remain finite and positive with a finite
positive reciprocal. The conservative unweighted gradient bound must be finite for fBm and,
after multiplication by 4, for ridged. Validation covers every configured octave regardless of
band fade, so changing a cutoff cannot turn an invalid parameter set into a valid one.

`prepare3` additionally requires finite non-negative `min_wavelength_m` and
`max_abs_position_m`, checks the band-weighted gradient bound for finiteness, and requires

```text
max_abs_position_m / smallest_configured_wavelength <= 2^50 - 2
```

where the smallest configured wavelength is the last octave's wavelength even if the cutoff
removes that octave. The margin keeps `pos / lambda + offset` inside the gradient input range.
All invalid arguments, cutoffs, position bounds or overflowing bounds return an `Error` with
code `ErrorCode::InvalidArgument` and a non-empty message. The trusted `fbm3` and `ridged3`
wrappers compute `max_abs_position_m` from the three coordinate magnitudes, call `prepare3`, and
abort explicitly if preparation fails. The prepared `fbm` and `ridged` methods check on every
entry that each coordinate is finite and has magnitude at most the declared bound, aborting on
violation in both Debug and Release. A successful prepared call returns finite values under the
documented input contract.

Let `a` be octave amplitude, `w` its band weight, `lambda` its wavelength and `A` total
amplitude. The gradient bounds are conservative:

```text
fbm_bound_per_m    = (1 / A) * sum over octaves of a * w * kMaxGrad3 / lambda
ridged_bound_per_m = 4 * fbm_bound_per_m
```

The factor 4 for ridged is conservative (the usual bound for `1 - |n|` squared is 2). Inactive
octaves contribute zero weight. Both bounds are exposed by the prepared accessors and are
monotone non-increasing as the cutoff rises. Value output is in `[-1, 1]` for fBm and `[0, 1]`
for ridged up to arithmetic rounding; output is never clamped.

### Evaluation order

`A` is summed once in ascending octave order: start with `total = 0`, `a = 1`, then for each
configured octave add `a` to `total` and multiply `a` by `gain`. For octave index `o` (zero
based), the octave key is `derive_key(key, "octave", static_cast<std::uint64_t>(o))`. Its offsets
on axes `x`, `y`, `z` are `u64_to_unit_f64(rand_u64(octave_key, 0))`, `rand_u64(octave_key, 1)`
and `rand_u64(octave_key, 2)` in that order. Wavelength and amplitude start at `wavelength_m`
and `1.0` and are updated for the next octave by `wavelength *= 0.5` and `amplitude *= gain`.

With `min_wavelength_m == 0` the weight is `1`. Otherwise, avoiding overflow while preserving
the monotone clamp `clamp(lambda / min_wavelength_m - 1, 0, 1)`:

```text
if lambda <= min_wavelength_m: w = 0
else:
    ratio = lambda / min_wavelength_m
    w = (ratio >= 2) ? 1 : ratio - 1
```

For each active octave (`w > 0`), the noise coordinate is constructed exactly as
`q = pos / lambda + offset` and evaluated with `n = gradient3(octave_key, q)`. The fBm update is:

```text
c = a * w
value += c * n.value
grad  += (c / lambda) * n.grad
```

Inactive fBm octaves contribute nothing, so the loop may stop at the first zero weight. For
ridged, let `q = 1 - |n.value|` and `sign = 1` if `n.value > 0`, `-1` if `n.value < 0`, and `0`
when `n.value` is exactly zero. The exact-zero sign convention gives a symmetric zero derivative
at the cusp. The ridged update is:

```text
value += a * (w * (q * q) + (1 - w) * kRidgedMean3)
grad  += (a * w * (-2 * q * sign) / lambda) * n.grad
```

An inactive ridged octave adds `a * kRidgedMean3` to the value and nothing to the gradient; its
mean contribution is retained in the total `A` normalization. After all octaves:

```text
value /= total
grad.x /= total
grad.y /= total
grad.z /= total
```

Each component is divided separately, after the octave loop. The gradient is returned per
physical metre because the octave derivative is divided by that octave's wavelength in metres.
No octave setup substitutes multiplication by a reciprocal for division in the evaluation path.

## Prepared 3D domain warp

Include `terra/noise/fractal.h` for the 3D warp API:

```cpp
struct WarpParams {
    FractalParams field; // parameters of the three warp component fields W_0, W_1, W_2
    double strength_m;   // finite and >= 0
};

Result<void> validate(const WarpParams& warp) noexcept;

class PreparedWarp3 {
  public:
    // Caller must hold an FpEnvGuard. Each input coordinate must be finite and within
    // the max_abs_position_m declared to prepare_warp3(). Invalid positions abort.
    Sample3 warped(math::Vec3d pos_m) const noexcept;
    double warped_grad_bound_per_m() const noexcept;
};

Result<PreparedWarp3> prepare_warp3(std::uint64_t key, const FractalParams& base_params,
                                    const WarpParams& warp, double min_wavelength_m,
                                    double max_abs_position_m) noexcept;

// Trusted convenience wrapper. Caller must hold an FpEnvGuard. Invalid
// parameters, positions, cutoffs or bounds abort in Release as well as Debug.
Sample3 warped3(std::uint64_t key, const FractalParams& base_params, const WarpParams& warp,
                math::Vec3d pos_m, double min_wavelength_m) noexcept;
```

`PreparedWarp3` owns one prepared base field and three prepared component fields inline, plus
`strength_m`, the declared input position bound and the conservative warped gradient bound. The
base field uses `key` and `base_params`; component `a` in `0..2` is the ordinary fBm with
`FractalParams` `warp.field` and key `derive_key(key, "warp", static_cast<std::uint64_t>(a))`.
The object is trivially copyable, does not allocate on the heap and has no dependency on
topology. Fields are private and construction is only through `prepare_warp3`.

### Validation and bounds

`validate(WarpParams)` checks `validate(warp.field)` and requires finite `strength_m >= 0`.
Negative strength (other than `-0.0`, which is accepted as zero) is rejected to keep strength a
physical magnitude; NaN and infinities are rejected. Every configured octave of every field is
validated regardless of band fade, as for `PreparedFractal3`.

`prepare_warp3` also requires finite non-negative `min_wavelength_m` and `max_abs_position_m`.
It computes the conservative base-field position bound

```text
base_position_bound = max_abs_position_m + strength_m
```

left to right and rejects if the result is not finite. The base field is prepared with this
combined bound because the warped base coordinate `q` can be displaced by up to `strength_m`.
Each warp component field is prepared with the supplied `max_abs_position_m`, because the
components are evaluated at the original position `p`. Preparation fails with
`ErrorCode::InvalidArgument` and a non-empty message for any invalid parameter, cutoff, bound,
coordinate-ratio limit overflow, non-finite intermediate or overflowing conservative bound.

The conservative warped gradient bound uses the warp Jacobian estimate from amendment D01:

```text
axis_bound = max over a in 0..2 of W_a.fbm_grad_bound_per_m()
warped_grad_bound_per_m = base.fbm_grad_bound_per_m()
                          * (1 + |strength_m| * sqrt(3) * axis_bound)
```

The factor is evaluated in that order with each intermediate checked for finiteness, using
`terra::math::sqrt(3.0)` during preparation under the batch's `FpEnvGuard`. The bound is exposed
by `PreparedWarp3::warped_grad_bound_per_m()`. It is conservative: the operator norm of the
warp Jacobian obeys `||I + strength * DW|| <= 1 + |strength| * sqrt(3) * max_a ||grad W_a||`,
and each `||grad W_a||` is bounded by the prepared component fBm bound. The bound does not prove
that the warp is injective.

### Evaluation order and folding

The value is `f(q)` where `f` is the prepared ordinary fBm base field and

```text
q.x = p.x + strength_m * W_0(p).value
q.y = p.y + strength_m * W_1(p).value
q.z = p.z + strength_m * W_2(p).value
```

using the original `p` for every component and the grouping `p_a + (strength_m * W_a.value)`.
If `strength_m == 0.0` (including `-0.0`), `warped` immediately returns `base.fbm(p)` with no warp
work, so zero strength is bit-identical to the prepared base fBm result.

Otherwise the three component fields are evaluated at `p` in ascending axis order `a = 0, 1, 2`.
Then the base field is evaluated at `q`, and `out.value` is that base value. The original base
gradient is saved before applying the chain rule to every output component:

```text
correction = (base.grad.x * W_0.grad + base.grad.y * W_1.grad)
             + base.grad.z * W_2.grad
out.grad.x = base.grad.x + strength_m * correction.x
out.grad.y = base.grad.y + strength_m * correction.y
out.grad.z = base.grad.z + strength_m * correction.z
```

Each vector scale and addition is componentwise in `x`, `y`, `z` order; the three terms are
summed left to right in ascending `a`, with no in-place reuse of a modified gradient. The result
is one warp level only; component fields are fBm, never ridged, and the base field is fBm.
Strength is in metres, so `q` is in metres and the returned gradient is per metre through the
chain rule.

Folding is allowed. When `strength_m * sqrt(3) * max_a |grad W_a|` reaches or exceeds 1 the
mapping can cease to be locally injective, and even below the conservative bound the actual
warp may fold space. Values and gradients are never clamped or repaired; callers should disclose
the folding possibility and choose parameters accordingly. `warped` checks on every entry that
the input coordinates are finite and have magnitude at most the declared
`max_abs_position_m`, aborting on violation in both Debug and Release. All entry points require
the caller to hold one `FpEnvGuard` for the batch.

## Determinism and tests

The implementation uses only integer hashing, binary64 arithmetic in the specified order,
`terra::math::floor`, `terra::math::sqrt(3.0)` during warp preparation and module FP flags
(`-fno-fast-math -ffp-contract=off`; MSVC `/fp:precise`). It uses no platform transcendental
function and does not install an FP guard per sample. Generator version remains `0`; no M0
golden line or C ABI symbol changes.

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

`tests/noise/fractal3_test.cpp` checks:

- all four Appendix A.2 value bit patterns (fBm and ridged, cutoffs 0 and 100000 m), the
  specified fBm gradient at cutoff 0, range tolerances and conservative bounds; prepared and
  trusted wrapper results are bit-identical;
- one-octave fBm and ridged outputs are bit-identical to offset/scaled `gradient3` with the
  derivative converted to per metre;
- zero cutoff equals a cutoff below every octave; weight endpoints and continuity at exact
  `lambda` and `lambda/2` cutoffs including adjacent representable doubles, checked against
  independent expected contributions and total `A`; monotone bounds; all-skipped fBm gives zero
  value and derivative, while all-skipped ridged gives `kRidgedMean3` within rounding and zero
  derivative;
- a constructed ridged cusp where the octave coordinate is exactly `(1, 1, 1)` and
  `gradient3` returns exactly zero: value `1`, zero gradient, and bounded continuous values on
  both sides;
- ridged mean stability within `0.01` for cutoffs `0`, `250`, `500` and `1000` m across a fixed
  corpus of four derived keys and 2,048 Xoshiro256** positions per key, with spread at most
  `0.01`, plus finite range and bound checks;
- central differences in physical units with `h = 1e-5` of the shortest evaluated wavelength,
  explicit distinct-perturbation checks, derivatives scaled by that shortest wavelength, and
  absolute plus relative tolerances, for fBm and for ridged positions selected away from cusps;
- invalid NaN/infinite/zero/negative wavelengths, octave limits, gain limits, sampler cutoffs,
  position bounds, conservative-bound overflows, wavelength underflow and reciprocal overflow,
  the exact coordinate-ratio limit and one representable step above it, plus valid exact edges;
- `noise/fractal/no_alloc` in `terra_memory_probe` installs a counting allocator and verifies
  zero allocation calls during validation, preparation and sampling of prepared fBm, ridged and
  domain warp; fixed inline storage is additionally guarded by trivially-copyable and size
  assertions in the unit tests.

`tests/noise/warp3_test.cpp` checks:

- zero and negative-zero strength return bit-identical prepared base fBm values and gradients at
  ordinary and boundary positions, including bit-identical results through `warped3`;
- a manual chain reference that independently prepares the base field with bound
  `max_abs_position_m + strength_m` and the three `derive_key(key, "warp", a)` component fields,
  forms `q` with the documented grouping, and compares `PreparedWarp3::warped` and `warped3`
  bit-for-bit against `(base.grad.x * W_0.grad + base.grad.y * W_1.grad) + base.grad.z *
  W_2.grad`; the conservative warped bound is checked against its documented formula;
- central finite differences in physical metres for the warped value with modest strengths,
  explicit distinct-perturbation checks, and analytic gradients bounded by the exposed
  conservative warped bound;
- band-limited cases that remove all warp octaves (warp equals base fBm) and remove all base
  octaves (zero value and gradient), plus partial warp cutoffs against independent expected
  fields;
- modest and very large finite strengths, including folding cases, where values and gradients
  remain finite, within conservative bounds and unclamped;
- `validate(WarpParams)` and `prepare_warp3` rejection with `InvalidArgument` and non-empty
  messages for invalid base or warp fields, invalid strengths, cutoffs and input bounds,
  combined base-bound overflow, coordinate-ratio overflow for base and warp fields, and
  non-finite conservative gradient intermediates; valid exact boundary cases are included;
- `noise/warp/precondition` verifies prepared-method position validation aborts as specified,
  and fixed inline warp storage is guarded by trivially-copyable and size assertions.

Normal golden entries `noise.gradient2`, `noise.gradient3`, `noise.periodic2`, `noise.fbm`,
`noise.ridged` and `noise.warp` record 4,096 samples each through `GoldenRecorder`, including
inputs, cutoff or period where applicable, value and all gradient components. Each corpus has 16
explicit boundary cases followed by 4,080 positions drawn from Xoshiro256**;
`noise.gradient2` and `noise.periodic2` use seed `0x6732616469656e74`, while `noise.gradient3`,
`noise.fbm`, `noise.ridged` and `noise.warp` use seed `0x6733616469656e74`, all in cells
`[-4096, 4096)` using the derived key `derive_key(42, "test.noise.golden")`. `noise.periodic2`
cycles through 10 period patterns including X-only, Y-only, both axes, `1`, `2` and `2^40`.
`noise.fbm` and `noise.ridged` use fixed `FractalParams{64.0, 6, 0.5}` and cycle cutoffs
`{0, 24, 64}` m by sample index; their streams record the key, each sample's cutoff, position,
value and all three gradient components. `noise.warp` uses base
`FractalParams{96.0, 5, 0.5}`, warp field `FractalParams{64.0, 4, 0.5}`, strength `24.0` m and
cycles cutoffs `{0, 24, 48}` m by sample index; its stream records the key, each sample's cutoff,
position, value and all three gradient components. `noise.fbm2`, `noise.ridged2` and
`noise.warp2` are reserved for later 2D coverage so these 3D hashes remain unchanged. Their
hashes and changelog entries are generated by `tools/golden.py update` only after the
known-answer and property tests pass. The six normal noise entries also appear in the nightly
output; long nightly noise sweeps are added with the later probe/nightly batch.
