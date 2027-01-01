#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=${1:-${TERRA_SOURCE_ROOT:-$(cd "$script_dir/../.." && pwd)}}
for required in CMakeLists.txt include/terra/core src/CMakeLists.txt src/cmake/TerraModule.cmake tests/CMakeLists.txt; do
    [[ -e "$root/$required" ]] || { echo "Missing $required under $root" >&2; exit 1; }
done
cd "$root"
find include/terra/core src tests -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) \
    ! -path 'src/api/*' ! -path 'src/config/*' \
    ! -path 'tests/api/*' ! -path 'tests/config/*' \
    ! -path 'tests/tools/lint_fixtures/*' \
    -exec clang-format -i {} +
