# ADR-0005 · Deterministic scalar math

Status — Proposed for review.

Context — Tiny differences in library functions can change procedural decisions, including samples from Box–Muller.

Decision — Vendor the musl 1.2.5 binary64 implementations derived from msun and Arm Optimized Routines. Select the non-FMA path, preserve the large-angle reduction, compile under F1 flags and canonicalize NaN results. Keep exact operations on the standard library. Commit source, notices and reference vectors.

Consequences — Upgrades require review of the importer, retained licenses, ULP measurements, benchmark results and cross-platform goldens. Ordinary builds run offline with respect to the math sources and reference generator.
