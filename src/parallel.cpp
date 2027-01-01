#include "terra/core/parallel.h"
#include <system_error>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace terra {
namespace {
void name_worker() noexcept {
#if defined(_WIN32)
    (void)SetThreadDescription(GetCurrentThread(), L"Terra worker");
#elif defined(__APPLE__)
    (void)pthread_setname_np("Terra worker");
#else
    (void)pthread_setname_np(pthread_self(), "Terra worker");
#endif
}

void execute(TaskFn fn, void* ctx) noexcept {
    const FpEnvGuard guard;
    fn(ctx);
}
} // namespace

void InlineExecutor::submit(TaskFn fn, void* ctx, int) noexcept {
    execute(fn, ctx);
}

ThreadPool::ThreadPool(int workers, WorkerHook hook, void* ctx) noexcept {
    if (workers < 0)
        std::abort();
    // Publish the actual count before the first hook can use the pool.
    std::lock_guard lock(mutex_);
    workers_.reserve(static_cast<std::size_t>(workers));
    for (int i = 0; i < workers; ++i) {
        try {
            workers_.emplace_back([this, i, hook, ctx]() noexcept { worker(i, hook, ctx); });
        } catch (const std::system_error&) {
            // OS thread limit. Keep the workers that started, including zero.
            break;
        }
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    ready_.notify_all();
    for (auto& thread : workers_)
        thread.join();
}

void ThreadPool::worker(int index, WorkerHook hook, void* ctx) noexcept {
    { std::lock_guard started(mutex_); }
    name_worker();
    if (hook) {
        const FpEnvGuard guard;
        hook(index, ctx);
    }
    for (;;) {
        Job job{};
        {
            std::unique_lock lock(mutex_);
            ready_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty())
                return;
            job = queue_.top();
            queue_.pop();
        }
        execute(job.fn, job.ctx);
    }
}

void ThreadPool::submit(TaskFn fn, void* ctx, int priority) noexcept {
    if (workers_.empty()) {
        execute(fn, ctx);
        return;
    }
    {
        std::lock_guard lock(mutex_);
        if (queue_.empty())
            next_ = 0;
        if (next_ == std::numeric_limits<std::uint64_t>::max())
            std::abort();
        queue_.push(Job{fn, ctx, priority, next_++});
    }
    ready_.notify_one();
}

bool ThreadPool::try_run_one() noexcept {
    Job job{};
    {
        std::lock_guard lock(mutex_);
        if (queue_.empty())
            return false;
        job = queue_.top();
        queue_.pop();
    }
    execute(job.fn, job.ctx);
    return true;
}

void TaskGroup::add(std::size_t count) noexcept {
    std::lock_guard lock(mutex_);
    if (count > std::numeric_limits<std::size_t>::max() - pending_)
        std::abort();
    pending_ += count;
}

void TaskGroup::finish() noexcept {
    std::lock_guard lock(mutex_);
    // Keep the mutex until after notification. The waiter can destroy this group.
    if (--pending_ == 0)
        done_.notify_all();
}

void TaskGroup::invoke(void* raw) noexcept {
    auto* entry = static_cast<Entry*>(raw);
    const Entry copy = *entry;
    if (copy.owned) {
        std::destroy_at(entry);
        StlAllocator<Entry>{}.deallocate(entry, 1);
    }
    // Also covers calls made by a host executor without a Terra FP guard.
    execute(copy.fn, copy.ctx);
    copy.group->finish();
}

void TaskGroup::submit(TaskFn fn, void* ctx, int priority) noexcept {
    auto* entry = StlAllocator<Entry>{}.allocate(1);
    std::construct_at(entry, Entry{this, fn, ctx, true});
    add(1);
    executor_.submit(invoke, entry, priority);
}

void TaskGroup::wait() noexcept {
    std::unique_lock lock(mutex_);
    while (pending_ != 0) {
        lock.unlock();
        const bool helped = executor_.try_run_one();
        lock.lock();
        if (!helped)
            done_.wait(lock, [this] { return pending_ == 0; });
    }
}

void TaskGroup::run(Executor& executor, std::size_t count, TaskFn fn, void* ctx) noexcept {
    TaskGroup group(executor);
    Entry entry{&group, fn, ctx, false};
    group.add(count);
    for (std::size_t i = 0; i < count; ++i)
        executor.submit(invoke, &entry, 0);
    group.wait();
}
} // namespace terra
