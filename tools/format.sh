#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
find src include tests bench fuzz -type f \( -name '*.cpp' -o -name '*.h' \) -exec clang-format -i {} +
