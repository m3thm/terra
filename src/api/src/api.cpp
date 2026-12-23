#include "terra/core/bytes.h"
#include "terra/core/fp_env.h"
#include "terra/core/generator_version.h"
#include "terra/core/log.h"
#include "terra/core/rng.h"
#include "terra/core/version.h"
#include "terra/terra.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

namespace {
terra::Hash128 fingerprint() {
    terra::ByteWriter bytes(terra::ByteForm::Canonical);
    terra::SplitMix64 rng(42);
    for (std::int64_t i = 1; i <= 8; ++i) {
        const double x = static_cast<double>(i) * 0.125;
        bytes.put_f64(terra::math::sin(x));
        bytes.put_f64(terra::math::log(x));
        bytes.put_u64(terra::hash_cell(17, i, -i, 3));
        bytes.put_u64(rng.next_u64());
    }
    return terra::content_hash(bytes.bytes());
}
constexpr terra::Hash128 expected{0xd96251b378b1a4dbULL, 0x091660de55dc3713ULL};
} // namespace

extern "C" {
const char* terra_version_string(void) {
    return terra::library_version();
}
uint32_t terra_abi_version(void) {
    return TERRA_ABI_VERSION;
}
uint32_t terra_generator_version(void) {
    return terra::kGeneratorVersion;
}
const char* terra_status_string(terra_status status) {
    switch (status) {
    case TERRA_OK:
        return "OK";
    case TERRA_ERR_INVALID_ARGUMENT:
        return "invalid argument";
    case TERRA_ERR_OUT_OF_RANGE:
        return "out of range";
    case TERRA_ERR_OUT_OF_MEMORY:
        return "out of memory";
    case TERRA_ERR_IO:
        return "I/O error";
    case TERRA_ERR_PARSE:
        return "parse error";
    case TERRA_ERR_UNSUPPORTED:
        return "unsupported";
    case TERRA_ERR_CANCELLED:
        return "cancelled";
    case TERRA_ERR_VERSION_MISMATCH:
        return "version mismatch";
    case TERRA_ERR_CORRUPT:
        return "corrupt data";
    case TERRA_ERR_INTERNAL:
        return "internal error";
    default:
        return "unknown status";
    }
}
terra_status terra_set_allocator(const terra_allocator* a) {
    if (!a || a->struct_size < sizeof(terra_allocator) || !a->alloc || !a->free)
        return TERRA_ERR_INVALID_ARGUMENT;
    return terra::set_allocator({a->alloc, a->free, a->user}) ? TERRA_OK
                                                              : TERRA_ERR_INVALID_ARGUMENT;
}
void terra_set_log_callback(terra_log_fn fn, void* user) {
    terra::set_integer_log_callback(fn, user);
}
terra_status terra_selftest(char* buf, size_t cap) {
    if (!buf && cap)
        return TERRA_ERR_INVALID_ARGUMENT;
    if (cap)
        buf[0] = '\0';
    try {
        const auto r = terra::fp_selftest();
        char report[320]{};
        bool golden = false;
        {
            terra::FpEnvGuard guard;
            golden = fingerprint() == expected;
        }
        const bool ok = r.ok() && golden;
        const int n = std::snprintf(report, sizeof report,
                                    "%s host=%s control=%d separate=%d subnormals=%d nearest=%d "
                                    "precision=%d roots=%d strict=%d golden=%d",
                                    ok ? "PASS" : "FAIL", r.incoming.ok() ? "default" : "adjusted",
                                    r.control, r.separate_ops, r.subnormals, r.nearest, r.precision,
                                    r.roots, r.safe_build, golden);
        if (n < 0 || static_cast<size_t>(n) >= sizeof report)
            return TERRA_ERR_INTERNAL;
        if (cap) {
            const auto count = std::min(cap - 1, static_cast<size_t>(n));
            std::memcpy(buf, report, count);
            buf[count] = '\0';
        }
        terra::log_message(ok ? terra::LogLevel::Info : terra::LogLevel::Error, "selftest", "%s",
                           report);
        return ok ? TERRA_OK : TERRA_ERR_CORRUPT;
    } catch (const std::bad_alloc&) {
        return TERRA_ERR_OUT_OF_MEMORY;
    } catch (...) {
        return TERRA_ERR_INTERNAL;
    }
}
}
