# Architecture

[Terra design overview](TERRA.md) describes the intended scope.
The supported host interface is include/terra/terra.h. C++ types are internal.

- terra_core owns platform controls, storage, bytes, deterministic math, hashing,
  random streams, scheduling, profiling and errors.
- terra_config depends on core and uses nlohmann-json privately.
- terra_api is the internal static adapter. It links core and config for tests.
- terra and terra_static compile that adapter for the appropriate import/export
  mode and embed the same core and config objects. The static archive is self-contained
  with respect to Terra. A host needs the C++ runtime and threading support.
- terra_tests, terra_golden, the C clients, fuzzers and benchmarks stay outside
  the SDK. Only C headers are installed.

The C boundary converts recoverable failures into stable statuses and documents
buffer ownership. Host callbacks stay alive until all users finish. Each linked
library instance owns its own registration state. Choose one linkage per host.
Hot generation code uses fixed-width numerics and independent streams.
Loading and schema validation occur outside those loops.
