# ADR-0006 · Hash and random stream definitions

Status — Proposed for review. Hashing implemented in F3 and integer random streams in F5. Deterministic normal-pair math follows in F6.

Context — Stable coordinates, stream labels and canonical byte fingerprints must reproduce across supported targets.

Decision — Use the SplitMix64 finalizer, ordered cell absorption and FNV-1a followed by mix64 for labels. Vendor xxHash v0.8.3 in inline mode for XXH3-128 content fingerprints. Record the initial reference under generator version zero.

Consequences — The source bytes, coordinate order, label encoding and algorithm constants affect output. Review changes against the generator-version policy. These functions are for procedural sampling and regression checks only.

F5 decision — Seed xoshiro256** from SplitMix64. Address independent samples by key and counter. Combine the mixed parent, FNV-mixed label and index in order. Use the high half for 32-bit draws, multiply-and-reject for finite bounds and 64-bit draws for Fisher–Yates. Keep domain labels and sample indices stable across schedules.
