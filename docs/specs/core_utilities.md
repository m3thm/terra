# Core utilities

F2 internal headers live under `include/terra/core` (installed under `terra/core`). Keep generated data independent of timing, addresses, padding and diagnostic output.

## Bits and bytes

Wide products return high then low halves. Scalars use little-endian bytes. Signed fixed integers use their two's-complement bit patterns. Strings prefix the exact byte count as minimal unsigned LEB128. Signed variable integers use ZigZag. Raw float writes preserve bits. Canonical writes use 0x7fc00000 and 0x7ff8000000000000 for NaNs and preserve signed zero. Reader views borrow storage; `Buffer::span`, `ByteWriter::bytes` and `Result::error` are restricted to lvalues. Non-const rvalue `Result<T>::value()` returns the owned value by value when `T` is move-constructible; const-rvalue access is deleted. A moved `string_view` still borrows its original input bytes. Truncation returns OutOfRange, malformed varints return Corrupt and failed operations preserve the cursor.

## Errors and diagnostics

Result carries a value or an Error with a stable numeric code. Supplying an Error with `ErrorCode::Ok` to either failure constructor is a programmer contract violation and aborts in Debug and Release; default `Result<void>` success is unchanged. Validate external statuses before constructing an Error. Use `TERRA_CHECK` for input validation in every build. Assertions log and abort in Debug. Trace and Debug logging compile out in Release. The default sink is silent. Callback messages are temporary and limited to 1023 bytes plus a terminator. The host keeps callback data alive through in-flight calls.

## Memory

Install a thread-safe allocator before using Terra. Installation can succeed only once and the first nonempty allocation locks the choice. Buffer provides at least 64-byte alignment for ordinary non-bool element types. Arena returns raw memory for power-of-two alignments up to 64. Reset invalidates all prior views. Zero-sized direct requests return null. Invalid required nonempty allocations, overflow and allocation failure abort. The custom allocator covers adapted containers, not arbitrary standard library strings or external libraries.

## Timing and versions

Use steady clock durations only for diagnostics. Tracy is optional. Generator version zero is pre-release and independent of TerraCore package version 0.1.1. See [generator changelog](../generator-changelog.md). Run the unit suite in Debug and Release and the Linux Clang ASan/UBSan preset where available.
