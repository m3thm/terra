#include "terra/core/log.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

namespace {
struct Context {
    std::binary_semaphore entered{0};
    std::binary_semaphore release{0};
    std::vector<std::string> messages;
};

void paused(terra::LogLevel, const char* category, const char* message, void* user) {
    auto& context = *static_cast<Context*>(user);
    context.messages.emplace_back(std::string(category) + ":" + message);
    context.entered.release();
    context.release.acquire();
}

void replacement(terra::LogLevel, const char* category, const char* message, void* user) {
    auto& context = *static_cast<Context*>(user);
    context.messages.emplace_back(std::string(category) + ":" + message);
}
} // namespace

TEST_CASE("core/log/sink_lifetime", "[unit]") {
    auto first = std::make_unique<Context>();
    auto second = std::make_unique<Context>();

    terra::set_log_callback(paused, first.get(), terra::LogLevel::Trace);
    std::thread worker([] {
        terra::log_message(terra::LogLevel::Info, "lifetime", "first");
    });

    first->entered.acquire();
    terra::set_log_callback(replacement, second.get(), terra::LogLevel::Trace);
    terra::log_message(terra::LogLevel::Info, "lifetime", "second");
    const bool second_ok =
        second->messages.size() == 1 && second->messages[0] == "lifetime:second";

    first->release.release();
    worker.join();
    terra::set_log_callback(nullptr);

    const bool first_ok =
        first->messages.size() == 1 && first->messages[0] == "lifetime:first";
    first.reset();
    second.reset();

    CHECK(first_ok);
    CHECK(second_ok);
}
