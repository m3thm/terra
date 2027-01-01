# Platform and FP controls

Supported targets are little-endian x64 and ARM64 on Windows, Linux and macOS. See `platform.h` for compile-time assumptions. The current thread owns its controls. `FpEnvGuard` saves MXCSR on x64 or FPCR on ARM64, selects nearest-even, preserves subnormals and masks traps. It restores that register on destruction. ARM FPSR sticky flags are outside this control-register contract.

`fp_env_check` reports current deviations. `fp_selftest` reports incoming controls and tests arithmetic under the guard. Future computing API entries and worker tasks must each hold a guard. Do not suspend a guarded scope and resume it on another thread.

Run unit tests in Debug and Release, `python tests/tools/check_determinism.py --test` and `python tests/tools/check_determinism.py --source .`, and the native canary (`tests/tools/run_canary.sh` or `tests/tools/run_canary.ps1`) whenever FP options change. Fast math may be detected by a compiler macro. Contraction requires an observed result change.
