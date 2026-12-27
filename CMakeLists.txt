cmake_minimum_required(VERSION 3.30)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
project(Rvelent VERSION 0.1.0 LANGUAGES CXX C)

# Shared dynamic CRT (/MD, /MDd) across every target, including ThirdParty subprojects.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin/Lib)

# Build options
set(RVELENT_RENDERER "Diligent" CACHE STRING "Active renderer backend (Diligent)")
set_property(CACHE RVELENT_RENDERER PROPERTY STRINGS "Diligent")

option(RVELENT_BUILD_EDITOR   "Build RvelentEditor executable" ON)
option(RVELENT_BUILD_GAME     "Build standalone RvelentGame executable" ON)
option(RVELENT_BUILD_PROGRAM  "Build minimal headless RvelentProgram executable" ON)
option(RVELENT_ENABLE_TETHER  "Enable Game UI (Tether) module" ON)
option(RVELENT_SHARED_RUNTIME "Build RvelentCore as a shared library (enables dynamic add-ons)" OFF)
option(RVELENT_SHIPPING       "Shipping security lock: disable external dynamic add-on discovery" OFF)

# Single global ThirdParty/ loader
macro(rv_use_thirdparty name)
    get_property(_rv_tp_loaded GLOBAL PROPERTY "RV_THIRDPARTY_LOADED_${name}")
    if(NOT _rv_tp_loaded)
        set_property(GLOBAL PROPERTY "RV_THIRDPARTY_LOADED_${name}" TRUE)
        set(_rv_prev_folder "${CMAKE_FOLDER}")
        set(CMAKE_FOLDER "ThirdParty")
        add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/${name}" "${CMAKE_BINARY_DIR}/deps/${name}")
        set(CMAKE_FOLDER "${_rv_prev_folder}")
    endif()
endmacro()

include("${CMAKE_SOURCE_DIR}/cmake/RvelentCore.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/RvelentEditor.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/RvelentAddonsBuild.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/RvelentApps.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/RvelentSDKInstall.cmake")
