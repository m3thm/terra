#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=${1:-${TERRA_SOURCE_ROOT:-$(cd "$script_dir/../.." && pwd)}}
for required in CMakeLists.txt src/CMakeLists.txt tests/fuzz/bytes.cpp; do
    [[ -f "$root/$required" ]] || { echo "Missing $required under $root" >&2; exit 1; }
done
build=${TERRA_BUILD_ROOT:-"$root/build"}/fuzz
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
cmake -S "$root" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DTERRA_CORE_BUILD_TESTS=OFF \
    -DTERRA_CORE_BUILD_FUZZ=ON \
    -DTERRA_CORE_SANITIZE=address+undefined \
    -DTERRA_CORE_WARNINGS_AS_ERRORS=ON
cmake --build "$build" --target terra_fuzz_bytes
mkdir -p "$build"/{bytes,failures}
printf '\002\003abc\000\200\001\001\377\001' > "$build/bytes/mixed"
"$build/terra_fuzz_bytes" "$build/bytes" -max_len=4096 \
    -timeout=10 -max_total_time="${FUZZ_SECONDS:-120}" -artifact_prefix="$build/failures/"
