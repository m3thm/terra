# Generator history

## Version 0 · Pre-release

### F2 · Core

F2 defines little-endian scalar bytes, unsigned LEB128, ZigZag signed integers, length-prefixed strings and canonical NaN handling. Preserve the sign of zero. Golden files will live under golden/generator-v0/.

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

### Golden update · retain pre-release v0

M1 01A: add 2D gradient and periodic noise entries; nightly baseline includes the same normal lines

### Golden update · retain pre-release v0

M1 01B: add 3D gradient noise entry; nightly baseline includes the same normal line

### Golden update · retain pre-release v0

M1 02A: add prepared 3D fBm and ridged noise entries; nightly baseline includes the same normal lines

### Golden update · retain pre-release v0

M1 02B: add 3D domain warp noise entry; nightly baseline includes the same normal line
