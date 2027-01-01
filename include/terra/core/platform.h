#pragma once
#include <atomic>
#include <bit>
#include <cfloat>
#include <climits>
#include <cstdint>
#include <limits>

#if defined(__clang__)
#define TERRA_COMPILER_CLANG 1
#elif defined(_MSC_VER)
#define TERRA_COMPILER_MSVC 1
#elif defined(__GNUC__)
#define TERRA_COMPILER_GCC 1
#else
#error Unsupported compiler
#endif

#if defined(_WIN32)
#define TERRA_OS_WINDOWS 1
#elif defined(__linux__)
#define TERRA_OS_LINUX 1
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if !TARGET_OS_OSX
#error Expected macOS
#endif
#define TERRA_OS_MACOS 1
#else
#error Unsupported OS
#endif

#if defined(_M_X64) || defined(__x86_64__)
#define TERRA_ARCH_X64 1
#elif defined(_M_ARM64) || defined(__aarch64__)
#define TERRA_ARCH_ARM64 1
#else
#error Terra requires x64 or ARM64
#endif

#if defined(_MSC_VER)
#define TERRA_FORCE_INLINE __forceinline
#define TERRA_NOINLINE __declspec(noinline)
#define TERRA_RESTRICT __restrict
#else
#define TERRA_FORCE_INLINE inline __attribute__((always_inline))
#define TERRA_NOINLINE __attribute__((noinline))
#define TERRA_RESTRICT __restrict__
#endif
#define TERRA_LIKELY [[likely]]
#define TERRA_UNLIKELY [[unlikely]]

static_assert(sizeof(void*) == 8 && std::endian::native == std::endian::little);
static_assert(CHAR_BIT == 8 && sizeof(int) == 4 && sizeof(long long) == 8);
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
#if !defined(TERRA_UNSAFE_FP_CANARY)
static_assert(FLT_EVAL_METHOD == 0,
              "Terra requires floating-point evaluation without excess precision.");
#endif
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
