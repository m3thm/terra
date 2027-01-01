#include "terra/core/bytes.h"
#include "terra/core/memory.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

using namespace terra;

namespace {
struct Counts {
    std::size_t allocs{};
    std::size_t frees{};
    std::size_t bytes{};
    bool failed{};
};

void* counted(std::size_t size, std::size_t align, void* user) {
    auto& c = *static_cast<Counts*>(user);
    void* p = default_allocator().alloc(size, align, nullptr);
    if (!p) {
        c.failed = true;
        return nullptr;
    }
    ++c.allocs;
    c.bytes += size;
    return p;
}

void released(void* p, std::size_t size, std::size_t align, void* user) {
    auto& c = *static_cast<Counts*>(user);
    ++c.frees;
    if (size > c.bytes)
        c.failed = true;
    else
        c.bytes -= size;
    default_allocator().free(p, size, align, nullptr);
}

int default_first() {
    Counts counts;
    const Allocator host{counted, released, &counts};

    {
        Buffer<int> buffer(16);
        Arena arena(64);
        ByteWriter writer;
        writer.put_u64(9);
        if (buffer.span().size() != 16 || !arena.try_allocate(8) ||
            writer.bytes().size() != 8)
            return 4;
    }
    if (set_allocator(host))
        return 3;
    if (counts.allocs != 0 || counts.frees != 0 || counts.bytes != 0)
        return 5;

    // Default allocations continue to work after the rejected replacement.
    {
        Buffer<std::uint64_t> late(4);
        late.span()[0] = 3;
        if (late.span()[0] != 3)
            return 6;
    }
    return 0;
}

int custom_first() {
    Counts counts;
    const Allocator host{counted, released, &counts};
    if (set_allocator({}) || !set_allocator(host) || set_allocator(host))
        return 3;

    {
        Buffer<int> buffer(32);
        Arena arena(256);
        ByteWriter writer;
        writer.put_u64(7);
        if (buffer.span().size() != 32 || !arena.try_allocate(64, 64) ||
            writer.bytes().size() != 8)
            return 4;
    }
    if (counts.allocs < 3 || counts.allocs != counts.frees || counts.bytes != 0 ||
        counts.failed)
        return 5;

    // Final destruction after the custom allocator has been frozen in place.
    {
        Buffer<std::uint64_t> late(4);
        late.span()[0] = 5;
    }
    if (counts.allocs != counts.frees || counts.bytes != 0 || counts.failed)
        return 6;
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const std::string_view mode = argv[1];
    if (mode == "default-first")
        return default_first();
    if (mode == "custom-first")
        return custom_first();
    return 2;
}
