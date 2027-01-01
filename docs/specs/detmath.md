# Deterministic math

Use terra::math from terra/core/math/detmath.h under the F1 floating-point environment. Pass matching float or double types. Float results round once after double evaluation. Angles use radians, atan2 takes y then x, and sincos returns sine then cosine. NaNs use 0x7ff8000000000000 or 0x7fc00000. Domain errors use numeric results. Hardware status flags are outside the API.

Exact-operation wrappers cover sqrt, abs, floor, ceil, trunc, copysign, frexp, ldexp and scalbn. Use an int pointer for frexp. For ordered bounds use clamp(x,lo,hi). Min and max propagate NaN and distinguish signed zeros. Lerp uses (1-t)*a+t*b with explicit endpoints. Smoothstep and smootherstep clamp a normalized input and apply cubic and quintic polynomials. Fract and wrap(x,period) map finite arguments to half-open intervals, folding a rounded upper endpoint to zero. Period must be positive and finite. Use deg_to_rad and rad_to_deg to convert units.

DD in terra/core/math/dd.h stores a high value and a residual. Use two_sum and two_prod for finite operands and representable sums, products and residuals. Dekker splitting works on normalized mantissas. Use dd_add and dd_mul before a final dd_to_double. Overflow and unrepresentable residuals fall outside the accuracy guarantee.

## Accuracy

GCC 14.2 on x86-64 Linux, 2,048 cases per row function, mpmath 1.3.0 at 200 bits. Each bound applies individually. The 16,384-case expansion gave the same maxima. These are measured sample bounds.

| Functions | Max ULP each |
|---|---:|
| sin, cos, tan, asin, acos, atan, atan2 | 1 |
| exp, exp2, log, log2, pow | 1 |
| cbrt, hypot | 1 |
| sqrt | 0 |

Sincos delegates to sin and cos. Run python tests/tools/mathgen/ulp_check.py --output tests/data/math.bin to regenerate the corpus (requires mpmath). The little-endian count precedes triples of binary64 inputs x, y and expected result in script order. Special values and helpers use explicit tests. The 256-point libm sanity grid requires at most 2 ULP. The broader diagnostic reached 3 ULP for cbrt against glibc while Terra stayed within 1 of mpmath. Regular and nightly sweeps use 1 million and 10 million inputs per case.

## Scalar speed

Reference only. AMD EPYC 9V74 virtualized Linux, GCC 14.2 Release, Google Benchmark 1.9.4, median CPU nanoseconds over five repetitions with 0.15 s minimum. Input starts at 0.5 and increases by 2^-30. Pow uses exponent 1.25. Large-angle reduction costs extra.

| Function | ns | Target ns |
|---|---:|---:|
| sin | 4.43 | 25 |
| cos | 6.14 | 25 |
| atan | 9.56 | 25 |
| exp | 6.19 | 25 |
| log | 7.76 | 25 |
| pow | 19.5 | 60 |
| sqrt | 3.90 | hardware path |

## Additional M0 measurements

Linux x64 AMD EPYC 9V74 VM, GCC 14.2 Release, Google Benchmark 1.9.1,
median CPU ns across three 0.03 s minimum runs. Includes benchmark barriers.
Virtual CPU scheduling and load affect these values. Treat them as observations.

| Operation | CPU ns |
| --- | ---: |
| tan | 7.44 |
| asin | 9.34 |
| acos | 9.10 |
| exp2 | 4.91 |
| log2 | 9.14 |
| cbrt | 11.0 |
| atan2 | 9.31 |
| hypot | 8.25 |
| abs | 3.45 |
| floor | 4.02 |
| ceil | 4.04 |
| trunc | 3.98 |
| copysign | 3.49 |
| scalbn | 5.96 |
| ldexp | 5.51 |
| frexp | 7.78 |
| min | 4.11 |
| max | 4.40 |
| clamp | 4.58 |
| lerp | 4.28 |
| smoothstep | 4.28 |
| smootherstep | 3.97 |
| fract | 4.26 |
| wrap | 4.91 |
| deg_to_rad | 3.98 |
| rad_to_deg | 3.55 |
| sincos | 8.47 |
| two_sum | 4.17 |
| two_prod | 15.3 |
| dd_add | 7.09 |
| dd_mul | 17.4 |
| dd_to_double | 4.38 |
