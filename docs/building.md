# Build Terra · M0

## 1. Prepare your tools

Use a path without unusual shell characters. Install Git, CMake 3.25 or newer, Ninja and a C++20 compiler. Internet access is needed for the first dependency install.

**Windows x64** — Install Visual Studio 2022 or 2026 with Desktop development with C++, MSVC v143 or v145, a Windows SDK and C++ CMake tools for Windows. Install Git for Windows. Open Developer PowerShell for your installation targeting x64. Check `cl`, `git --version`, `cmake --version` and `ninja --version`. If needed use the x64 Native Tools prompt and launch PowerShell there.

**Ubuntu 24.04** — Run the following in a terminal.

```sh
sudo apt update
sudo apt install -y git build-essential cmake ninja-build curl zip unzip tar pkg-config
```

**macOS arm64** — Install Xcode 15+ and its command line tools, then use Homebrew.

```sh
xcode-select --install
brew install cmake ninja
```

## 2. Get the project

From a parent directory, clone once. Skip this command if you already have the clone.

```sh
git clone https://github.com/m3thm/terra.git
```

## 3. Install vcpkg alongside terra

From the **parent** of terra, run the following once. Use a separate directory if that name already exists.

```sh
git clone https://github.com/microsoft/vcpkg.git terra-vcpkg
git -C terra-vcpkg checkout --detach ef7dbf94b9198bc58f45951adcf1f041fcbc5ea0
```

Windows Developer PowerShell

```powershell
.\terra-vcpkg\bootstrap-vcpkg.bat -disableMetrics
cd terra
$env:VCPKG_ROOT = (Resolve-Path ..\terra-vcpkg).Path
$p = "windows-msvc-debug"
```

Linux or macOS

```sh
./terra-vcpkg/bootstrap-vcpkg.sh -disableMetrics
cd terra
export VCPKG_ROOT="$(cd ../terra-vcpkg && pwd)"
p=linux-gcc-debug
# On macOS use the following instead
# p=macos-clang-debug
```

In new terminals, return to the repository root and repeat the VCPKG_ROOT and preset assignments. The pinned baseline in vcpkg.json selects Catch2 3.8.1. No manual Catch2 installation is required.

## 4. Run from the repository root

These commands work in both PowerShell and Bash. Check each command succeeds before continuing.

```sh
cmake --preset "$p" -DTERRA_WARNINGS_AS_ERRORS=ON
cmake --build --preset "$p"
ctest --preset "$p"
```

The M0 default build registers 66 tests. Use Python 3.12 for tools. Change the suffix from debug to release and repeat all three commands. For example, use `$p = "windows-msvc-release"` or `p=linux-gcc-release`. On macOS use `p=macos-clang-release`.

Run `cmake --list-presets` to see other configurations. Each preset has its own build directory. Reconfigure after commits to update the Git description. Before the first commit, the revision is recorded as unknown.

## 5. Verify the SDK

Run `python tools/check_abi.py --package "build/$p"` for each normal preset.
Run `cmake --install "build/$p" --prefix "build/sdk/$p"` to retain an installation.
Set CMAKE_PREFIX_PATH to its absolute path in a separate Ninja build.
Use find_package(Terra CONFIG REQUIRED) and link Terra::terra or Terra::terra_static.
Use a C++ linker for static clients. On Windows keep terra.dll next to the executable.
Match host and library architecture and configuration. For static-only builds set
TERRA_BUILD_SHARED=OFF in a separate directory and pass --static-only to the validator.

## Troubleshooting

- Missing toolchain file — check VCPKG_ROOT points to the directory containing scripts/buildsystems/vcpkg.cmake. Retry with `cmake --fresh --preset "$p"`.
- Missing baseline — verify `git -C "$VCPKG_ROOT" rev-parse HEAD` matches the baseline. Use the specified Git checkout with its .git directory intact.
- Compiler missing on Windows — reopen an x64 developer shell. Use a fresh configure after changing compiler.
- A tests-off build still requires nlohmann-json through the manifest.
- For local formatting, install clang-format 18.1.8 and run `bash tools/format.sh` from the root.
