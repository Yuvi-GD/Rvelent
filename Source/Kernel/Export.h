#pragma once

#if defined(_WIN32)
    #define RV_EXPORT __declspec(dllexport)
    #define RV_IMPORT __declspec(dllimport)
#else
    #define RV_EXPORT __attribute__((visibility("default")))
    #define RV_IMPORT
#endif

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
    #if defined(RVELENT_KERNEL_EXPORTS) && RVELENT_KERNEL_EXPORTS
        #define RV_KERNEL_API RV_EXPORT
    #else
        #define RV_KERNEL_API RV_IMPORT
    #endif

    #if defined(RVELENT_RUNTIME_EXPORTS) && RVELENT_RUNTIME_EXPORTS
        #define RV_RUNTIME_API RV_EXPORT
    #else
        #define RV_RUNTIME_API RV_IMPORT
    #endif
#else
    #define RV_KERNEL_API
    #define RV_RUNTIME_API
#endif

#define RV_API RV_KERNEL_API
