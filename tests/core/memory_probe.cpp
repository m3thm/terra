#include "terra/core/assert.h"
#include "terra/core/bytes.h"
#include "terra/core/fp_env.h"
#include "terra/noise/fractal.h"
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <string_view>

#if defined(_MSC_VER)
#include <stdlib.h>
#endif

using namespace terra;

namespace {
struct Counts {
    std::size_t allocs{}, frees{}, bytes{};
};
void* counted(std::size_t n, std::size_t align, void* user) {
    auto& c = *static_cast<Counts*>(user);
    ++c.allocs;
    c.bytes += n;
    return default_allocator().alloc(n, align, nullptr);
}
void released(void* p, std::size_t n, std::size_t align, void* user) {
    auto& c = *static_cast<Counts*>(user);
    ++c.frees;
    c.bytes -= n;
    default_allocator().free(p, n, align, nullptr);
}
void expected_abort(int) {
    std::_Exit(0);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const std::string_view mode = argv[1];
    if (mode == "custom") {
        static Counts counts;
        const Allocator host{counted, released, &counts};
        if (set_allocator({}) || !set_allocator(host) || set_allocator(host))
            return 3;
        {
            Buffer<int> b(8);
            Arena arena(128);
            ByteWriter writer;
            writer.put_u64(9);
            if (!arena.allocate(64, 64) || b.span().size() != 8)
                return 4;
        }
        return counts.allocs >= 3 && counts.allocs == counts.frees && counts.bytes == 0 ? 0 : 5;
    }
    if (mode == "noise") {
        static Counts counts;
        const Allocator host{counted, released, &counts};
        if (!set_allocator(host))
            return 10;
        const FpEnvGuard guard;
        constexpr noise::FractalParams params{1024.0, 8, 0.5};
        const auto checked = noise::validate(params);
        if (!checked.has_value())
            return 11;
        const auto prepared = noise::prepare3(42, params, 0.0, 2048.0);
        if (!prepared.has_value())
            return 12;
        const auto fbm = prepared.value().fbm({12.5, -3.25, 7.75});
        const auto ridged = prepared.value().ridged({12.5, -3.25, 7.75});
        if (!std::isfinite(fbm.value) || !std::isfinite(fbm.grad.x) || !std::isfinite(fbm.grad.y) ||
            !std::isfinite(fbm.grad.z) || !std::isfinite(ridged.value) ||
            !std::isfinite(ridged.grad.x) || !std::isfinite(ridged.grad.y) ||
            !std::isfinite(ridged.grad.z))
            return 13;
        constexpr noise::WarpParams warp{{512.0, 4, 0.5}, 20.0};
        if (!noise::validate(warp).has_value())
            return 15;
        const auto prepared_warp = noise::prepare_warp3(42, params, warp, 0.0, 2048.0);
        if (!prepared_warp.has_value())
            return 16;
        const auto warped = prepared_warp.value().warped({12.5, -3.25, 7.75});
        if (!std::isfinite(warped.value) || !std::isfinite(warped.grad.x) ||
            !std::isfinite(warped.grad.y) || !std::isfinite(warped.grad.z))
            return 17;
        return counts.allocs == 0 && counts.frees == 0 && counts.bytes == 0 ? 0 : 14;
    }
#ifdef NDEBUG
    if (mode == "assertion") {
        int calls = 0;
        TERRA_ASSERT(++calls == 1, "must compile out");
        return calls == 0 ? 0 : 9;
    }
#endif
#if defined(_MSC_VER) && defined(_DEBUG)
    // Suppress CRT dialogs during intentional abort tests.
    _set_abort_behavior(0, _WRITE_ABORT_MSG);
#endif
    if (std::signal(SIGABRT, expected_abort) == SIG_ERR)
        return 6;
    if (mode == "overflow") {
        auto* p = StlAllocator<std::uint64_t>{}.allocate(SIZE_MAX);
        (void)p;
    } else if (mode == "oom") {
        auto host = default_allocator();
        host.alloc = [](std::size_t, std::size_t, void*) -> void* { return nullptr; };
        if (!set_allocator(host))
            return 7;
        Buffer<int> b(1);
        (void)b;
    } else if (mode == "assertion") {
        TERRA_ASSERT(false, "expected Debug assertion");
    } else if (mode == "warp_bounds") {
        const FpEnvGuard guard;
        constexpr noise::FractalParams base_params{1024.0, 2, 0.5};
        constexpr noise::WarpParams warp{{512.0, 2, 0.5}, 10.0};
        const auto prepared = noise::prepare_warp3(42, base_params, warp, 0.0, 100.0);
        if (!prepared.has_value())
            return 15;
        (void)prepared.value().warped({100.25, 0.0, 0.0});
        return 16;
    }

    return 8;
}
