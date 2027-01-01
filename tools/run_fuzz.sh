#!/usr/bin/env bash
set -euo pipefail
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
cmake -S . -B build/fuzz -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DTERRA_CORE_BUILD_TESTS=OFF \
    -DTERRA_CORE_BUILD_FUZZ=ON \
    -DTERRA_CORE_SANITIZE=address+undefined \
    -DTERRA_CORE_WARNINGS_AS_ERRORS=ON
cmake --build build/fuzz --target terra_fuzz_bytes
mkdir -p build/fuzz/{bytes,failures}
printf '\002\003abc\000\200\001\001\377\001' > build/fuzz/bytes/mixed
"build/fuzz/terra_fuzz_bytes" build/fuzz/bytes -max_len=4096 \
    -timeout=10 -max_total_time="${FUZZ_SECONDS:-120}" -artifact_prefix=build/fuzz/failures/
