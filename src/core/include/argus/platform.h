#ifndef ARGUS_PLATFORM_H
#define ARGUS_PLATFORM_H

#ifdef ARGUS_BUILD_SHARED
#ifdef _WIN32
#ifdef ARGUS_EXPORTS
#define ARGUS_API __declspec(dllexport)
#else
#define ARGUS_API __declspec(dllimport)
#endif
#else
#define ARGUS_API __attribute__((visibility("default")))
#endif
#else
#define ARGUS_API
#endif

#ifdef __cplusplus
#define ARGUS_C_NOEXCEPT noexcept
#define ARGUS_C_BEGIN extern "C" {
#define ARGUS_C_END }
#else
#define ARGUS_C_NOEXCEPT
#define ARGUS_C_BEGIN
#define ARGUS_C_END
#endif

#endif
