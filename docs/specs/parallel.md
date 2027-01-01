# Parallel execution

Internal C++20 API in `terra/core/parallel.h`. The owner chooses an executor. Terra never starts
a process-wide pool. Use a long-lived pool for multiple passes. All start hooks, allocators
and bodies that can run concurrently must be thread-safe. Callbacks must return normally.
Exceptions escaping a Terra task terminate the process. Allocation failure follows F2.

## Scheduling and lifetime

- `submit(fn, ctx, priority)` borrows a non-null function and its context. Keep the context
  alive until completion. Higher signed priority wins among queued jobs, then earlier
  insertion under the queue lock. Running jobs are never preempted. Completion order varies.
- `ThreadPool(n, hook, ctx)` requires n >= 0. A worker names itself on a best-effort basis
  and calls the optional hook once with its zero-based index and borrowed context.
  Keep that context alive through pool destruction. Hooks must not wait for other hooks.
  If OS thread creation reports a system error, retain the threads already created.
  Check worker_count() when the exact count matters. Zero uses the caller synchronously,
  like InlineExecutor. concurrency() is a positive scheduling hint, not a thread identifier.
- Each Terra task and hook runs under FpEnvGuard. The caller's reduction also has a guard.
  Keep the FP controls intact within callbacks. Multiple blocks can share one runner.
- One owner submits TaskGroup jobs and then calls wait(). Reuse after completion is allowed.
  The destructor waits too. The executor and job contexts must outlive the group.
  A waiting thread may run other queued tasks. Never wait on your own group or hold
  resources required by a task you could execute. Avoid cycles, unbounded recursion and
  blocking dependencies between sibling blocks. Use another group for nested work.
- Before destroying a pool, finish external submissions and waits. Destroy on its owner
  thread. Destruction drains pending jobs and joins the workers. Finish nested use before
  destruction. A host Executor must publish each submitted job safely, invoke it exactly
  once, and never retain the borrowed context after the call. Bounded host schedulers
  need try_run_one() or their own nested-progress guarantee. Host calls must not throw.

## Determinism and cancellation

Positive grain is required even on empty ranges. Invalid grain or a negative worker count
is a fatal internal contract violation. Validate user configuration before entering these APIs.
For end <= begin no body runs and a reduction returns its supplied identity.
Otherwise block j starts at begin + j * grain and ends at min(end, start + grain).
Unsigned distances support the full int64 domain. Block IDs are claimed dynamically.
One shared callable can run on several threads. Use independent output slots and keys
derived from stable sample coordinates. Avoid shared sequential RNGs and packed bit writes.

parallel_for is synchronous. Pass a pointer to a one-shot CancelToken as the optional
last argument. Each runner checks before claiming and before admitting a block.
A block that passed its last check may run to completion even if the request races
with entry. Cancellation neither rolls back writes nor guarantees a deterministic subset.
After cancellation discard partial output or track validity explicitly.

parallel_reduce maps each interval to one T. It uses a separate optional slot per block,
then combines lower-index left and higher-index right values at strides 1, 2, 4 and so on.
An unmatched value advances. There is no extra identity for nonempty input. The caller
combines serially, so the map should dominate the cost. T must be movable and the partials
must fit memory. A reduction always finishes. There is no cancellation overload.

For fixed input, grain, deterministic map and combine, results are independent of worker
count and finish order. Grain and expression order are part of any generation algorithm
using this primitive. Review changes to either under [ADR-0011](../history/decisions/ADR-0011-generator-versioning.md).

## Measurements

Local Linux x64, AMD EPYC 9V74 virtual environment, GCC 14.2 Release, Google Benchmark
1.9.1, three repetitions with 0.08 s minimum each. These medians are observations.

| Measurement | Median wall time |
| --- | ---: |
| Submit to one worker and acknowledge by semaphore | 2.18 microseconds |
| 4,096 trivial blocks, two workers | 77.36 microseconds total, 18.9 ns/block |
| 4,096 trivial blocks, seven workers | 162.45 microseconds total, 39.7 ns/block |
| 65,536 independent chains of 64 mixes, inline | 16.99 ms |
| Same work, two workers | 7.97 ms |
| Same work, three workers | 5.12 ms |
| Same work, seven workers | 3.72 ms |

The dispatch and block measurements meet the 20 and 1 microsecond targets here.
Seven workers gave about 4.57x over inline. Physical-core scaling remains unverified
on dedicated hardware. Local verification measures correctness. Timing is informational.

The determinism test compares 2,048 inputs per worker count to an independently compacted
tree at bit precision. The parallel.blocks record covers five counts, four grains and
4,099 values each. Record updates require review of both regular and extended output.
