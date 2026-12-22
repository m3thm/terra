# ADR 0009 · Dependency policy

Accepted for F9. Use the manifest and pinned vcpkg baseline. Require a reason,
license review, notices and a decision record for additions. Keep xxHash vendored
and pinned in core because its exact behavior determines existing hashes.
Keep test, benchmark and profiling packages behind their existing options.

Use MIT-licensed nlohmann-json 3.12.0 privately in terra_config. Its SAX interface,
JSON decoding, comment option and number printer avoid maintaining a separate
grammar and serializer. Copying a small subset would require maintaining their
interdependent parsing and formatting code. Recheck corpus bits, canonical bytes,
notices and all supported builds before changing the pin. Retain the existing
benchmark overlay and baseline.
