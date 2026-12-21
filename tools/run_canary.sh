#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
src=(src/core/src/fp_env.cpp tests/canary/main.cpp)
check() {
    local expected=$1 rc=0
    shift
    echo "Testing $*"
    "${CXX:-c++}" -std=c++20 -O2 -Isrc/core/include "${src[@]}" "$@" -o "$tmp/probe"
    "$tmp/probe" || rc=$?
    [[ $rc == "$expected" || ($expected == fast && ($rc == 41 || $rc == 42)) ]] ||
        { echo "Unexpected result $rc (expected $expected)"; exit 1; }
}
check 0 -fno-fast-math -ffp-contract=off
extra=()
if [[ $(uname -m) == x86_64 ]]; then
    if ! grep -qw fma /proc/cpuinfo 2>/dev/null &&
       ! sysctl -n machdep.cpu.features 2>/dev/null | grep -qw FMA; then
        echo 'FMA hardware needed for contraction test'; exit 2
    fi
    extra=(-mfma)
fi
check 41 "${extra[@]}" -ffp-contract=fast
check fast -ffast-math
