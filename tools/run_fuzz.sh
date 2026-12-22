#!/usr/bin/env bash
set -euo pipefail
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
cmake --preset linux-clang-release -B build/fuzz -DTERRA_BUILD_TESTS=OFF \
    -DTERRA_FUZZ=ON -DTERRA_SANITIZE=address+undefined -DTERRA_WARNINGS_AS_ERRORS=ON
cmake --build build/fuzz --target terra_fuzz_config terra_fuzz_bytes
mkdir -p build/fuzz/{config,bytes,failures}
cp examples/minimal.terra.json build/fuzz/config/minimal
echo '{"schema_version":1,"demo":{"size":2},"samples":[0.1,-0.0]}' > build/fuzz/config/migration
echo '{"schema_version":3,/*test*/"demo":{"count":1.5},"mode":"c"}' > build/fuzz/config/errors
printf '\002\003abc\000\200\001\001\377\001' > build/fuzz/bytes/mixed
for area in config bytes; do
    "build/fuzz/terra_fuzz_$area" "build/fuzz/$area" -max_len=4096 \
        -timeout=10 -max_total_time="${FUZZ_SECONDS:-120}" -artifact_prefix=build/fuzz/failures/
done
