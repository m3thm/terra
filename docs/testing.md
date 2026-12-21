# Testing Terra

Run CMake and CTest with matching Debug and Release presets. Catch2 cases use module/area/case names. The unit label covers fast tests, including isolated allocator probes. The golden label runs the standalone terra_golden --check. Reserve slow cases for nightly work. Use ctest --preset <preset> -L golden --output-on-failure for just the reference checks.

Use REQUIRE_BITS_EQ for bit equality and ulp_distance for numerical spacing. Signed zeros compare equal only by spacing. A NaN or unequal infinity returns UINT64_MAX. Seed generated inputs explicitly. Record the failing index and input with for_all.

Run python tools/check_determinism.py --test and python tools/check_determinism.py. Run the platform canary after changing compiler flags. The safe build must pass and intentionally unsafe probes must be detected. The Linux Clang ASan/UBSan preset covers memory and undefined behavior. ThreadSanitizer follows the thread pool in F8.

## Golden workflow

Each golden case produces one name, 32 lowercase hex digits and an ASCII description with double spaces before the hash and comment. Use LF endings and no BOM. The name prefix selects golden/generator-vN/<area>.txt. Register cases in the runner and link them in terra_test_support. Use terra_golden --print to inspect sorted output. With no argument, TERRA_GOLDEN_MODE accepts check, print or update. Update emits candidates. Only tools/golden.py update --reason writes approved changes.

Run python -B tools/test_golden.py and python tools/golden.py check after a Release build. Use --exe to specify a different binary. Compare jobs download eight artifacts and run python tools/golden.py compare build/outputs. A mismatch requires inspecting the first differing case, byte serialization, FP flags and platform before changing references. Preserve past released baselines. Every intentional golden change requires a reason and a generator-version decision in docs/generator-changelog.md.

## Benchmarks

Configure Release with TERRA_BUILD_BENCH=ON and run terra_bench with --benchmark_out=results.json --benchmark_out_format=json inside the build directory. Review nightly benchmark artifacts for trends. Performance thresholds are informational.
