# Third-party notices

## xxHash 0.8.3

Copyright (C) 2012–2023 Yann Collet. BSD-2-Clause.
Retain the original header notice and distribute the full license at [third_party/xxhash/LICENSE](third_party/xxhash/LICENSE) with accompanying notices.

## Google Benchmark

Optional development dependency for terra_bench. Apache-2.0. See https://github.com/google/benchmark/blob/v1.9.4/LICENSE. Normal terra_core builds do not link it.

## Procedural random generators

SplitMix64 reference by Sebastiano Vigna and xoshiro256** 1.0 with jump constants by David Blackman and Sebastiano Vigna. The authors dedicated the reference code to the public domain. Source and notices are available at https://prng.di.unimi.it/splitmix64.c and https://prng.di.unimi.it/xoshiro256starstar.c.

## Deterministic math

Derived from musl v1.2.5 at 0784374d561435f7c787a555aeab8ede699ed298, including FreeBSD msun / fdlibm and Arm Optimized Routines. Source mirror https://github.com/ifduyue/musl/tree/v1.2.5/src/math

Keep the original file notices and distribute the [full upstream copyright and license notices](third_party/musl/COPYRIGHT) with this code. The collection includes musl and Arm MIT terms and the original Sun and other permissive notices. Terra's changes are recorded in each generated file and tools/mathgen/import_math.py.

## JSON for Modern C++ 3.12.0

Copyright 2013–2025 Niels Lohmann. MIT. Used privately in terra_config.
Include the full installed notice from `share/nlohmann-json/copyright`
with distributions. See [upstream license](https://github.com/nlohmann/json/blob/v3.12.0/LICENSE.MIT).

## Development dependencies

Catch2 v3.8.1 uses the Boost Software License 1.0. See https://github.com/catchorg/Catch2/blob/v3.8.1/LICENSE.txt.
Tracy is optional and uses the BSD 3-Clause license. Retain the notice from the installed package when distributing profiling builds.
See https://github.com/wolfpld/tracy/blob/master/LICENSE.
