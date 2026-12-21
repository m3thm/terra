# ADR-0006 · Hash and random stream definitions

Status — Proposed. Hash definitions implemented in F3. Random stream implementation follows in F5.

Context — Stable coordinates, stream labels and canonical byte fingerprints must reproduce across supported targets.

Decision — Use the SplitMix64 finalizer, ordered cell absorption and FNV-1a followed by mix64 for labels. Vendor xxHash v0.8.3 in inline mode for XXH3-128 content fingerprints. Record the initial reference under generator version zero.

Consequences — The source bytes, coordinate order, label encoding and algorithm constants affect output. Review changes against the generator-version policy. These functions are for procedural sampling and regression checks only.
