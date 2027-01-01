# Changelog

## Unreleased — 0.1.0

- Extracted Terra Core as standalone `TerraCore` 0.1.0: one C++20 PIC static archive (`terra_core` / `Terra::core`) and `Terra::fp` interface target.
- Added relocatable CMake package install with 21 public headers, notices, exact package version, full `TERRA_CORE_REVISION`, compiler/runtime metadata and configure-time identity checks.
- Added local CTest labels, resource-aware golden and parallel checks, relocated package consumers, header self-containment checks, layout validation and deterministic-scanner coverage.
- Restricted borrowed views to lvalues (`Buffer::span`, `ByteWriter::bytes`, `Result::error`) and added owned rvalue `Result::value()` extraction for move-constructible values.
- Made `ErrorCode::Ok` failure construction fail fast in both `Result` specializations; default `Result<void>` success remains unchanged.
- Removed inactive Config, SDK, C ABI, JSON and legacy build paths; historical M0 records remain under `docs/history/`.
