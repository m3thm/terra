# ADR-0012 · Repository and module layout

Status — Accepted

Context — Host applications require a stable public boundary and Terra needs freedom to evolve its internal algorithms and dependencies.

Decision — Place the C ABI under include/terra. Keep internal C++ modules under src, mirrored tests under tests, and development tooling in tools, bench and fuzz. Keep core and config dependencies explicit. Build the internal static module targets and assemble the installed shared and static libraries from common module object files. Install only the public C headers and SDK package targets.

Consequences — Verify the exact exported symbol set, C clients and installed consumers on every supported platform configuration. Version incompatible ABI changes explicitly and update the ABI version and platform shared-library version together. Keep internal headers and development dependencies outside the installed public interface.
