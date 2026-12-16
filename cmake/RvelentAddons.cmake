# Out-of-tree add-on build helper shipped with the Rvelent SDK.
#
# Usage:
#   find_package(Rvelent CONFIG REQUIRED)
#   rv_add_external_addon(
#       NAME ExternalSample
#       SOURCES Source/ExternalSamplePlugin.cpp
#       REQUIRES Rvelent::Scene_EnTT Rvelent::Sample_TelemetryBridge)
#
# The helper produces a shared library that exports RvelentExportModule and is
# subject to the host's trust, ABI, SDK-version, and toolchain checks.

function(rv_add_external_addon)
    cmake_parse_arguments(RV "" "NAME" "SOURCES;REQUIRES" ${ARGN})
    if(NOT RV_NAME)
        message(FATAL_ERROR "rv_add_external_addon: NAME <target> is required")
    endif()
    if(NOT RV_SOURCES)
        message(FATAL_ERROR "rv_add_external_addon: SOURCES <files...> is required")
    endif()

    if(NOT TARGET ${RV_NAME})
        add_library(${RV_NAME} SHARED ${RV_SOURCES})
    endif()

    set_target_properties(${RV_NAME} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)
    if(MSVC)
        set_target_properties(${RV_NAME} PROPERTIES
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()
    if(WIN32)
        set_target_properties(${RV_NAME} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()

    target_compile_definitions(${RV_NAME} PRIVATE RVELENT_BUILD_SHARED=1)
    target_link_libraries(${RV_NAME} PRIVATE Rvelent::SDK ${RV_REQUIRES})
endfunction()
