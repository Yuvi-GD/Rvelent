cmake_minimum_required(VERSION 3.30)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
project(Rvelent VERSION 0.1.0 LANGUAGES CXX C)

# --- 1. GLOBAL SETTINGS ---
# Shared dynamic CRT (/MD, /MDd) across every target, including ThirdParty subprojects,
# so allocations freed across DLL boundaries share one heap.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/Bin/Lib)

# --- 2. OPTIONS ---
set(RVELENT_RENDERER "Diligent" CACHE STRING "Active renderer module (Diligent)")
set_property(CACHE RVELENT_RENDERER PROPERTY STRINGS "Diligent")

option(RVELENT_BUILD_EDITOR   "Build RvelentEditor executable" ON)
option(RVELENT_BUILD_GAME     "Build standalone RvelentGame executable" ON)
option(RVELENT_BUILD_PROGRAM  "Build minimal headless RvelentProgram executable" ON)
option(RVELENT_ENABLE_TETHER  "Enable UI_Tether runtime UI module" ON)
option(RVELENT_SHARED_RUNTIME "Build RvelentKernel/Runtime as shared libraries (enables dynamic add-ons)" OFF)
option(RVELENT_SHIPPING       "Shipping security lock: disable external dynamic add-on discovery" OFF)

# --- 3. GLOBAL THIRDPARTY LOADER (Single submodule root in ThirdParty/) ---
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

# Pure Kernel & Interfaces minimal dependencies (zero EnTT/SDL/GPU/ImGui)
rv_use_thirdparty(spdlog)
rv_use_thirdparty(glm)

# --- 3.5 INTERFACE CONTRACT PACKAGES (Addons/Interfaces/<Category>/<AddonName>/) ---
# Multi-file .rinterface packs are header-only contract targets discovered before add-ons;
# only targets that explicitly link a contract receive its Include/ path.
file(GLOB_RECURSE INTERFACE_MANIFESTS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Addons/Interfaces/*.rinterface"
)
file(GLOB_RECURSE ADDON_INTERFACE_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Addons/Interfaces/*.h"
)
foreach(manifest_path IN LISTS INTERFACE_MANIFESTS)
    get_filename_component(iface_dir "${manifest_path}" DIRECTORY)
    get_filename_component(iface_name "${manifest_path}" NAME_WE)
    if(NOT TARGET ${iface_name})
        add_library(${iface_name} INTERFACE)
        set_target_properties(${iface_name} PROPERTIES FOLDER "Rvelent/Addons/Interfaces")
        if(EXISTS "${iface_dir}/Include")
            target_include_directories(${iface_name} INTERFACE "${iface_dir}/Include")
        endif()
        set(iface_cmake "${iface_dir}/${iface_name}.cmake")
        if(EXISTS "${iface_cmake}")
            include("${iface_cmake}")
            if(COMMAND "rv_configure_interface_${iface_name}")
                cmake_language(CALL "rv_configure_interface_${iface_name}" ${iface_name})
            endif()
        endif()
    endif()
endforeach()

# Locate a categorized add-on directory by manifest name (static/shipping builds).
function(rv_find_addon_dir addon_root addon_name manifest_ext out_dir_var)
    file(GLOB_RECURSE _rv_addon_manifests CONFIGURE_DEPENDS
        "${addon_root}/*/${addon_name}${manifest_ext}"
    )
    if(_rv_addon_manifests)
        list(GET _rv_addon_manifests 0 _rv_addon_manifest)
        get_filename_component(_rv_addon_dir "${_rv_addon_manifest}" DIRECTORY)
        set(${out_dir_var} "${_rv_addon_dir}" PARENT_SCOPE)
    else()
        set(${out_dir_var} "" PARENT_SCOPE)
    endif()
endfunction()

