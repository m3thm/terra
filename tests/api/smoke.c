#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <terra/terra.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "line %d failed: %s\n", __LINE__, #x);                                 \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

struct counts {
    unsigned allocations, releases, logs;
};

static void* allocate_bytes(size_t size, size_t alignment, void* user) {
    void* base;
    unsigned char* start;
    unsigned char* aligned;
    if (!alignment || size > SIZE_MAX - sizeof(void*) ||
        alignment > SIZE_MAX - sizeof(void*) - size)
        return NULL;
    base = malloc(size + alignment + sizeof(void*));
    if (!base)
        return NULL;
    start = (unsigned char*)base + sizeof(void*);
    aligned = start + ((alignment - (uintptr_t)start % alignment) % alignment);
    memcpy(aligned - sizeof(void*), &base, sizeof base);
    ++((struct counts*)user)->allocations;
    return aligned;
}
static void release_bytes(void* ptr, size_t size, size_t alignment, void* user) {
    void* base;
    (void)size;
    if ((uintptr_t)ptr % alignment != 0)
        abort();
    memcpy(&base, (unsigned char*)ptr - sizeof(void*), sizeof base);
    free(base);
    ++((struct counts*)user)->releases;
}
static void record(int level, const char* category, const char* message, void* user) {
    if (level == 2 && strcmp(category, "selftest") == 0 && strstr(message, "golden=1"))
        ++((struct counts*)user)->logs;
}

int main(void) {
    struct counts c = {0, 0, 0};
    terra_allocator a = {(uint32_t)sizeof(terra_allocator), allocate_bytes, release_bytes, &c};
    char report[320];
    char tiny[2] = {'x', 'y'};
    int i;
    CHECK(terra_set_allocator(NULL) == TERRA_ERR_INVALID_ARGUMENT);
    a.struct_size = 0;
    CHECK(terra_set_allocator(&a) == TERRA_ERR_INVALID_ARGUMENT);
    a.struct_size = (uint32_t)sizeof a;
    a.free = NULL;
    CHECK(terra_set_allocator(&a) == TERRA_ERR_INVALID_ARGUMENT);
    a.free = release_bytes;
    CHECK(terra_set_allocator(&a) == TERRA_OK);
    CHECK(terra_set_allocator(&a) == TERRA_ERR_INVALID_ARGUMENT);
    CHECK(terra_abi_version() == TERRA_ABI_VERSION);
    CHECK(terra_generator_version() == 0u);
    CHECK(strcmp(terra_version_string(), "0.1.0") == 0);
    for (i = 0; i <= 10; ++i)
        CHECK(strcmp(terra_status_string(i), "unknown status") != 0);
    CHECK(strcmp(terra_status_string(-1), "unknown status") == 0);
    CHECK(terra_selftest(NULL, 1) == TERRA_ERR_INVALID_ARGUMENT);
    terra_set_log_callback(record, &c);
    CHECK(terra_selftest(report, sizeof report) == TERRA_OK);
    CHECK(strncmp(report, "PASS ", 5) == 0 && c.logs == 1);
    terra_set_log_callback(NULL, NULL);
    CHECK(terra_selftest(NULL, 0) == TERRA_OK);
    CHECK(terra_selftest(tiny, 1) == TERRA_OK && tiny[0] == '\0' && tiny[1] == 'y');
    CHECK(terra_selftest(tiny, sizeof tiny) == TERRA_OK && tiny[0] == 'P' && tiny[1] == '\0');
    CHECK(c.allocations > 0 && c.allocations == c.releases && c.logs == 1);
    puts(report);
    return 0;
}
