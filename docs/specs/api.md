# C interface

Include <terra/terra.h>. Query terra_version_string for the borrowed release string,
terra_abi_version for binary compatibility and terra_generator_version for output
identity. ABI 1 begins at library 0.1.0 with generator 0. Numeric status values
match ErrorCode. terra_status_string returns a borrowed description even for an
unknown value. Query functions are thread-safe. Do not free returned strings.

Install terra_set_allocator once before use, with struct_size set to sizeof the
table, two thread-safe callbacks and a live user context. Larger tables are
accepted. Null, short, incomplete or repeated registration returns InvalidArgument.
Core freezes its allocator on first allocation. Alignment is a positive power of
two. Null from a required allocation aborts under the core policy. Ordinary STL
and dependency storage can use the process allocator. Callbacks may not unwind.

terra_set_log_callback replaces a synchronized function and context pair.
A null function disables logging. Dispatch takes a snapshot under lock and calls
outside the lock. Keep replaced contexts alive until in-flight callers finish.
The full report is logged at info on success and error on mismatch.

terra_selftest accepts independent caller-owned buffers. Zero capacity skips
copying. Nonzero capacity requires writable storage and includes a final NUL.
Truncation leaves the status unchanged. The guarded checks report incoming
controls separately. They restore MXCSR or FPCR. The arithmetic checks cover
contraction, subnormals, rounding, precision, roots and compiler mode.

The additional fingerprint hashes 256 bytes using XXH3-128. For i from 1 through
8 write little-endian binary64 sin(i/8), log(i/8), then 64-bit hash_cell(17,i,-i,3)
and the next SplitMix64(42) word from one advancing stream. The expected high
and low words concatenate to d96251b378b1a4db091660de55dc3713.
A failed arithmetic or hash check returns Corrupt. Investigate before changing
the literal. It is separate from the 28 full generator-v0 entries.
The default smoke exercises every entry in both linkage modes.
