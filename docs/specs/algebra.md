# Deterministic linear algebra

Internal C++20 API in `terra::math`. Include `terra/core/math/vec.h`, `mat.h`, `quat.h` or
`aabb.h` under the same directory. Use Terra target flags and enter the F1 FP environment
at the computing boundary. Intermediate expressions stay in the component type except
where an F6 scalar helper specifies otherwise. The standalone package exposes `Terra::core`
and `Terra::fp`; link `Terra::fp` privately to every arithmetic target.

## Storage and domain

- Vec2/3/4 suffixes f, d, i, l select binary32, binary64, signed 32 and signed 64 bits.
  Mat3/4, Quat, Aabb3 and Ray3 accept float or double. Indexing requires in-range indices.
  All aliases have standard layout, trivial copying, scalar alignment and no padding.
  Serialize individual fields in order with canonical writers. Never hash object storage.
- Use finite inputs and representable intermediates. Signed arithmetic must fit, including
  negation and integer abs. Division requires nonzero divisors and a representable quotient.
  Use ordered bounds for clamp. NaN and infinity are outside the geometry contract.
- Use double for continuous world coordinates, integer lattice units for sample identity
  and float for local offsets. lattice_to_local handles the entire signed 64-bit input domain.
  It rounds the exact signed difference to nearest binary32, ties to even. All offsets
  through magnitude 2^24 are exact. Scale to meters separately.
- Vector addition, subtraction, multiplication and division are component-wise. Dot starts with the first product and adds each
  remaining product in x,y,z,w order. length_sq uses dot directly and can overflow.
  length and normalization divide by maximum absolute component before squaring.
  Zero normalizes to zero, normalize_or returns its fallback unchanged. Cross uses right-hand order.
  Real min, max, clamp, abs, floor and lerp follow F6. Keep interpolation weights in [0,1].

## Transforms

Mat stores columns. m[c][r] selects column c, row r. Products reduce in increasing inner
index starting at zero with no extra addition. A*B acts on column vectors with B first.
Default matrices are zero. Use identity() explicitly. Mat3 acts directly on Vec3.
For affine Mat4 the last row is (0,0,0,1). transform_point and transform_direction
use w=1 and w=0 respectively. Neither performs perspective division.

Determinants use signed first-row cofactor expansion in source order with no scaling.
Use inverse directly for large or small scales. It returns Result, scaling each row
by its largest magnitude before computing the adjugate. Nonfinite entries, zero rows
and normalized determinant magnitude at most 32 machine epsilons give InvalidArgument.
Nonfinite results or a maximum absolute entry of A*inverse(A)-I above 128 epsilons
give OutOfRange. For affine Mat4 these tests apply to the linear block, with separate
finite checks on translation and its inverse. This conservative filter can reject
invertible matrices. It gives no general condition-number guarantee.

Positive rotations follow the right-hand rule in radians. Planet +X is (0,0), +Y is
90 degrees east and +Z is north. euler_pole takes latitude, longitude and rotation.
A zero axis yields identity. Quat is (x,y,z,w), identity by default and on zero normalization.
Hamilton products apply the right operand first. Normalize accumulated products before
rotate or to_mat3. from_mat3 requires an orthonormal proper rotation without scale or shear.
Compare actions on vectors because q and -q encode the same rotation. Both interpolators
normalize inputs and use the shorter arc. A zero dot preserves the supplied sign.
Slerp uses F6 atan2 and switches to nlerp when 1 - abs(dot) is at most 16 epsilons.

Aabb3 is closed, including touching faces. Reversed bounds on any axis denote empty.
Ray3::at(t) returns origin + t * direction. Use t >= 0 for rays. It measures distance
only for a unit direction. Zero direction gives a stationary point.

## Evidence

Run core/algebra cases and algebra.operations (32,768 records for each precision, Xoshiro256ss
seed 707 restarted per type, canonical fields in sweep order). Normal and nightly use the
same algebra corpus. Do not change seeds, field order or thresholds without review.

On Linux x64 with GCC 14.2 at -O2 under Terra FP flags, the largest Euclidean discrepancy
between r*b and rotate(from_mat3(r), b) over the 1,024 seed-701 property cases was
6.136674e-7 for float and 1.0295785e-15 for double. These are sample maxima.
On an AMD EPYC 9V74 virtual CPU, Google Benchmark 1.9.1 gave median CPU times over three
runs of 0.837 ns for Vec3d dot and 8.86 ns for Mat4d multiplication. These are throughput
observations including benchmark barriers, with no pass threshold.
