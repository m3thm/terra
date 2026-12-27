#pragma once
#include "terra/core/bytes.h"
#include "terra/core/hash.h"
#include <string>
#include <utility>
#include <vector>

namespace terra::test {
class GoldenRecorder {
    std::string name_;
    Hasher128 stream_;
    ByteWriter pending_{ByteForm::Canonical};
    void flush() {
        if (pending_.bytes().empty())
            return;
        stream_.update(pending_.bytes());
        pending_ = ByteWriter(ByteForm::Canonical);
    }

    void drain() {
        if (pending_.bytes().size() >= 4096)
            flush();
    }

  public:
    explicit GoldenRecorder(std::string name) : name_(std::move(name)) {}
    void add_f64(double x) {
        pending_.put_f64(x);
        drain();
    }

    void add_f32(float x) {
        pending_.put_f32(x);
        drain();
    }

    void add_u64(std::uint64_t x) {
        pending_.put_u64(x);
        drain();
    }

    void add_bytes(std::span<const std::byte> data) {
        flush();
        stream_.update(data);
    }

    Hash128 digest() {
        flush();
        return stream_.digest();
    }

    std::string finish(std::string_view description) {
        return name_ + "  " + to_hex(digest()) + "  # " + std::string(description) + "\n";
    }
};

std::vector<std::string> math_sweeps(bool nightly);
std::vector<std::string> noise_sweeps();
std::string decimal_sweep();
std::string config_sweep();
std::string parallel_sweep();
std::string algebra_sweep();
std::string hash_sweep();
std::string counter_sweep();
std::string helpers_sweep();
std::string splitmix_sweep();
std::string xoshiro_sweep();
} // namespace terra::test
