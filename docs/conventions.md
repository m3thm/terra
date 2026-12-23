# Conventions

Apply these conventions through `clang-format`, `clang-tidy` and review.

## 6.1 Naming and style

| Element | Style | Example |
|---|---|---|
| Namespaces | `snake_case` | `terra`, `terra::math`, `terra::detail` |
| Types, enums, concepts | `PascalCase` | `ByteWriter`, `ErrorCode` |
| Functions, variables | `snake_case` | `hash_combine`, `cell_count` |
| Private members | trailing underscore | `state_` |
| Constants | `kPascalCase` | `kGoldenGamma` |
| Enum values | `PascalCase` | `ErrorCode::OutOfRange` |
| Macros | `TERRA_UPPER_SNAKE` | `TERRA_ASSERT` |
| Files | `snake_case` | `fp_env.h` |

Formatting is set by `.clang-format`: 4-space indent, 100-column limit, attached braces. No exceptions to the format are accepted in review. A CI job fails if `clang-format` would change any file.

## 6.2 Units and angles

- Parameter and variable names carry their unit as a suffix: `_m`, `_km`, `_s`, `_rad`, `_deg`, `_mm_per_yr`.
- **Angles are radians internally.** Degrees appear only in configuration files and documentation, and are converted at the boundary.
- Lengths are meters internally unless the suffix says otherwise.

## 6.3 Coordinate frames

- **Planet frame:** right-handed, origin at the planet center, **+Z toward the north pole** (rotation axis), **+X toward latitude 0, longitude 0**, **+Y toward 90° east**. Latitude is in [−π/2, π/2] and longitude in (−π, π].
- **Flat-map frame:** right-handed, **+X east, +Y north, +Z up**. Origin at the south-west corner of the map.
- Altitude is measured from the sea-level reference: radial distance minus the reference radius on planets, `z` on flat maps.
- Positions that must be exact (lattice and cell coordinates) are `int64_t`. Positions in a local frame relative to a chunk or tile origin are `float`. World-scale continuous positions are `double`.

## 6.4 Numeric types

- Fixed-width integers (`uint32_t`, `int64_t`) for anything stored, hashed or serialized. `size_t` only for in-memory sizes and counts.
- Cell indices are `int32_t` (the largest tier, about 101 million cells, fits). Chunk coordinates are `int32_t`. Lattice coordinates are `int64_t`.
- Literals carry their type: `1.0f` for floats, `1.0` for doubles. Hex-float literals (`0x1.921fb54442d18p+1`) are used for every mathematical constant, so no decimal parsing is involved.

## 6.5 Errors, assertions and logging

- **`Result<T>`** is the standard return type for anything that can fail. Errors carry a stable `ErrorCode` and a message. No exceptions cross any boundary.
- **`TERRA_ASSERT(cond, msg)`** checks internal invariants, active in Debug and compiled out in Release. **`TERRA_CHECK(cond, code)`** checks preconditions on public API input and is always active.
- **Logging** goes through a callback that the host installs. The default sink is silent. Log calls are `TERRA_LOG_<LEVEL>(category, fmt, ...)` with printf-style formatting.
- The library never writes to stdout or stderr itself. Tools and tests do.

## 6.6 Generator versioning

The generator version identifies the exact behavior of everything that determines generated output: hash functions, RNG algorithms, math functions, noise, planner, refiner, volume generator.

- `kGeneratorVersion` is a constant in `generator_version.h`.
- After the first public generator release, any change that alters generated output must bump the generator version and add an entry to `docs/generator-changelog.md`. Before release, intentional changes under v0 require a reviewed golden diff and a changelog entry.
- Golden hashes live in `golden/generator-v<N>/`. Old versions remain testable for as long as supported.
- Before release, v0 changes still need an explained diff and changelog entry under ADR 0011. The first public generator release starts at 1.

## 6.7 C API conventions

- All exported names begin with `terra_`. Types begin with `terra_`. Constants begin with `TERRA_`.
- Fallible functions return terra_status (int32_t) and use out-parameters. The four direct queries and void log setter follow the explicit F10 signatures.
- Objects are opaque handles (`typedef struct terra_world terra_world;`) created and destroyed by paired functions.
- Any struct passed in begins with a `uint32_t struct_size` field so structs can grow without breaking the ABI.
- No C++ types, no exceptions, no ownership transfer without an explicit free function.
- Each function documents whether it is thread-safe.
