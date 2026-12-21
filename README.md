# Terra

Terra is a C++20 library for deterministic procedural worlds. This first Foundation step builds a static core library and checks its version metadata.

**Start with [the build guide](docs/building.md).** It covers Windows, Linux, macOS and verification.

- `CMakePresets.json` defines matching configure, build and test commands.
- `cmake/` contains build helpers and the generated header template.
- `src/core/` owns the internal library. Only tests use Catch2.
- `tests/core/version_test.cpp` checks that the linked library agrees with its generated header.
- `.github/workflows/ci.yml` runs formatting and eight build/test combinations.

The version string identifies the library. Generator versioning starts in F2. Terrain generation and the public C API are outside F0.

Licensed under [Apache-2.0](LICENSE).
