# Standalone Terra Core decisions

This page records the decisions that produced standalone TerraCore 0.1.0 from Terra M0. The M0 records under [docs/history](../history/m0.md), [TERRA overview](../history/TERRA.md) and [historical ADRs](../history/decisions/ADR-0001-license.md) are preserved as history and are superseded where they describe the SDK, Config, C ABI or the old tools layout.

## Scope and layout

- Core is one C++20 static library, `terra_core` / `Terra::core`, with the `Terra::fp` interface target for strict arithmetic. Geo, Noise, Config, the C ABI and the SDK are separate downstream repositories or historical records.
- The five top-level directories are `include`, `src`, `tests`, `docs` and `third_party`. Public headers are the 21 files under `include/terra/core/`; implementation and build helpers are under `src/` and `src/cmake/`; tests, fixtures, benchmarks, the byte fuzzer and local tooling are under `tests/`.
- M0 ADRs 0001 through 0012, `TERRA.md` and `m0.md` remain unchanged under `docs/history/` for provenance.

## API and behavior

- Public headers and semantics follow review 03. C4a restricted borrowed views to lvalues (`Buffer::span`, `ByteWriter::bytes`, `Result::error`) and added owned rvalue `Result::value()` extraction for move-constructible values. C4b makes `ErrorCode::Ok` supplied to either failure constructor a fail-fast contract violation (`std::abort()`); default `Result<void>` success is unchanged.
- 18 of the 21 public headers are unchanged from M0. The intentional changes are `bytes.h`, `memory.h` and `error.h`; the final header hashes are recorded in the release evidence.
- `TERRA_CORE_REVISION` is exported as a literal full 40-character source SHA. `library_version()` is the project version, `git_description()` is diagnostic only, and generated `terra/core/build_version.h` stays private.

## Build and dependencies

- CMake 3.25 or newer, C++20, extensions off. Warnings, visibility, RTTI policy and build metadata stay target-local. RTTI is enabled only for `parallel.cpp` so ordinary consumers can use polymorphic dispatch.
- `Terra::fp` applies `/fp:precise` for MSVC or `-fno-fast-math -ffp-contract=off` for GCC/Clang privately to participating targets.
- There is no required third-party dependency. Catch2, Google Benchmark, Tracy and libFuzzer tooling are opt-in through `TERRA_CORE_BUILD_TESTS`, `TERRA_CORE_BUILD_BENCH`, `TERRA_CORE_ENABLE_PROFILING` and `TERRA_CORE_BUILD_FUZZ`. The vcpkg manifest keeps the M0 baseline and the benchmark overlay lives at `tests/bench/ports`.
- The xxHash v0.8.3 header digest check remains in `src/CMakeLists.txt`. Generated math ports live under `src/detmath` with musl notices in `third_party/musl/COPYRIGHT`.

## Verification

- Local commands and labels are described in [building](../building.md) and [testing](../testing.md); release acceptance is in [release](../release.md).
- No hosted workflow is required. `tests/tools/check_layout.py` validates layout, fixture sets and scanner coverage; `tests/package/check.py` validates relocated consumers and identity failures.
- Generator v0 is pre-release reference data under `tests/data/golden/generator-v0/` and is independent of the TerraCore package version 0.1.0.
