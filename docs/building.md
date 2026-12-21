# Build Terra · F0

## 1. Prepare your tools

Use a path without unusual shell characters. Install Git, CMake 3.25 or newer, Ninja and a C++20 compiler. Internet access is needed for the first dependency install.

**Windows x64** — Install Visual Studio 2022 with Desktop development with C++, MSVC v143, a Windows SDK and C++ CMake tools for Windows. Install Git for Windows. Open Developer PowerShell for VS 2022 targeting x64. Check `cl`, `git --version`, `cmake --version` and `ninja --version`. If needed use the x64 Native Tools prompt and launch PowerShell there.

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

For the initial empty repository, extract the archive directly into that clone. Verify that terra/CMakeLists.txt and terra/.github/workflows/ci.yml exist. Keep .git intact. Once the first commit is published, cloning alone is enough.

## 3. Install vcpkg alongside terra

From the **parent** of terra, run the following once. Use a separate directory if that name already exists.

```sh
git clone --branch 2025.06.13 --depth 1 https://github.com/microsoft/vcpkg.git terra-vcpkg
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

Expect one passing test named core/version/metadata. Change the suffix from debug to release and repeat all three commands. For example, use `$p = "windows-msvc-release"` or `p=linux-gcc-release`. On macOS use `p=macos-clang-release`.

Run `cmake --list-presets` to see other configurations. Each preset has its own build directory. Reconfigure after commits to update the Git description. Before the first commit, the revision is recorded as unknown.

## 5. Publish the initial files

Review staged paths carefully. Exclude credentials, local settings, dependency checkouts and build outputs.

```sh
git add .
git diff --cached --stat
git commit -m "Bootstrap Terra core, build presets and cross-platform CI"
git push -u origin HEAD:main
```

Open https://github.com/m3thm/terra/actions and check Terra CI. F0 needs all eight build-test combinations and the format check to pass.

## Troubleshooting

- Missing toolchain file — check VCPKG_ROOT points to the directory containing scripts/buildsystems/vcpkg.cmake. Retry with `cmake --fresh --preset "$p"`.
- Missing baseline — verify `git -C "$VCPKG_ROOT" rev-parse HEAD` matches the baseline. Use the specified Git checkout with its .git directory intact.
- Compiler missing on Windows — reopen an x64 developer shell. Use a fresh configure after changing compiler.
- To isolate build problems without dependencies, run `cmake -S . -B build/core -G Ninja -DTERRA_BUILD_TESTS=OFF` followed by `cmake --build build/core`. This checks only the library.
- For local formatting, install clang-format 18.1.8 and run `bash tools/format.sh` from the root.
