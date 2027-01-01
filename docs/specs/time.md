# Timing and profiling

terra/core/time.h exposes now_ns and Stopwatch::reset and elapsed_ns. Use
steady-clock differences for measurement only. The clock epoch is unspecified
and nanosecond units imply no minimum resolution. Keep clock values out of
seeds, scheduling decisions that affect output and canonical bytes.

terra/core/profile.h provides TERRA_ZONE and TERRA_ZONE_N. The default standalone
package build elides both. TERRA_ENABLE_PROFILING enables Tracy zones for development.
core/time/hooks checks monotonic ordering, reset and nested macro use.
See [building](../building.md) and [testing](../testing.md) for local commands.
