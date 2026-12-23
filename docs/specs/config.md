# World configuration

Read a UTF-8 `.terra.json` file into memory and call `terra::config::parse(text)`.
The production schema currently requires only `{"schema_version":1}`.
The v3 registry in tests/support/config_fixture.h is a test fixture.

## Input contract

Line and block comments are allowed. Trailing commas, duplicate decoded keys,
raw NULs, unknown keys, invalid UTF-8 in JSON strings and invalid JSON values fail.
Errors use one-based line and byte column, then a path and a reason. CRLF counts
as one line break. Columns count bytes from the beginning of a line, including
a leading UTF-8 BOM if present. Unknown keys point to the key, value problems
to the value, and absent versions to the root object. Syntax errors use the
parser's detection position. The root is `$`. Array indices are zero-based.

A structural parse failure, resource limit or migration conflict stops processing.
For a parsed tree, collect independent validation problems in one Error.message.
A duplicate is always an error. The last occurrence supplies the value for
further diagnostics. Missing or unsupported versions also get current-schema
diagnostics. No partial document is returned.

Limit input and expanded JSON to 1 MiB each. Allow 32 levels counting the root,
65,536 distinct value paths, 128 bytes per decoded key and 512 per displayed path.
Registered paths use up to 24 lowercase ASCII identifiers matching
`[a-z_][a-z_0-9]{0,63}` joined by dots, up to 384 bytes overall.
Reserve schema_version. Use trusted, immutable registry data during each call.

## Registry

Scalars have one typed default. Arrays have zero or more typed defaults. Their
bounds and enum choices apply per element. Use explicit std::int64_t and
std::string values in the registry. Integer fields require signed 64-bit range
and integer tokens. A real field accepts integer literals with binary64 rounding.
Reject null and implicit string or boolean conversions. Bounds are inclusive.
A missing group expands recursively. Explicitly empty arrays override defaults.

Register one deterministic callback under each version from 1 through current
minus one. The editor supports renaming a key or group inside a dotted parent
(empty for root), moving source sites with it. An absent source is a no-op.
An occupied destination fails. Validate after all upgrades. Keep original_version
for provenance. A new migration operation must preserve sites and add tests.

## Identity and tools

Hash the compact nlohmann-json 3.12.0 dump with XXH3-128 via content_hash.
Sort object keys, retain array order and materialize all defaults and the current
version. Include neither a BOM nor a trailing newline. Preserve floating -0.0.
An integer -0 is zero. Strings retain their decoded Unicode sequence. The source
layout and original_version are excluded. This identifier is for comparison.

Use find(path) on a successful document. The borrowed pointer lasts while that
document stays alive and unmoved. Use original_version() for source metadata.
Read the current version from the registry. The editor schema targets current
documents. JSON Schema integer semantics can accept 2.0. Terra checks the token.
The registry is compiled on each load. Keep parsing off generation hot paths.

## M0 timing

The migrated fixture took 14.312 microseconds median CPU time on a Linux
x64 AMD EPYC 9V74 VM with GCC 14.2 Release and Google Benchmark 1.9.1
over three repetitions at 0.03 s minimum. This includes registry validation,
parsing, migrations, default expansion and serialization.
