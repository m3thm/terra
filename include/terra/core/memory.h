#pragma once
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace terra {
struct Allocator {
    void* (*alloc)(std::size_t, std::size_t, void*);
    void (*free)(void*, std::size_t, std::size_t, void*);
    void* user;
};

Allocator default_allocator() noexcept;
bool set_allocator(Allocator a) noexcept;

namespace detail {
void* allocate(std::size_t size, std::size_t align) noexcept;
void release(void* p, std::size_t size, std::size_t align) noexcept;
} // namespace detail

template <class T, std::size_t MinAlign = 1> struct StlAllocator {
    using value_type = T;
    template <class U> struct rebind {
        using other = StlAllocator<U, MinAlign>;
    };

    static_assert(std::has_single_bit(MinAlign));
    static constexpr std::size_t kAlign = alignof(T) > MinAlign ? alignof(T) : MinAlign;
    StlAllocator() noexcept = default;
    template <class U> StlAllocator(const StlAllocator<U, MinAlign>&) noexcept {}
    [[nodiscard]] T* allocate(std::size_t n) noexcept {
        if (n > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(T))
            std::abort();
        return static_cast<T*>(detail::allocate(n * sizeof(T), kAlign));
    }

    void deallocate(T* p, std::size_t n) noexcept {
        detail::release(p, n * sizeof(T), kAlign);
    }

    template <class U> bool operator==(const StlAllocator<U, MinAlign>&) const noexcept {
        return true;
    }
};

template <class T> class Buffer {
    std::vector<T, StlAllocator<T, 64>> data_;
    static std::size_t checked(std::size_t n) noexcept {
        if (n > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(T))
            std::abort();
        return n;
    }

  public:
    explicit Buffer(std::size_t n) noexcept : data_(checked(n)) {}
    Buffer(Buffer&&) noexcept = default;
    Buffer& operator=(Buffer&&) noexcept = default;
    std::span<T> span() & noexcept {
        return data_;
    }
    std::span<const T> span() const & noexcept {
        return data_;
    }
    std::span<T> span() && = delete;
    std::span<const T> span() const && = delete;
};

class Arena {
    Buffer<std::byte> storage_;
    std::size_t used_ = 0;

  public:
    explicit Arena(std::size_t n) noexcept : storage_(n) {}
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    void reset() noexcept {
        used_ = 0;
    }
    void* try_allocate(std::size_t n, std::size_t align = alignof(std::max_align_t)) noexcept {
        auto data = storage_.span();
        auto space = data.size() - used_;
        if (!n || n > space || !std::has_single_bit(align) || align > 64)
            return nullptr;
        void* p = data.data() + used_;
        if (!std::align(align, n, p, space))
            return nullptr;
        used_ = data.size() - space + n;
        return p;
    }
    void* allocate(std::size_t n, std::size_t align = alignof(std::max_align_t)) noexcept {
        void* p = try_allocate(n, align);
        if (n && !p)
            std::abort();
        return p;
    }
};
} // namespace terra
