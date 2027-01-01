#include "terra/core/fp_env.h"
#include <cstdio>

int main() {
    const auto r = terra::fp_selftest();
    std::printf("separate_ops=%d safe_build=%d ok=%d\n", r.separate_ops, r.safe_build, r.ok());
    if (!r.separate_ops) {
        return 41;
    }
    if (!r.safe_build) {
        return 42;
    }
    return r.ok() ? 0 : 1;
}
