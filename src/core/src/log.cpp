#include "terra/core/log.h"
#include <cstdarg>
#include <cstdio>
#include <mutex>
namespace terra {
namespace {
struct Sink {
    LogCallback fn{};
    void* user{};
    LogLevel minimum{};
};

struct Registry {
    std::mutex lock;
    Sink sink;
};

Registry& registry() {
    static Registry r;
    return r;
}
} // namespace
void set_log_callback(LogCallback fn, void* user, LogLevel minimum) noexcept {
    auto& r = registry();
    std::lock_guard guard(r.lock);
    r.sink = {fn, user, minimum};
}

void log_message(LogLevel level, const char* category, const char* fmt, ...) noexcept {
    Sink sink;
    {
        auto& r = registry();
        std::lock_guard guard(r.lock);
        sink = r.sink;
    }
    if (!sink.fn || level < sink.minimum)
        return;
    char text[1024]{};
    std::va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    sink.fn(level, category, n < 0 ? "format error" : text, sink.user);
}

} // namespace terra
