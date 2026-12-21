# Generator history

## Version 0 · Pre-release

F2 defines little-endian scalar bytes, unsigned LEB128, ZigZag signed integers, length-prefixed strings and canonical NaN handling. Preserve the sign of zero. Golden files will live under golden/generator-v0/.

Before the first public release, update the version-zero goldens when intentional behavior changes. Set the first released generator to 1. Every later output-changing revision needs a new generator version, a changelog entry and matching goldens.
