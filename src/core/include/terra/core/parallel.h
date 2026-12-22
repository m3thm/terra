#pragma once
#include "terra/core/fp_env.h"
#include "terra/core/memory.h"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <optional>
#include <queue>
#include <thread>
#include <utility>
#include <vector>

namespace terra {
using TaskFn = void (*)(void*);
using WorkerHook = void (*)(int index, void* ctx);

// Submit exactly once. A borrowed context must live through completion.
// A bounded host executor must support helping or guarantee nested progress.
class Executor {
  public:
    virtual void submit(TaskFn fn, void* ctx, int priority = 0) = 0;
    virtual int concurrency() const = 0;
    virtual bool try_run_one() {
        return false;
    }
    virtual ~Executor() = default;
};

class InlineExecutor final : public Executor {
  public:
    void submit(TaskFn fn, void* ctx, int priority = 0) noexcept override;
    int concurrency() const noexcept override {
        return 1;
    }
};

class ThreadPool final : public Executor {
    struct Job {
        TaskFn fn;
        void* ctx;
        int priority;
        std::uint64_t sequence;
        bool operator<(const Job& other) const noexcept {
            return priority != other.priority ? priority < other.priority
                                              : sequence > other.sequence;
        }
    };
    using Jobs = std::vector<Job, StlAllocator<Job>>;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::priority_queue<Job, Jobs> queue_;
    std::uint64_t next_ = 0;
    bool stopping_ = false;
    std::vector<std::thread, StlAllocator<std::thread>> workers_;
    void worker(int index, WorkerHook hook, void* ctx) noexcept;

  public:
    explicit ThreadPool(int workers, WorkerHook hook = nullptr, void* ctx = nullptr) noexcept;
    ~ThreadPool() override;
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    int worker_count() const noexcept {
        return static_cast<int>(workers_.size());
    }
    int concurrency() const noexcept override {
        return workers_.empty() ? 1 : worker_count();
    }
    void submit(TaskFn fn, void* ctx, int priority = 0) noexcept override;
    bool try_run_one() noexcept override;
};

class CancelToken {
    std::atomic<bool> cancelled_{false};

  public:
    void request() noexcept {
        cancelled_.store(true, std::memory_order_release);
    }
    bool requested() const noexcept {
        return cancelled_.load(std::memory_order_acquire);
    }
};

// One owner submits, then waits. No submission during wait. Never wait on your own group.
class TaskGroup {
    struct Entry {
        TaskGroup* group;
        TaskFn fn;
        void* ctx;
        bool owned;
    };
    Executor& executor_;
    std::mutex mutex_;
    std::condition_variable done_;
    std::size_t pending_ = 0;
    static void invoke(void* raw) noexcept;
    void add(std::size_t count) noexcept;
    void finish() noexcept;

  public:
    explicit TaskGroup(Executor& executor) noexcept : executor_(executor) {}
    ~TaskGroup() {
        wait();
    }
    TaskGroup(const TaskGroup&) = delete;
    TaskGroup& operator=(const TaskGroup&) = delete;
    void submit(TaskFn fn, void* ctx, int priority = 0) noexcept;
    void wait() noexcept;
    // Synchronous batch. Every runner borrows the same immutable entry.
    static void run(Executor& executor, std::size_t count, TaskFn fn, void* ctx) noexcept;
};

namespace detail {
struct Blocks {
    std::uint64_t first, width, grain, count;
    Blocks(std::int64_t begin, std::int64_t end, std::int64_t step) noexcept
        : first(static_cast<std::uint64_t>(begin)),
          width(end > begin ? static_cast<std::uint64_t>(end) - first : 0),
          grain(static_cast<std::uint64_t>(step)), count(0) {
        if (step <= 0)
            std::abort();
        if (width != 0)
            count = 1 + (width - 1) / grain;
    }
    // Offsets fit even for [INT64_MIN, INT64_MAX). C++20 converts modulo 2^64.
    template <class F> void apply(std::uint64_t id, F& fn) const noexcept {
        const auto offset = id * grain;
        const auto size = width - offset < grain ? width - offset : grain;
        const auto start = first + offset;
        fn(id, static_cast<std::int64_t>(start), static_cast<std::int64_t>(start + size));
    }
};

template <class F>
void run_blocks(Executor& ex, const Blocks& blocks, F& fn, const CancelToken* token) noexcept {
    if (blocks.count == 0 || (token && token->requested()))
        return;
    const int capacity = ex.concurrency();
    const auto lanes = static_cast<std::uint64_t>(capacity > 0 ? capacity : 1);
    std::atomic<std::uint64_t> next{0};
    auto pump = [&]() noexcept {
        for (;;) {
            if (token && token->requested())
                return;
            // Saturating claim: a final unsuccessful request cannot wrap back to zero.
            auto id = next.load(std::memory_order_relaxed);
            do {
                if (id == blocks.count)
                    return;
            } while (!next.compare_exchange_weak(id, id + 1, std::memory_order_relaxed));
            // Passing this check admits a block. An admitted block may finish.
            if (token && token->requested())
                return;
            blocks.apply(id, fn);
        }
    };
    const auto n = lanes < blocks.count ? lanes : blocks.count;
    TaskGroup::run(
        ex, static_cast<std::size_t>(n),
        [](void* raw) noexcept { (*static_cast<decltype(pump)*>(raw))(); }, &pump);
}
} // namespace detail

template <class F>
void parallel_for(Executor& ex, std::int64_t begin, std::int64_t end, std::int64_t grain, F&& body,
                  const CancelToken* token) noexcept {
    const FpEnvGuard guard;
    auto apply = [&](std::uint64_t, std::int64_t lo, std::int64_t hi) noexcept { body(lo, hi); };
    detail::run_blocks(ex, detail::Blocks(begin, end, grain), apply, token);
}

template <class F>
void parallel_for(Executor& ex, std::int64_t begin, std::int64_t end, std::int64_t grain,
                  F&& body) noexcept {
    parallel_for(ex, begin, end, grain, std::forward<F>(body), nullptr);
}

template <class T, class Map, class Combine>
T parallel_reduce(Executor& ex, std::int64_t begin, std::int64_t end, std::int64_t grain,
                  T identity, Map&& map, Combine&& combine) noexcept {
    const FpEnvGuard guard;
    const detail::Blocks blocks(begin, end, grain);
    if (blocks.count == 0)
        return identity;
    using Slot = std::optional<T>;
    std::vector<Slot, StlAllocator<Slot>> slots;
    if (blocks.count > slots.max_size())
        std::abort();
    const auto n = static_cast<std::size_t>(blocks.count);
    slots.resize(n);
    auto write = [&](std::uint64_t id, std::int64_t lo, std::int64_t hi) noexcept {
        slots[static_cast<std::size_t>(id)].emplace(map(lo, hi));
    };
    detail::run_blocks(ex, blocks, write, nullptr);
    // Fixed left/right pairs. Carry the unmatched tail to the next level.
    for (std::size_t stride = 1; stride < n; stride *= 2) {
        for (std::size_t i = 0; i < n - stride; i += 2 * stride) {
            T merged = combine(std::move(*slots[i]), std::move(*slots[i + stride]));
            slots[i].emplace(std::move(merged));
        }
    }
    return std::move(*slots[0]);
}
} // namespace terra
