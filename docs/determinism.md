# Determinism contract

Equal version, canonical input, seed and sample address must produce identical generated
bytes across supported builds. Test the following rules in Debug and Release.

1. Use the F1 compiler settings. Product-plus-sum fusion rounds once; reassociation,
   fast math, implicit contraction and wider temporaries can move a threshold or change
   a branch. Link `Terra::fp` privately to every arithmetic target.
2. Guard each computing boundary and worker with `FpEnvGuard`. Nearest-even rounding and
   gradual underflow matter because hosts may flush tiny values. Use `terra::math` for
   transcendental operations; avoid long double, float128 and generic platform rounding.
3. Address samples by stable keys. Scheduling, clock reads, standard random distributions
   and process-dependent hashing must never select a sample. Iterate in stable order; avoid
   unordered traversal, ambiguous sort ties, parallel policies, OpenMP and floating atomics.
   Fixed blocks and the reduction tree define addition order.
4. Serialize explicit little-endian widths. Padding, native long sizes, signed char defaults
   and NaN payloads can vary. Hash canonical values, not object storage.
5. Run `python tests/tools/check_determinism.py --test` and
   `python tests/tools/check_determinism.py --source .`. Review every `terra-det-allow`
   reason. Every new rule needs a negative fixture.
6. Run the native canary after FP flag changes:
   `bash tests/tools/run_canary.sh` or `powershell -File tests/tools/run_canary.ps1`.
   A safe build passes; unsafe contraction and fast-math probes must be detected.
7. Give each generation operation a golden entry. Compare local outputs with
   `tests/tools/golden.py check --exe <terra_golden>`; extended records live in
   `tests/data/golden/extended-v0.txt`. Investigate the first differing case before any
   update. See [testing](testing.md) and [the version policy](history/decisions/ADR-0011-generator-versioning.md).

Generator v0 is pre-release reference data and remains independent of the TerraCore package
release number.
