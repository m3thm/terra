# Determinism contract

Equal version, canonical configuration, seed and sample address must give
identical generation bytes across supported builds. Test the following rules
in Debug and Release.

1. Use the F1 compiler settings. A fused product-plus-sum rounds once. For
   (1 + 2⁻²⁷)(1 − 2⁻²⁷) − 1 the separate result is zero and the fused result
   is −2⁻⁵⁴. Reassociation, fast math, implicit contraction and wider temporaries
   can move a threshold or change a branch.
2. Guard each computing boundary and worker. Nearest-even rounding and gradual
   underflow matter because a host may flush tiny values. Use terra::math
   for transcendental operations. Standard math libraries may differ by one ULP.
   Avoid long double, float128 and generic platform rounding helpers.
3. Address samples by stable keys. Scheduling, clock reads, standard random
   distributions and process-dependent hashing must never select a sample.
   Iterate in stable order. Avoid unordered traversal, ambiguous sort ties,
   parallel execution policies, OpenMP and floating atomics. Fixed blocks and
   the reduction tree define the addition order.
4. Serialize explicit little-endian widths. Padding, native long sizes, signed
   char defaults and NaN payloads can vary. Hash canonical values and JSON.
5. Run python tools/check_determinism.py --test and python tools/check_determinism.py.
   Review every terra-det-allow reason. This line scanner supplements review.
   Use Result in production. Every new rule needs a negative fixture.
6. Run the native canary at setup and after flag changes. A safe build passes.
   GCC and Clang must detect forced contraction on FMA hardware and fast math.
   MSVC must detect its unsafe build. A failed compilation cannot prove detection.
7. Give each generation operation a golden entry. CI compares eight normal
   outputs against one another and the committed bytes. Four extended jobs
   independently check those same references. The longer math run uses its own
   nightly file. Investigate the first differing case before any update.
   See [testing](testing.md) and [the version policy](decisions/ADR-0011-generator-versioning.md).
