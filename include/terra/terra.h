#ifndef TERRA_H
#define TERRA_H
#include "terra_export.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TERRA_ABI_VERSION 1u
typedef int32_t terra_status;
#define TERRA_OK 0
#define TERRA_ERR_INVALID_ARGUMENT 1
#define TERRA_ERR_OUT_OF_RANGE 2
#define TERRA_ERR_OUT_OF_MEMORY 3
#define TERRA_ERR_IO 4
#define TERRA_ERR_PARSE 5
#define TERRA_ERR_UNSUPPORTED 6
#define TERRA_ERR_CANCELLED 7
#define TERRA_ERR_VERSION_MISMATCH 8
#define TERRA_ERR_CORRUPT 9
#define TERRA_ERR_INTERNAL 10

/* These four queries are thread-safe. Strings are borrowed until unload. */
TERRA_API const char* terra_version_string(void);
TERRA_API uint32_t terra_abi_version(void);
TERRA_API uint32_t terra_generator_version(void);
TERRA_API const char* terra_status_string(terra_status status);

typedef struct terra_allocator {
    uint32_t struct_size;
    void* (*alloc)(size_t size, size_t alignment, void* user);
    void (*free)(void* ptr, size_t size, size_t alignment, void* user);
    void* user;
} terra_allocator;

/* Install once before use. The table is copied. Callbacks must be thread-safe,
   must not unwind and must remain valid through the final release. */
TERRA_API terra_status terra_set_allocator(const terra_allocator* allocator);

/* Levels 0..4 mean trace, debug, info, warning and error. Strings are borrowed
   for the call. Replacement is synchronized. In-flight calls may finish later.
   Pass NULL to disable. The callback must not unwind or recursively log. */
typedef void (*terra_log_fn)(int level, const char* category, const char* message, void* user);
TERRA_API void terra_set_log_callback(terra_log_fn fn, void* user);

/* Thread-safe with independent buffers. NULL is permitted only with zero cap.
   A writable nonempty buffer always gets a terminated, possibly truncated report.
   A successful test can still report that host controls needed adjustment. */
TERRA_API terra_status terra_selftest(char* buf, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
