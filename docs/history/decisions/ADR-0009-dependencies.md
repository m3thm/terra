# ADR-0009 · Dependency policy

Status — Accepted

Context — Dependency changes can affect reproducibility and redistribution.

Decision — Use the manifest and pinned vcpkg baseline. Require a reason, license review, notices and a decision record for additions. Keep xxHash vendored and pinned in core because its exact behavior determines existing hashes. Keep test, benchmark and profiling packages behind their existing options. Use MIT-licensed nlohmann-json 3.12.0 privately in terra_config.

Consequences — The JSON library supplies SAX parsing, decoding, comments and the number printer. Copying a small subset would require maintaining their interdependent code. Recheck corpus bits, canonical bytes, notices and the supported builds before changing the pin. Retain the existing benchmark overlay and baseline.
