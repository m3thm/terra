#include <terra/core/parallel.h>
#include <atomic>
#include <cstdint>
#include <cstdio>

namespace {
void add_seven(void* raw) {
    static_cast<std::atomic<int>*>(raw)->fetch_add(
        7, std::memory_order_relaxed);
}

class CustomExecutor final : public terra::Executor {
  public:
    void submit(terra::TaskFn fn, void* ctx, int) override {
        submitted.fetch_add(1, std::memory_order_relaxed);
        fn(ctx);
    }
    int concurrency() const override {
        return 1;
    }
    std::atomic<int> submitted{0};
};
} // namespace

int main() {
    std::atomic<int> sum{0};

    terra::InlineExecutor inline_exec;
    terra::Executor& inline_base = inline_exec;
    inline_base.submit(add_seven, &sum);

    terra::ThreadPool pool(0);
    terra::Executor& pool_base = pool;
    pool_base.submit(add_seven, &sum);

    CustomExecutor custom;
    terra::Executor& custom_base = custom;
    custom_base.submit(add_seven, &sum);

    std::atomic<int> range_total{0};
    terra::parallel_for(
        custom_base, 0, 10, 2,
        [&](std::int64_t lo, std::int64_t hi) {
            range_total.fetch_add(
                static_cast<int>(hi - lo), std::memory_order_relaxed);
        });

#ifndef TERRA_PACKAGE_VIRTUAL_ONLY
    const bool rtti_ok =
        dynamic_cast<terra::ThreadPool*>(&pool_base) != nullptr &&
        dynamic_cast<terra::InlineExecutor*>(&inline_base) != nullptr;
#else
    const bool rtti_ok = true;
#endif

#if defined(TERRA_PACKAGE_VIRTUAL_ONLY)
    constexpr const char* mode = "virtual-only";
#else
    constexpr const char* mode = "default";
#endif

    const bool ok =
        sum.load(std::memory_order_relaxed) == 21 &&
        range_total.load(std::memory_order_relaxed) == 10 &&
        custom.submitted.load(std::memory_order_relaxed) >= 1 &&
        custom.concurrency() == 1 && rtti_ok;

    std::printf(
        "package executor mode=%s ok=%d sum=%d range=%d custom_submits=%d\n",
        mode,
        ok ? 1 : 0, sum.load(std::memory_order_relaxed),
        range_total.load(std::memory_order_relaxed),
        custom.submitted.load(std::memory_order_relaxed));
    return ok ? 0 : 1;
}
