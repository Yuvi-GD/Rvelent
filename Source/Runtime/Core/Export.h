#pragma once

#if defined(_WIN32)
    #define RV_EXPORT __declspec(dllexport)
    #define RV_IMPORT __declspec(dllimport)
#else
    #define RV_EXPORT __attribute__((visibility("default")))
    #define RV_IMPORT
#endif

#if defined(RVELENT_SHARED_RUNTIME) && RVELENT_SHARED_RUNTIME
    #if defined(RVELENT_BUILD_RUNTIME_DLL)
        #define RV_API RV_EXPORT
    #else
        #define RV_API RV_IMPORT
    #endif
#else
    #define RV_API
#endif
