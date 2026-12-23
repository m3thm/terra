#ifndef TERRA_EXPORT_H
#define TERRA_EXPORT_H
#if defined(TERRA_STATIC)
#define TERRA_API
#elif defined(_WIN32)
#if defined(TERRA_BUILD_DLL)
#define TERRA_API __declspec(dllexport)
#else
#define TERRA_API __declspec(dllimport)
#endif
#else
#define TERRA_API __attribute__((visibility("default")))
#endif
#endif
