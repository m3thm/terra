#include "terra/core/memory.h"
#include <mutex>
#if defined(_WIN32)
#include <malloc.h>
#endif
namespace terra {
namespace {
void* system_alloc(std::size_t size, std::size_t align, void*) {
    if (align < sizeof(void*))
        align = sizeof(void*);
#if defined(_WIN32)
    return _aligned_malloc(size, align);
#else
    void* p = nullptr;
    return posix_memalign(&p, align, size) == 0 ? p : nullptr;
#endif
}

void system_free(void* p, std::size_t, std::size_t, void*) {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}

struct State {
    std::mutex lock;
    Allocator active = default_allocator();
    bool frozen = false;
};

State& state() {
    static State s;
    return s;
}

const Allocator& current() {
    static const Allocator selected = [] {
        auto& s = state();
        std::lock_guard guard(s.lock);
        s.frozen = true;
        return s.active;
    }();
    return selected;
}
} // namespace

Allocator default_allocator() noexcept {
    return {system_alloc, system_free, nullptr};
}

bool set_allocator(Allocator a) noexcept {
    auto& s = state();
    std::lock_guard guard(s.lock);
    if (s.frozen || !a.alloc || !a.free)
        return false;
    s.active = a;
    s.frozen = true;
    return true;
}

void* detail::allocate(std::size_t size, std::size_t align) noexcept {
    if (!size)
        return nullptr;
    const auto& a = current();
    void* p = a.alloc(size, align, a.user);
    if (!p)
        std::abort();
    return p;
}

void detail::release(void* p, std::size_t size, std::size_t align) noexcept {
    if (p) {
        const auto& a = current();
        a.free(p, size, align, a.user);
    }
}
} // namespace terra
