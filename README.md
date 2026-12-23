# Terra

Terra is an engine-independent C++20 library for deterministic procedural worlds.
M0 supplies the foundation and a C99 startup interface. Terrain generation is future work.
See [build prerequisites](docs/building.md) first. From the root with VCPKG_ROOT
set, run these five commands on Linux. Replace linux-gcc-release with
windows-msvc-release or macos-clang-release on other hosts.

```sh
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release --output-on-failure
python tools/check_abi.py --package build/linux-gcc-release
cmake --install build/linux-gcc-release --prefix build/sdk
```

Read the [architecture](docs/architecture.md), [C interface](docs/specs/api.md),
[testing guide](docs/testing.md), [conventions](docs/conventions.md),
[determinism rules](docs/determinism.md) and [contribution guide](CONTRIBUTING.md).
See [M0 verification](docs/m0.md), [Apache-2.0](LICENSE) and [notices](THIRD_PARTY_NOTICES.md).
