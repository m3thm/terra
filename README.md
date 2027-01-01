# Terra Core

A small C++20 library of deterministic building blocks for procedural generation, simulation and tools. No engine or world model included, just the foundations.

It needs no third-party dependencies for a normal build, and targets x64 and ARM64 on Windows, Linux and macOS.

## What's inside

- **Math:** deterministic transcendentals, vectors, matrices, quaternions, boxes and floating-point environment controls
- **Randomness and hashing:** SplitMix64, xoshiro256**, stable stream keys, spatial and XXH3-128 hashing
- **Parallelism:** thread pool, task groups, `parallel_for` and a deterministic `parallel_reduce`
- **Basics:** memory and allocators, byte serialization, `Result<T>`, logging, optional Tracy profiling

## Build

You'll need Git, CMake 3.25+, Ninja and a C++20 compiler.

```sh
git clone https://github.com/m3thm/terra-core.git
cd terra-core
cmake --preset release
cmake --build --preset release --parallel
cmake --install build/release --prefix /path/to/prefix
```

## Use

```cmake
find_package(TerraCore 0.1.1 EXACT CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE Terra::core Terra::fp)
```

Link `Terra::fp` to every target that does floating-point math, so results stay consistent.

## Test

Tests need Python 3 and Catch2 3.7.1 or newer in the 3.x series.

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/path/to/catch2-prefix
cmake --build --preset dev --parallel
ctest --test-dir build/dev --output-on-failure
```

## More

See [architecture](docs/architecture.md), [building](docs/building.md), [testing](docs/testing.md) and [determinism](docs/determinism.md).

Licensed under [Apache-2.0](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md).
