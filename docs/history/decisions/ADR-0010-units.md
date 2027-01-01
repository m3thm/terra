# ADR-0010 · Units and coordinate frames

Status — Accepted

Context — Ambiguous units and reference frames cause position errors and discontinuities at planetary scale.

Decision — Use the units, coordinate frames and numeric widths in docs/conventions.md. Keep internal angles in radians and lengths in meters unless explicitly suffixed. Use right-handed planet and flat-map frames, signed 64-bit lattice coordinates, binary64 world positions and binary32 local coordinates relative to a local origin.

Consequences — Convert at configuration and host boundaries. Subtract exact origins before narrowing to local floating point. Preserve coordinate conventions and test transformations and large-world offsets. Actual topology and terrain parameter definitions remain for later milestones.
