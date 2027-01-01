# Building Terra Core

## Prerequisites

Use a path without unusual shell characters. Install Git, CMake 3.25 or newer, Ninja and
a C++20 compiler.

- **Windows x64:** Visual Studio 2022 or 2026 with Desktop development with C++, MSVC and
  a Windows SDK, plus Git for Windows. Use an x64 Developer shell or environment.
- **Ubuntu 24.04:** `sudo apt update && sudo apt install -y git build-essential cmake ninja-build`
- **macOS arm64:** install Xcode 15+ command line tools, then `brew install cmake ninja`.

## Get the project

```sh
git clone https://github.com/m3thm/terra-core.git
cd terra-core
```

During extraction before cutover, use the local `migration/standalone-core` branch.

## Build and install the library

No third-party download is needed for the ordinary archive build. `VCPKG_ROOT` is not read.

```sh
cmake --preset release
cmake --build --preset release --parallel
cmake --install build/release --prefix /path/to/prefix
```

`TERRA_CORE_BUILD_TESTS`, `TERRA_CORE_BUILD_BENCH`, `TERRA_CORE_BUILD_FUZZ` and
`TERRA_CORE_ENABLE_PROFILING` default to `OFF`. `TERRA_CORE_WARNINGS_AS_ERRORS` defaults
to `OFF`; `TERRA_CORE_SANITIZE` accepts `none`, `address`, `undefined`,
`address+undefined` and `thread`. Linux Clang sanitizer presets are
`linux-clang-asan-ubsan` and `linux-clang-tsan`.

## Tests and local verification

Tests require Catch2 3. Provision it with an external prefix or the opt-in vcpkg manifest
feature (`tests` uses the existing baseline; benchmark overlay lives at `tests/bench/ports`).

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/catch2-prefix
cmake --build --preset dev --parallel
ctest --test-dir build/dev --output-on-failure
ctest --test-dir build/dev -L quick --no-tests=error --output-on-failure
ctest --test-dir build/dev -L extended --no-tests=error --output-on-failure
python tests/tools/check_layout.py --source . --work /external/layout-work
python tests/tools/check_determinism.py --source .
python tests/tools/test_golden.py
python tests/package/revision.py
```

Release acceptance commands, relocated package checks and consumer adoption are in
[release](release.md). Presets are `dev`, `release`, `linux-clang-asan-ubsan` and
`linux-clang-tsan`; `cmake --list-presets` shows them.

## Git-free source archives

For a release archive without `.git`, pass the immutable full 40-character source SHA:

```sh
cmake -S . -B build/archive -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DTERRA_CORE_SOURCE_REVISION=<full-source-sha>
cmake --build build/archive --parallel
```

Missing, malformed or conflicting identity fails configure. A Git checkout derives the
revision from `git rev-parse HEAD`; a supplied value must match it.

## Revision tracking and stale builds

In a Git checkout, configure adds the Git directory's `HEAD`, the active symbolic ref path
and `packed-refs` to `CMAKE_CONFIGURE_DEPENDS`. Commits, branch switches, detached checkouts
and packed-ref updates therefore refresh the generated revision on the next build.

The `terra_verify_revision` target runs before `terra_core` is built and rejects a stale
configured revision. Installation runs an independent revision guard before any target,
header, CMake package file or notice is written, so `cmake --install` from a stale build
fails without producing a partial package. Re-run configure when the revision changes.
Git-free archives skip both guards and rely on the supplied `TERRA_CORE_SOURCE_REVISION`.
`python tests/package/revision.py` exercises these paths in disposable repositories.

## Tools

- Format with `bash tests/tools/format.sh` (requires `clang-format`).
- Determinism scan: `python tests/tools/check_determinism.py --source .` and `--test`.
- Native canary: `bash tests/tools/run_canary.sh` or `powershell -File tests/tools/run_canary.ps1`.
- Byte fuzzer: `bash tests/tools/run_fuzz.sh` (requires upstream Clang with libFuzzer).
- Math ports: `python tests/tools/mathgen/import_math.py --archive <musl.tar.gz> --staging <dir>`;
  outputs are compared before optional `--apply`. ULP corpus: `python tests/tools/mathgen/ulp_check.py --output <path>`.

## Troubleshooting

- Missing Catch2 — configure tests with `-DCMAKE_PREFIX_PATH=<catch2-prefix>`; vcpkg is optional.
- Missing compiler on Windows — reopen an x64 developer shell and use a fresh build directory.
- Stale generated revision — reconfigure the affected build directory; direct install is
  rejected before writing files until it is refreshed. Deleting the build directory remains
  a fallback.
- Do not pass `VCPKG_ROOT` for the ordinary archive build.
