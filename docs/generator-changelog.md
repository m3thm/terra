# Generator history

## Version 0 · Pre-release

### F2 · Core

F2 defines little-endian scalar bytes, unsigned LEB128, ZigZag signed integers, length-prefixed strings and canonical NaN handling. Preserve the sign of zero. Golden files live under tests/data/golden/generator-v0/.

Before the first public release, update the version-zero goldens when intentional behavior changes. Set the first released generator to 1. Every later output-changing revision needs a new generator version, a changelog entry and matching goldens.

### F3 · Initial hash reference

Generator v0 records hash.sweep from 65,536 canonical records using XXH3-128 v0.8.3. This adds a baseline for the existing definitions. No released generator changed.

### F4 · Shared golden runner

Retain generator v0. The new runner reproduces the original hash.sweep bytes and digest. No reference values changed.

### Golden update · retain pre-release v0

F5 adds SplitMix64, xoshiro256**, counter and helper sweeps. Existing F3 output is unchanged.

### Golden update · retain pre-release v0

F6 adds deterministic math and normal_pair sweeps.

### Golden update · retain pre-release v0

F7 adds algebra.operations for both precisions. Existing records are unchanged. Retain generator v0 for coverage only.

### Golden update · retain pre-release v0

F8 adds fixed-block and fixed-tree coverage across five worker counts. Retain generator v0. All 25 F7 entries are unchanged.

### Golden update · retain pre-release v0

F9 adds binary64 input bits and migrated canonical config bytes. Retain generator v0. All 26 F8 entries are unchanged.

## TerraCore package 0.1.0 and generator v0

The standalone TerraCore package release number (0.1.0) is independent of the generator version. Package changes do not advance `kGeneratorVersion`; generator v0 remains pre-release reference data until a separately reviewed generator release. The retained v0 references live under `tests/data/golden/generator-v0/` and the extended set in `tests/data/golden/extended-v0.txt`. See [standalone decisions](decisions/standalone.md).
