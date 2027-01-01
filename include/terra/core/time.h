#pragma once
#include <chrono>
#include <cstdint>
namespace terra {
inline std::int64_t now_ns() noexcept {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

class Stopwatch {
    std::int64_t start_ = now_ns();

  public:
    void reset() noexcept {
        start_ = now_ns();
    }
    std::int64_t elapsed_ns() const noexcept {
        return now_ns() - start_;
    }
};
} // namespace terra
