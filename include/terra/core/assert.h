#pragma once
#include "terra/core/error.h"
#include "terra/core/log.h"

namespace terra::detail {
[[noreturn]] inline void fail(const char* file, int line, const char* message) noexcept {
    TERRA_LOG_ERROR("assert", "%s:%d: %s", file, line, message);
    std::abort();
}
} // namespace terra::detail

#ifndef NDEBUG
#define TERRA_ASSERT(cond, msg)                                                                    \
    do {                                                                                           \
        if (!(cond))                                                                               \
            ::terra::detail::fail(__FILE__, __LINE__, msg);                                        \
    } while (false)
#else
#define TERRA_ASSERT(cond, msg) ((void)0)
#endif
#define TERRA_UNREACHABLE() ::terra::detail::fail(__FILE__, __LINE__, "unreachable")
