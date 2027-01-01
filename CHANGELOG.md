# Changelog

## Unreleased — 0.1.1

- Made configure-time revision tracking depend on Git `HEAD`, the active symbolic ref and `packed-refs`, so commits, branch switches, detached checkouts and packed refs refresh the generated revision automatically.
- Added independent build-time and install-time revision guards: building or installing from a stale build directory fails with a clear message before package files are written.
- Added `golden.py check-extended` and the `golden/extended/check` CTest case for the 26 extended reference records; insufficient worker capacity exits 77 and is reported as a skip, while crashes, invalid output, missing records and digest mismatches fail.
- Made exact-worker parallel tests resource-aware with `TERRA_REQUIRE_WORKERS`, shared the test-only capacity simulation, and split the determinism worker counts into independently discoverable cases (`0`, `1`, `2`, `7`, `64`).
- Added `tests/package/revision.py` disposable-repository coverage for clean checkouts, commits, branches, detached HEAD, packed refs, stale installs and Git-free archives.
- Updated the package version to 0.1.1 and the testing and release documentation.

## 0.1.0

- Extracted Terra Core as standalone `TerraCore` 0.1.0: one C++20 PIC static archive (`terra_core` / `Terra::core`) and `Terra::fp` interface target.
- Added relocatable CMake package install with 21 public headers, notices, exact package version, full `TERRA_CORE_REVISION`, compiler/runtime metadata and configure-time identity checks.
- Added local CTest labels, resource-aware golden and parallel checks, relocated package consumers, header self-containment checks, layout validation and deterministic-scanner coverage.
- Restricted borrowed views to lvalues (`Buffer::span`, `ByteWriter::bytes`, `Result::error`) and added owned rvalue `Result::value()` extraction for move-constructible values.
- Made `ErrorCode::Ok` failure construction fail fast in both `Result` specializations; default `Result<void>` success remains unchanged.
- Removed inactive Config, SDK, C ABI, JSON and legacy build paths; historical M0 records remain under `docs/history/`.
