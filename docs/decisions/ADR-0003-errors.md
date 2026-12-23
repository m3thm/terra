# ADR-0003 · Errors and runtime boundaries

Status — Accepted

Context — Hosts need predictable errors across compiler and language boundaries.

Decision — Use Result for recoverable failures, stable integer error codes and always-on input checks. Terra code does not throw. Keep exceptions enabled for dependencies and contain exceptions at public boundaries. Disable library RTTI in ordinary builds. Enable RTTI for parallel.cpp and config.cpp only when UBSan requires their type metadata. Required allocator failures abort.

Consequences — Callers check results before accessing values. The C interface translates recoverable errors to stable statuses and contains dependency exceptions. Host callbacks must not unwind. Required allocation failures remain fatal. Fatal allocation failures require isolated process tests.
