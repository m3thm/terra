# Testing Terra Core

Catch2 3.7.1 or later in the 3.x series provides exit code 4 and CTest skip handling.
Run `python tests/package/catch_contract.py` from a Git checkout to check package
selection using local 3.7.0 and 3.7.1 configuration fixtures. This requires Ninja.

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
contracts. Quick currently selects 68 checks: 51 unit cases, 4 golden files and 13 process
probes. Extended selects 15 checks: 11 unit cases and 4 golden checks, including two
simulated-short skips on success.

Exact-worker parallel cases and the simulated capacity shortage are labelled `extended`.
They use `TERRA_REQUIRE_WORKERS` from `tests/support/worker_capacity.h`: creating more
workers than requested fails, while a real or simulated worker shortage skips only the
unavailable case. Real failures from a run that proceeds (ordering, cancellation,
results, golden hashes, FP checks or deadlock) still fail. The test-only
`TERRA_TEST_PARALLEL_WORKER_LIMIT` variable simulates a host worker ceiling without
changing production code; the explicit `core/parallel/simulated-short` case sets it to 0.
Catch2 reports an all-skipped invocation as exit code 4, and CTest is registered with
`SKIP_RETURN_CODE 4`, so both discovered cases and the explicit simulation appear as
skipped. The determinism worker counts are separate discoverable cases
`core/parallel/determinism/0`, `/1`, `/2`, `/7` and `/64`, allowing a limited host to run
the smaller configurations while skipping only those above its capacity.

## Golden workflow

Reference files are under `tests/data/golden/generator-v0/` (five retained files, 26 records)
and `tests/data/golden/extended-v0.txt` (26 records). Each line is a name, two spaces, 32
lowercase hex digits, two spaces, `# ` and an ASCII description with LF endings. The runner
is `build/dev/tests/terra_golden`; use `--print` to inspect sorted output and `--check <area>`
for one area. `TERRA_GOLDEN_MODE` accepts `check`, `print` or `update`; updates emit candidates.

```sh
python tests/tools/test_golden.py
python tests/tools/golden.py check --exe build/dev/tests/terra_golden.exe
python tests/tools/golden.py check-extended --exe build/dev/tests/terra_golden.exe
python tests/tools/golden.py compare <file...>
```

`check-extended` runs `terra_golden --nightly`, checks the executable's generator version
and compares its output byte for byte with `tests/data/golden/extended-v0.txt` (26
records). It returns 0 on a match, 1 for crashes, invalid output, missing or extra records
or digest changes (with record names and expected/actual digests), and 77 when worker
capacity is insufficient. CTest registers `golden/extended/check` under labels
`extended;golden` with `SKIP_RETURN_CODE 77`; Python lookup is confined to the optional
tests build. Checking never regenerates reference values.

Only `tests/tools/golden.py update --reason "..."` writes approved reference changes. Preserve
past released baselines and record the generator-version decision in
[docs/generator-changelog.md](generator-changelog.md). Generator v0 is pre-release and
independent of the TerraCore package version.

## Package and tool checks

- `tests/package/check.py --prefix <relocated> --work <new-work> --revision <full-sha>` builds
  standalone clients, checks 21 headers independently, verifies strict/contracted arithmetic,
  default and virtual-only executors, and rejects missing/wrong version/revision/target/cache cases.
- `python tests/package/revision.py` uses disposable local repositories to verify clean
  checkout identity, README-only commits, branch and detached-HEAD switches, packed refs,
  automatic reconfigure or explicit rejection, stale direct-install rejection before
  package files are written, and Git-free archives with a supplied or missing SHA.
- `python tests/tools/check_layout.py --source . --work <external-work>` validates the final
  layout, exact counts (21 headers, 25 implementation sources, 7 build helpers), scanner
  exclusions, injected violations and empty scans. It must not write into the source tree.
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
