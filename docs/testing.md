# Testing Terra

Run CMake and CTest with matching Debug and Release presets. Catch2 cases use module/area/case names. The unit label covers fast tests, including isolated allocator probes. The golden label runs the standalone terra_golden --check. Reserve slow cases for nightly work. Use ctest --preset <preset> -L golden --output-on-failure for just the reference checks.

Use REQUIRE_BITS_EQ for bit equality and ulp_distance for numerical spacing. Signed zeros compare equal only by spacing. A NaN or unequal infinity returns UINT64_MAX. Seed generated inputs explicitly. Record the failing index and input with for_all.

Run python tools/check_determinism.py --test and python tools/check_determinism.py. Run the platform canary after changing compiler flags. The safe build must pass and intentionally unsafe probes must be detected. The Linux Clang ASan/UBSan preset covers memory and undefined behavior.

## Golden workflow

Each golden case produces one name, 32 lowercase hex digits and an ASCII description with double spaces before the hash and comment. Use LF endings and no BOM. The name prefix selects golden/generator-vN/<area>.txt. Register cases in the runner and link them in terra_test_support. Use terra_golden --print to inspect sorted output. With no argument, TERRA_GOLDEN_MODE accepts check, print or update. Update emits candidates. Only tools/golden.py update --reason writes approved changes.

Run python -B tools/test_golden.py and python tools/golden.py check after a Release build. Use --exe to specify a different binary. Compare jobs download eight artifacts and run python tools/golden.py compare build/outputs. A mismatch requires inspecting the first differing case, byte serialization, FP flags and platform before changing references. Preserve past released baselines. Every intentional golden change requires a reason and a generator-version decision in docs/generator-changelog.md.

## Benchmarks

Configure Release with TERRA_BUILD_BENCH=ON and run terra_bench with --benchmark_out=results.json --benchmark_out_format=json inside the build directory. Review nightly benchmark artifacts for trends. Performance thresholds are informational.

## Parallel execution

Run the core/parallel/ cases in both configurations with a per-case timeout. On Linux use the linux-clang-tsan configure, build and test presets and select `-R '^core/parallel/' --no-tests=error --timeout 300`. The dedicated parallel-tsan job requires all nine cases. A sanitizer startup error is an incomplete run.

The linux-clang-asan-ubsan preset runs AddressSanitizer and UndefinedBehaviorSanitizer together. Run ThreadSanitizer separately using linux-clang-tsan. For UBSan builds only, parallel.cpp and config.cpp provide the RTTI metadata required for virtual-pointer diagnostics in callers. Ordinary library builds retain the RTTI-off policy.

Compare parallel.blocks across the eight normal artifacts and check the nightly file separately. The five worker counts must actually start, including 64. A worker-count failure indicates a resource or startup issue. Inspect that before comparing bytes.
Use the bench_parallel filter with real-time medians. Divide the blocks row by 4096 to obtain time per block. Use the zero-worker scale row as the inline baseline.

## Configuration

Run CTest with `-R '^config/' --no-tests=error` and the full golden check. The decimal sweep records the raw bits of 16 binary64 values in fixture order. The other config record hashes a migrated document with defaults.
Check both against all eight artifacts. Compare exports from terra_config_export across Debug and Release. Its arguments are the Markdown and JSON output paths.

On Ubuntu with Clang, compiler-rt, Ninja and VCPKG_ROOT set, run `bash tools/run_fuzz.sh`. The nightly job spends 120 seconds per harness. Use FUZZ_SECONDS to adjust the duration. Reproduce a saved failure by passing its file as the only argument to the corresponding build/fuzz/terra_fuzz_config or build/fuzz/terra_fuzz_bytes binary.
Add a regression test before accepting a fix. Benchmark bench_config_parse includes schema compilation, migration, validation, default expansion and serialization. Timing is informational.

## C boundary and extended checks

Run ctest --preset windows-msvc-release -R '^api/' and python tools/check_abi.py --package build/windows-msvc-release. Substitute the matching preset on other systems. A temporary installation builds clean clients using find_package. Use --static-only with --package for a shared-off build. The direct mode takes a library path and checks its complete defined export list.
Keep new entry points synchronized with the public header, symbol list, status mapping tests, smoke calls, compatibility policy and module specification.

Run bash tools/run_canary.sh or tools/run_canary.ps1 on the matching host. Terra nightly runs extended targets, repeat stress, canaries, clang-tidy, core coverage, fuzzing, extended math and benchmarks. Inspect the diagnostics artifact. Core line coverage has an informational 90% target. Use the diagnostics job's
commands to reproduce checks locally. Review raw allocation and ownership manually as well as in clang-tidy. Follow [the contract](determinism.md).
