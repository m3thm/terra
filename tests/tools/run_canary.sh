#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=${1:-${TERRA_SOURCE_ROOT:-$(cd "$script_dir/../.." && pwd)}}
for required in include/terra/core/fp_env.h src/fp_env.cpp tests/tools/canary/main.cpp; do
    [[ -f "$root/$required" ]] || { echo "Missing $required under $root" >&2; exit 1; }
done
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
src=("$root/src/fp_env.cpp" "$root/tests/tools/canary/main.cpp")
check() {
    local expected=$1 rc=0
    shift
    echo "Testing $*"
    "${CXX:-c++}" -std=c++20 -O2 -I"$root/include" "${src[@]}" "$@" -o "$tmp/probe"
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
