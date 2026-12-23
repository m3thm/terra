# Contributing

Build and test Debug and Release using [the build guide](docs/building.md).
Run `bash tools/format.sh` before staging changes. Review the diff before committing.
Use snake_case functions and filenames, PascalCase types, kPascalCase constants and trailing underscores for private members.
Keep public headers under include/terra and internal headers in the relevant module.
Include tests and update specifications with each change. Contributions use Apache-2.0.

## Before opening a pull request

Use a focused branch and explain the change and tests. Use terra::math, derived
RNG keys and stable iteration order. Do not use platform transcendental routines,
standard random distributions, unordered traversal, padding, native long width
or implicit char signedness in generated data. Add golden coverage for each new
generation function and run Debug and Release checks. Explain every golden change
and review the generator version. Preserve license notices. Discuss dependencies
in an ADR. Follow [the contract](docs/determinism.md) and review CI before merge.
