# ADR-0003 · Errors and runtime boundaries

Status — Proposed for F2 review.

Context — Hosts need predictable errors across compiler and language boundaries.

Decision — Use Result for recoverable failures, stable integer error codes and always-on input checks. Terra code does not throw. Keep exceptions enabled for dependencies and contain exceptions at public boundaries. Disable library RTTI. Required allocator failures abort.

Consequences — Callers check results before accessing values. The C API in F10 must translate errors and contain dependency exceptions. Fatal allocation failures require isolated process tests.
