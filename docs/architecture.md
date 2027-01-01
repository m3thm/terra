# Architecture

Terra Core is the standalone deterministic foundation extracted from Terra M0. It owns
platform and FP controls, storage, bytes, deterministic math, hashing, random streams,
scheduling, profiling and diagnostics. Geometry, terrain, configuration, the C ABI and
the SDK are downstream or historical concerns. See [standalone decisions](decisions/standalone.md)
and [historical M0 records](history/m0.md).

## Layout

```text
include/terra/core/      15 foundation headers and math/ with six headers
src/                     version, fp_env, log, memory, hash and parallel sources
  detmath/               19 math ports, private tables and port header
  cmake/                 target policy, package template, version generation
tests/                   core/support/package/data/bench/fuzz/tools
docs/                    current design, specs, decisions and historical records
third_party/             pinned xxHash and musl attribution
```

## Targets and boundaries

- `terra_core` is a PIC static archive; the build tree exposes `Terra::core` and the
  installed package exports `Terra::core` and interface target `Terra::fp`.
- Core links `Threads::Threads` publicly. Warnings, visibility, RTTI policy, generated
  build metadata and the xxHash include path stay private. RTTI is enabled only for
  `parallel.cpp` for polymorphic consumers.
- `Terra::fp` applies strict floating-point evaluation options privately to participating
  arithmetic targets. See [determinism](determinism.md) and [building](building.md).
- No Config, JSON, C ABI or SDK target is present. Optional Catch2, Google Benchmark,
  Tracy and libFuzzer tooling stay outside ordinary release builds.

## Lifetime and failure rules

1. **Choose one Core instance.** Link one copy into the final application or single owning
   module. Static archives in distinct shared objects create separate allocator and callback
   registries; never exchange owning Core objects across them.
2. **Initialize once.** Install a custom allocator with `set_allocator` before any Core
   allocation or worker creation. The first accepted registration or first nonempty
   allocation freezes the choice. Keep callback state alive until the last owned object dies.
3. **Establish numerical conditions.** Record `fp_env_check()` on entry, use `FpEnvGuard`
   around computing boundaries and workers, verify the active mode and run `fp_selftest()`
   at initialization. Compiler flags still control expression evaluation.
4. **Execute.** Keep task contexts and executor objects alive through completion. Never wait
   on the current task group from its own task; callbacks must not throw. Do not reconfigure
   a worker's FP mode inside a task.
5. **Publish complete results.** Cancellation is cooperative. Finish submissions before
   waiting, discard incomplete output and choose grain explicitly for reductions.
6. **Shut down in order.** Drain groups, join workers, release buffers and detach log sinks
   before freeing callback state. Unregistration does not wait for in-flight callbacks.

`Result<T>` reports recoverable failures; supplying `Error{ErrorCode::Ok, ...}` to either
failure constructor is a programmer contract violation and aborts in Debug and Release.
See [core utilities](specs/core_utilities.md) for the borrowing and error rules.
