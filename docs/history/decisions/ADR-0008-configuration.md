# ADR-0008 · Configuration and identity

Status — Accepted

Context — People need comments and actionable diagnostics. Bakes need a stable identity across harmless edits.

Decision — Use strict JSON with comments, a single typed registry, source-aware migrations and defaults before hashing. Keep the JSON dependency private. Return Result at the module boundary. Canonical documents contain the current schema version, sorted keys and expanded defaults. Retain the source schema version separately.

Consequences — Pin the printer and test raw parsed binary64 words plus a complete canonical fixture in each determinism job. Investigate decimal disagreements and, if confirmed, use a correctly rounded parser shared by all targets. Review changes to defaults, migrations or serialization under ADR 0011. Schema versions track input evolution independently of the generator version.
