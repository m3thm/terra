#pragma once
namespace terra {
enum class LogLevel { Trace, Debug, Info, Warn, Error };
using LogCallback = void (*)(LogLevel, const char*, const char*, void*);
using IntegerLogCallback = void (*)(int, const char*, const char*, void*);
void set_integer_log_callback(IntegerLogCallback fn, void* user) noexcept;
void set_log_callback(LogCallback fn, void* user = nullptr,
                      LogLevel minimum = LogLevel::Trace) noexcept;
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 3, 4)))
#endif
    void log_message(LogLevel level, const char* category, const char* fmt, ...) noexcept;
} // namespace terra

#ifndef NDEBUG
#define TERRA_LOG_TRACE(...) ::terra::log_message(::terra::LogLevel::Trace, __VA_ARGS__)
#define TERRA_LOG_DEBUG(...) ::terra::log_message(::terra::LogLevel::Debug, __VA_ARGS__)
#else
#define TERRA_LOG_TRACE(...) ((void)0)
#define TERRA_LOG_DEBUG(...) ((void)0)
#endif
#define TERRA_LOG_INFO(...) ::terra::log_message(::terra::LogLevel::Info, __VA_ARGS__)
#define TERRA_LOG_WARN(...) ::terra::log_message(::terra::LogLevel::Warn, __VA_ARGS__)
#define TERRA_LOG_ERROR(...) ::terra::log_message(::terra::LogLevel::Error, __VA_ARGS__)
