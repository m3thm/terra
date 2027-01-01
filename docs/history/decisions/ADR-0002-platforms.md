# ADR 0002 · Platforms

Status — Accepted

Context — Golden results must agree on every supported configuration.

Decision — Use C++20 internally, a C99 public surface and little-endian x64 and ARM64. Target GCC 12+, Clang 16+, VS 2022 17.0+ and Xcode 15+ as minimum candidates.

Consequences — Record actual versions tested. Require the six-platform matrix. Older minimum versions need independent verification.
