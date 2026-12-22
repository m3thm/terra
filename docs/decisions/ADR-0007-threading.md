# ADR-0007 · Threading and deterministic reductions

**Status** — Proposed for F8 review.

**Context** — The host controls available threads and FP state. Scheduling changes completion
order, and changing floating-point addition order can change a generated world.

**Decision** — Accept a host Executor or a caller-owned Terra pool. Use a shared priority
queue with FIFO ties and allow a waiter to run work. Protect each task with FpEnvGuard.
Assign fixed intervals by integer block number. Write partials by block number and
combine them in a fixed pairwise tree. Expose cancellation at block admission for
parallel_for. Keep reductions total and the inline path available for reference tests.

**Consequences** — Callers must provide independent writes, stable keys and a fixed grain.
Helping allows nested work and requires reentrant callers. Reductions consume one slot
per block. The single queue and serial combine can limit scaling. Measure contention
before considering work stealing. Any alternative must retain the block and tree contract.
