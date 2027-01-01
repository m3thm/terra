# Terra Core release and adoption

## Scope and cutover status

TerraCore 0.1.1 is the current candidate on `fix/stale-git-rev`, building on the standalone C++20 static library extracted from Terra M0 at `e449e27e7e9a16d42fb839cf3d2d33d9bb6cd749`. The published 0.1.0 release remains at `core-v0.1.0`. The M1 branch `milestone/noise-and-topology` at `67fd11348d958930d1c73da8691fee499d25a8df` is untouched. Pushing 0.1.1, tagging and publishing a release require separate explicit authorization.

## Release acceptance from a fresh checkout

Use absolute paths `SRC` for a clean candidate checkout, `WORK` for a new external directory, and `CATCH_PREFIX` for a locally provisioned Catch2 3.x package (minimum 3.7.1). No vcpkg toolchain is needed for the basic archive build.

```sh
cmake -S "$SRC" -B "$WORK/lib" -DCMAKE_BUILD_TYPE=Release -DTERRA_CORE_BUILD_TESTS=OFF
cmake --build "$WORK/lib" --parallel
cmake --install "$WORK/lib" --prefix "$WORK/install"
mv "$WORK/install" "$WORK/relocated"
python3 "$SRC/tests/package/check.py" --prefix "$WORK/relocated" \
  --work "$WORK/clients" --revision "$(git -C "$SRC" rev-parse HEAD)"
for mode in Debug Release
do
  cmake -S "$SRC" -B "$WORK/$mode" -DCMAKE_BUILD_TYPE="$mode" \
    -DTERRA_CORE_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="$CATCH_PREFIX"
  cmake --build "$WORK/$mode" --parallel
  ctest --test-dir "$WORK/$mode" -L quick --no-tests=error --output-on-failure
done
ctest --test-dir "$WORK/Release" -L extended --no-tests=error --output-on-failure
python3 "$SRC/tests/package/revision.py"
python3 "$SRC/tests/package/catch_contract.py"
python3 "$SRC/tests/tools/check_layout.py" --source "$SRC" --work "$WORK/layout"
```

- **Package.** Require 21 headers, one archive, notices, relocatable targets, exact version matching, revision validation, consumer flags and executor dispatch. Run a separate Git-free source archive build with `-DTERRA_CORE_SOURCE_REVISION=<full-sha>`; reject missing, malformed or conflicting identity. `revision.py` must also pass clean/README-only commit refresh, branch and detached-HEAD switches, packed refs, stale direct-install rejection before writing package files, and Git-free archive acceptance with a supplied SHA.
- **Correctness.** Verify 68 quick checks (51 unit cases, 4 golden checks, 13 process probes) in Debug and Release, and 15 extended checks in Release (11 unit cases, 4 golden checks, with two expected simulated-short skips), 26 regular and 26 extended golden records, extended capacity skips and `check_layout.py` scanner coverage. The extended golden check must report a match and never regenerate references.
- **Manifest.** 18 headers match M0; the intentional C4a/C4b changes are `bytes.h`, `memory.h` and `error.h`. Final SHA-256 values are recorded in the release evidence.
- **Unprovisioned checks.** Linux GCC/Clang, macOS, ARM64, sanitizers, Tracy and full libFuzzer are not claimed unless run on the host. ULP regeneration requires `mpmath`; math-port regeneration is staging-only unless explicitly applied.

## Consumer adoption

```cmake
find_package(TerraCore 0.1.1 EXACT CONFIG REQUIRED)
target_link_libraries(terra_geo PRIVATE Terra::core Terra::fp)
```

Check `Terra::core` target property `TERRA_CORE_REVISION` in addition to the package version. Link `Terra::fp` privately to every arithmetic target, include `terra/core/...` headers, keep Core objects in one owning module, and do not share owning Core objects across distinct archive instances. Generated reference data uses generator v0 independently of package version 0.1.1.
