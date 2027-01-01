# Testing Terra Core

Use the `dev` preset for Debug tests and the `release` preset for the library archive.
CTest labels are `quick`, `extended` and `golden`; `golden` marks the independent
reference comparisons. Catch2 cases use `module/area/case` names.

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/catch2-prefix
cmake --build --preset dev --parallel
ctest --test-dir build/dev -L quick --no-tests=error --output-on-failure
ctest --test-dir build/dev -L extended --no-tests=error --output-on-failure
```

The unit executable is `build/dev/tests/terra_tests.exe` (`.exe` suffix appears on
Windows). Isolated probes cover allocator startup, memory failures and `Result`
contracts. Exact-worker parallel cases and the simulated capacity shortage are labelled
`extended`; a genuine worker shortage returns the unavailable status, never a passed
comparison. A wrong result from a completed run is a failure.

## Golden workflow

Reference files are under `tests/data/golden/generator-v0/` (five retained files, 26 records)
and `tests/data/golden/extended-v0.txt` (26 records). Each line is a name, two spaces, 32
lowercase hex digits, two spaces, `# ` and an ASCII description with LF endings. The runner
is `build/dev/tests/terra_golden`; use `--print` to inspect sorted output and `--check <area>`
for one area. `TERRA_GOLDEN_MODE` accepts `check`, `print` or `update`; updates emit candidates.

```sh
python tests/tools/test_golden.py
python tests/tools/golden.py check --exe build/dev/tests/terra_golden.exe
python tests/tools/golden.py compare <file...>
```

Only `tests/tools/golden.py update --reason "..."` writes approved reference changes. Preserve
past released baselines and record the generator-version decision in
[docs/generator-changelog.md](generator-changelog.md). Generator v0 is pre-release and
independent of the TerraCore package version.

## Package and tool checks

- `tests/package/check.py --prefix <relocated> --work <new-work> --revision <full-sha>` builds
  standalone clients, checks 21 headers independently, verifies strict/contracted arithmetic,
  default and virtual-only executors, and rejects missing/wrong version/revision/target/cache cases.
- `python tests/tools/check_layout.py --source . --work <external-work>` validates the final
  layout, exact source/header/fixture counts, scanner exclusions, injected violations and
  empty scans. It must not write into the source tree.
- `python tests/tools/check_determinism.py --source .` scans production code and build files;
  `--test` runs all 11 negative fixtures. The byte fuzzer is built with `bash tests/tools/run_fuzz.sh`
  on a provisioned Clang/libFuzzer host.
- `bash tests/tools/run_canary.sh` or `powershell -File tests/tools/run_canary.ps1` checks strict
  and deliberately unsafe FP flags on the matching host.
- `tests/tools/format.sh` runs `clang-format` on production and test sources; lint fixtures and
  deliberately inactive historical paths are excluded.

## Sanitizers and benchmarks

The `linux-clang-asan-ubsan` preset runs ASan+UBSan and `linux-clang-tsan` runs TSan separately.
No hosted matrix is required; record actual host, compiler and worker counts with each run.
Benchmarks are opt-in with `-DTERRA_CORE_BUILD_BENCH=ON`; `terra_bench` accepts Google
Benchmark flags such as `--benchmark_out=results.json --benchmark_out_format=json`.
Performance thresholds are informational and are not correctness gates.
