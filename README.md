# Terra Core

Terra Core is the standalone C++20 deterministic foundation extracted from Terra
M0. It supplies platform and floating-point controls, deterministic math, storage,
bytes, hashing, random streams, scheduling and diagnostics. Terrain, geometry,
configuration and the SDK live in downstream repositories.

## Layout

- `include/terra/core/` — 21 public headers
- `src/` and `src/cmake/` — static archive sources, private detmath ports and build helpers
- `tests/` — unit tests, package consumers, fixtures, benchmarks, byte fuzzer and local tooling
- `docs/` — current design, specifications, decisions and historical M0 records
- `third_party/` — pinned xxHash and musl attribution

## Build and install

The default library build needs only Git, CMake 3.25 or newer, Ninja and a C++20
compiler. It does not require `VCPKG_ROOT`.

```sh
cmake --preset release
cmake --build --preset release --parallel
cmake --install build/release --prefix /path/to/prefix
```

See [building](docs/building.md) for prerequisites, test dependencies and
Git-free archive builds.

## Verify

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/catch2-prefix
cmake --build --preset dev --parallel
ctest --test-dir build/dev --output-on-failure
python tests/tools/check_layout.py --source . --work /external/layout-work
python tests/package/check.py --prefix /path/to/relocated-prefix \
  --work /external/client-work --revision <full-source-sha>
```

Package version is 0.1.0. `library_version()` reports the package version; the
exported `TERRA_CORE_REVISION` property and `git_description()` provide source
identity and diagnostic context.

Read [architecture](docs/architecture.md), [testing](docs/testing.md),
[conventions](docs/conventions.md), [determinism rules](docs/determinism.md),
[current decisions](docs/decisions/standalone.md) and [release notes](docs/release.md).
See [Apache-2.0](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
