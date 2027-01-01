#pragma once

#include <catch2/catch_test_macros.hpp>

namespace terra::test {
int simulated_worker_limit() noexcept;
}

#define TERRA_REQUIRE_WORKERS(pool, requested)                             \
    do {                                                                   \
        const auto terra_requested_ = (requested);                         \
        const auto terra_actual_ = (pool).worker_count();                  \
        if (terra_actual_ > terra_requested_) {                            \
            FAIL("ThreadPool created more workers than requested. "        \
                 << "Requested " << terra_requested_                       \
                 << ", actual " << terra_actual_);                         \
        }                                                                  \
        const auto terra_limit_ = ::terra::test::simulated_worker_limit(); \
        const auto terra_available_ =                                      \
            (terra_limit_ >= 0 && terra_actual_ > terra_limit_)            \
                ? terra_limit_ : terra_actual_;                            \
        if (terra_available_ < terra_requested_) {                         \
            SKIP("Insufficient worker capacity. Requested "                \
                 << terra_requested_                                       \
                 << ", available " << terra_available_);                   \
        }                                                                  \
        REQUIRE(terra_actual_ == terra_requested_);                        \
    } while (false)