# --- 4. RVELENT KERNEL & RUNTIME LIBRARIES ---
file(GLOB_RECURSE KERNEL_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Kernel/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Kernel/*.h"
)

file(GLOB_RECURSE INTERFACE_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Interfaces/*.h"
)

file(GLOB_RECURSE RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.h"
)
# Launch/ holds the standalone game entry point (linked only into RvelentGame).
list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Runtime/Launch/.*")

set(STATIC_MODULE_NAMES "Threading_Default" "Scene_EnTT" "Platform_SDL" "Assets_glTF" "Audio_SDL" "Physics_Jolt")
if(RVELENT_RENDERER STREQUAL "Diligent")
    list(APPEND STATIC_MODULE_NAMES "Render_Diligent")
endif()
if(RVELENT_ENABLE_TETHER)
    list(APPEND STATIC_MODULE_NAMES "UI_Tether")
endif()
set(STATIC_FRAMEWORK_NAMES "Sample_GameFramework")

set(STATIC_ADDON_SOURCES "")
set(STATIC_ADDON_PUBLIC_INCLUDES "")
if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    foreach(addon_name IN LISTS STATIC_MODULE_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons/Modules" "${addon_name}" ".rmodule" addon_dir)
        if(addon_dir)
            file(GLOB_RECURSE addon_srcs CONFIGURE_DEPENDS
                "${addon_dir}/Source/*.cpp"
                "${addon_dir}/Source/*.h"
                "${addon_dir}/Public/*.h"
            )
            list(APPEND STATIC_ADDON_SOURCES ${addon_srcs})
            if(EXISTS "${addon_dir}/Public")
                list(APPEND STATIC_ADDON_PUBLIC_INCLUDES "${addon_dir}/Public")
            endif()
        else()
            message(WARNING "Static module '${addon_name}' not found under Addons/Modules")
        endif()
    endforeach()
    foreach(fw_name IN LISTS STATIC_FRAMEWORK_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons/Frameworks" "${fw_name}" ".rframework" fw_dir)
        if(fw_dir)
            file(GLOB_RECURSE fw_srcs CONFIGURE_DEPENDS
                "${fw_dir}/Source/*.cpp"
                "${fw_dir}/Source/*.h"
                "${fw_dir}/Public/*.h"
            )
            list(APPEND STATIC_ADDON_SOURCES ${fw_srcs})
            if(EXISTS "${fw_dir}/Public")
                list(APPEND STATIC_ADDON_PUBLIC_INCLUDES "${fw_dir}/Public")
            endif()
        else()
            message(WARNING "Static framework '${fw_name}' not found under Addons/Frameworks")
        endif()
    endforeach()
    list(APPEND RUNTIME_SOURCES ${STATIC_ADDON_SOURCES})
else()
    list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Runtime/Core/BuiltinModules\\.(cpp|h)")
endif()

if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    add_library(RvelentKernel SHARED ${KERNEL_SOURCES} ${INTERFACE_HEADERS})
    target_compile_definitions(RvelentKernel
        PUBLIC  RVELENT_BUILD_SHARED=1
        PRIVATE RVELENT_KERNEL_EXPORTS=1
    )
    if(WIN32)
        set_target_properties(RvelentKernel PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()

    add_library(RvelentRuntime SHARED ${RUNTIME_SOURCES})
    target_compile_definitions(RvelentRuntime
        PRIVATE RVELENT_RUNTIME_EXPORTS=1
    )
    if(WIN32)
        set_target_properties(RvelentRuntime PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
else()
    add_library(RvelentKernel STATIC ${KERNEL_SOURCES} ${INTERFACE_HEADERS})
    add_library(RvelentRuntime STATIC ${RUNTIME_SOURCES})
endif()

source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${KERNEL_SOURCES} ${INTERFACE_HEADERS})
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${RUNTIME_SOURCES})
set_target_properties(RvelentKernel PROPERTIES FOLDER "Rvelent")
set_target_properties(RvelentRuntime PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentKernel
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/Source
    PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
)

target_link_libraries(RvelentKernel
    PUBLIC
        spdlog::spdlog
        glm::glm
)
if(UNIX AND NOT APPLE)
    target_link_libraries(RvelentKernel PRIVATE ${CMAKE_DL_LIBS})
endif()
if(WIN32)
    target_link_libraries(RvelentKernel PRIVATE shell32 ole32)
endif()

if(RVELENT_SHIPPING)
    target_compile_definitions(RvelentKernel PUBLIC RVELENT_SHIPPING=1)
endif()

target_include_directories(RvelentRuntime
    PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
)

target_link_libraries(RvelentRuntime
    PUBLIC
        RvelentKernel
)

if(STATIC_ADDON_PUBLIC_INCLUDES)
    target_include_directories(RvelentRuntime PUBLIC ${STATIC_ADDON_PUBLIC_INCLUDES})
endif()

# .rinterface contract packs stay opt-in: only add-ons that link a contract target
# receive its Include/ path. Attach their headers as IDE browsing metadata only.
if(ADDON_INTERFACE_HEADERS)
    target_sources(RvelentRuntime PRIVATE ${ADDON_INTERFACE_HEADERS})
    source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${ADDON_INTERFACE_HEADERS})
endif()

# Standalone SDK target for external .rmodule / .rframework / .rplugin / .rextension binaries
add_library(RvelentSDK INTERFACE)
target_link_libraries(RvelentSDK INTERFACE RvelentRuntime RvelentKernel)

# --- 5. ADD-ONS (Addons/Modules, Addons/Frameworks, Addons/Plugins, Addons/Extensions) ---
function(rv_configure_addon_from_dir addon_dir addon_name target_name)
    set(addon_cmake "${addon_dir}/${addon_name}.cmake")
    if(EXISTS "${addon_cmake}")
        include("${addon_cmake}")
        if(COMMAND "rv_configure_addon_${addon_name}")
            cmake_language(CALL "rv_configure_addon_${addon_name}" "${target_name}")
        endif()
    endif()
endfunction()

if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    foreach(addon_name IN LISTS STATIC_MODULE_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons/Modules" "${addon_name}" ".rmodule" addon_dir)
        if(addon_dir)
            rv_configure_addon_from_dir("${addon_dir}" "${addon_name}" RvelentRuntime)
        endif()
    endforeach()
    foreach(fw_name IN LISTS STATIC_FRAMEWORK_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons/Frameworks" "${fw_name}" ".rframework" fw_dir)
        if(fw_dir)
            rv_configure_addon_from_dir("${fw_dir}" "${fw_name}" RvelentRuntime)
        endif()
    endforeach()
else()
    function(rv_add_source_addons_by_ext addon_root manifest_ext addon_folder)
        file(GLOB_RECURSE manifest_files CONFIGURE_DEPENDS "${addon_root}/*${manifest_ext}")
        foreach(manifest_path IN LISTS manifest_files)
            get_filename_component(addon_dir "${manifest_path}" DIRECTORY)
            get_filename_component(addon_name "${manifest_path}" NAME_WE)
            if(TARGET ${addon_name})
                continue()
            endif()
            file(GLOB_RECURSE addon_sources CONFIGURE_DEPENDS
                "${addon_dir}/Source/*.cpp"
                "${addon_dir}/Source/*.h"
                "${addon_dir}/Public/*.h"
            )
            if(addon_sources)
                add_library(${addon_name} SHARED ${addon_sources})
                set_target_properties(${addon_name} PROPERTIES
                    FOLDER "Rvelent/Addons/${addon_folder}"
                    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                )
                if(WIN32)
                    set_target_properties(${addon_name} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
                endif()
                if(EXISTS "${addon_dir}/Public")
                    target_include_directories(${addon_name} PUBLIC "${addon_dir}/Public")
                endif()
                target_link_libraries(${addon_name} PRIVATE RvelentSDK)
                rv_configure_addon_from_dir("${addon_dir}" "${addon_name}" ${addon_name})
                source_group(TREE "${addon_dir}" FILES ${addon_sources})
            endif()
        endforeach()
    endfunction()

    rv_add_source_addons_by_ext("${CMAKE_SOURCE_DIR}/Addons/Modules"    ".rmodule"    "Modules")
    rv_add_source_addons_by_ext("${CMAKE_SOURCE_DIR}/Addons/Frameworks" ".rframework" "Frameworks")
    rv_add_source_addons_by_ext("${CMAKE_SOURCE_DIR}/Addons/Plugins"    ".rplugin"    "Plugins")
    rv_add_source_addons_by_ext("${CMAKE_SOURCE_DIR}/Addons/Extensions" ".rextension" "Extensions")
endif()

# --- 6. APPLICATIONS: RVELENT EDITOR ---
if(RVELENT_BUILD_EDITOR)
    file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.h"
    )

    add_executable(RvelentEditor ${EDITOR_SOURCES})
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${EDITOR_SOURCES})

    set_target_properties(RvelentEditor PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentEditor>"
    )

    target_include_directories(RvelentEditor
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui"
    )

    target_link_libraries(RvelentEditor
        PRIVATE
            RvelentRuntime
            imgui
    )

    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
endif()

# --- 7. APPLICATIONS: RVELENT GAME ---
if(RVELENT_BUILD_GAME)
    file(GLOB_RECURSE LAUNCH_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Runtime/Launch/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Runtime/Launch/*.h"
    )

    add_executable(RvelentGame ${LAUNCH_SOURCES})
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${LAUNCH_SOURCES})
    set_target_properties(RvelentGame PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentGame>"
    )
    target_link_libraries(RvelentGame PRIVATE RvelentRuntime)
endif()

# --- 8. APPLICATIONS: RVELENT PROGRAM (Minimal Headless Kernel & Simulation Host) ---
if(RVELENT_BUILD_PROGRAM)
    file(GLOB_RECURSE PROGRAM_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Program/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Program/*.h"
    )

    add_executable(RvelentProgram ${PROGRAM_SOURCES})
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${PROGRAM_SOURCES})
    set_target_properties(RvelentProgram PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentProgram>"
    )
    target_link_libraries(RvelentProgram PRIVATE RvelentRuntime)
endif()

# --- 9. VERSIONED ENGINE SDK INSTALL (COMPONENT RvelentSDK) ---
# Normal preset builds still emit to Bin/ and Bin/Lib/; this only populates the
# configured prefix when `cmake --install` is invoked explicitly.
if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    include(CMakePackageConfigHelpers)

    set(RVELENT_SDK_TARGETS RvelentKernel RvelentRuntime)
    if(TARGET Scene_EnTT)
        list(APPEND RVELENT_SDK_TARGETS Scene_EnTT)
    endif()
    if(TARGET Render_Diligent)
        list(APPEND RVELENT_SDK_TARGETS Render_Diligent)
    endif()
    if(TARGET Audio_SDL)
        list(APPEND RVELENT_SDK_TARGETS Audio_SDL)
    endif()
    if(TARGET Physics_Jolt)
        list(APPEND RVELENT_SDK_TARGETS Physics_Jolt)
    endif()
    install(TARGETS ${RVELENT_SDK_TARGETS}
        RUNTIME DESTINATION "bin/$<CONFIG>" COMPONENT RvelentSDK
        LIBRARY DESTINATION "lib/$<CONFIG>" COMPONENT RvelentSDK
        ARCHIVE DESTINATION "lib/$<CONFIG>" COMPONENT RvelentSDK
    )

    install(FILES $<TARGET_FILE:spdlog>
        DESTINATION "lib/$<CONFIG>" RENAME spdlog.lib COMPONENT RvelentSDK)
    install(FILES $<TARGET_FILE:glm>
        DESTINATION "lib/$<CONFIG>" RENAME glm.lib COMPONENT RvelentSDK)

    foreach(rv_sdk_dir Kernel Interfaces Runtime)
        install(DIRECTORY "${CMAKE_SOURCE_DIR}/Source/${rv_sdk_dir}"
            DESTINATION "include/Source"
            COMPONENT RvelentSDK
            FILES_MATCHING PATTERN "*.h")
    endforeach()

    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Modules/ECS/Scene_EnTT/Public/"
        DESTINATION "include/Addons/Scene_EnTT"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Modules/Rendering/Render_Diligent/Public/"
        DESTINATION "include/Addons/Render_Diligent"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Modules/Audio/Audio_SDL/Public/"
        DESTINATION "include/Addons/Audio_SDL"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Modules/Physics/Physics_Jolt/Public/"
        DESTINATION "include/Addons/Physics_Jolt"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Interfaces/Diagnostics/Sample_TelemetryBridge/Include/"
        DESTINATION "include/Addons/Interfaces/Sample_TelemetryBridge"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")

    install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/spdlog/include/"
        DESTINATION "include/ThirdParty/spdlog" COMPONENT RvelentSDK)
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/glm/glm/"
        DESTINATION "include/ThirdParty/glm/glm" COMPONENT RvelentSDK)
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/EnTT/src/"
        DESTINATION "include/ThirdParty/EnTT" COMPONENT RvelentSDK)

    configure_package_config_file(
        "${CMAKE_SOURCE_DIR}/cmake/RvelentConfig.cmake.in"
        "${CMAKE_BINARY_DIR}/RvelentConfig.cmake"
        INSTALL_DESTINATION "lib/cmake/Rvelent"
    )
    write_basic_package_version_file(
        "${CMAKE_BINARY_DIR}/RvelentConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMinorVersion
    )
    install(FILES
        "${CMAKE_BINARY_DIR}/RvelentConfig.cmake"
        "${CMAKE_BINARY_DIR}/RvelentConfigVersion.cmake"
        "${CMAKE_SOURCE_DIR}/cmake/RvelentAddons.cmake"
        DESTINATION "lib/cmake/Rvelent"
        COMPONENT RvelentSDK)
endif()
