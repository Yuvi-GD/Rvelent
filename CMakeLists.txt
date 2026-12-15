cmake_minimum_required(VERSION 3.30)
project(Rvelent VERSION 0.1.0 LANGUAGES CXX C)

# --- 1. GLOBAL SETTINGS ---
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
option(RVELENT_ENABLE_TETHER  "Enable UI_Tether runtime UI module" ON)
option(RVELENT_SHARED_RUNTIME "Build RvelentRuntime as a shared library (enables external dynamic add-ons)" OFF)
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

# Minimal Kernel dependencies
rv_use_thirdparty(EnTT)
rv_use_thirdparty(glm)
rv_use_thirdparty(spdlog)

# --- 4. RVELENT KERNEL RUNTIME LIBRARY ---
file(GLOB_RECURSE RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.h"
)
# Launch/ holds the standalone game entry point (linked only into RvelentGame).
list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Runtime/Launch/.*")

set(STATIC_ADDON_NAMES "Threading_Default" "Platform_SDL" "Assets_glTF")
if(RVELENT_RENDERER STREQUAL "Diligent")
    list(APPEND STATIC_ADDON_NAMES "Render_Diligent")
endif()
if(RVELENT_ENABLE_TETHER)
    list(APPEND STATIC_ADDON_NAMES "UI_Tether")
endif()

set(STATIC_ADDON_SOURCES "")
if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    foreach(addon_name IN LISTS STATIC_ADDON_NAMES)
        file(GLOB_RECURSE addon_srcs CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/Addons/Modules/${addon_name}/Source/*.cpp")
        list(APPEND STATIC_ADDON_SOURCES ${addon_srcs})
    endforeach()
    list(APPEND RUNTIME_SOURCES ${STATIC_ADDON_SOURCES})
else()
    list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Engine/Core/BuiltinModules\\.(cpp|h)")
endif()

if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    add_library(RvelentRuntime SHARED ${RUNTIME_SOURCES})
    target_compile_definitions(RvelentRuntime
        PUBLIC  RVELENT_BUILD_SHARED=1
        PRIVATE RVELENT_RUNTIME_EXPORTS=1
    )
    if(WIN32)
        set_target_properties(RvelentRuntime PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
else()
    add_library(RvelentRuntime STATIC ${RUNTIME_SOURCES})
endif()
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${RUNTIME_SOURCES})
set_target_properties(RvelentRuntime PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentRuntime
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/Source
    PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
)

target_link_libraries(RvelentRuntime
    PUBLIC
        EnTT::EnTT
        glm::glm
        spdlog::spdlog
)
if(UNIX AND NOT APPLE)
    target_link_libraries(RvelentRuntime PRIVATE ${CMAKE_DL_LIBS})
endif()

if(RVELENT_SHIPPING)
    target_compile_definitions(RvelentRuntime PUBLIC RVELENT_SHIPPING=1)
endif()

# Standalone SDK target for external .rmodule / .rplugin / .rextension binaries
add_library(RvelentSDK INTERFACE)
target_link_libraries(RvelentSDK INTERFACE RvelentRuntime)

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
    foreach(addon_name IN LISTS STATIC_ADDON_NAMES)
        rv_configure_addon_from_dir("${CMAKE_SOURCE_DIR}/Addons/Modules/${addon_name}" "${addon_name}" RvelentRuntime)
    endforeach()
else()
    function(rv_add_source_addons addon_root addon_folder)
        file(GLOB addon_dirs CONFIGURE_DEPENDS "${addon_root}/*")
        foreach(addon_dir IN LISTS addon_dirs)
            if(IS_DIRECTORY "${addon_dir}")
                file(GLOB addon_sources CONFIGURE_DEPENDS "${addon_dir}/Source/*.cpp")
                if(addon_sources)
                    get_filename_component(addon_name "${addon_dir}" NAME)
                    add_library(${addon_name} SHARED ${addon_sources})
                    set_target_properties(${addon_name} PROPERTIES
                        FOLDER "Rvelent/Addons/${addon_folder}"
                        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                    )
                    target_link_libraries(${addon_name} PRIVATE RvelentSDK)
                    rv_configure_addon_from_dir("${addon_dir}" "${addon_name}" ${addon_name})
                    source_group(TREE "${addon_root}" FILES ${addon_sources})
                endif()
            endif()
        endforeach()
    endfunction()

    rv_add_source_addons("${CMAKE_SOURCE_DIR}/Addons/Modules" "Modules")
    rv_add_source_addons("${CMAKE_SOURCE_DIR}/Addons/Plugins" "Plugins")
    if(RVELENT_BUILD_EDITOR)
        rv_add_source_addons("${CMAKE_SOURCE_DIR}/Addons/Extensions" "Extensions")
    endif()
endif()

# --- 6. RVELENT GAME LIBRARY ---
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Game/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Game/*.h"
)

add_library(RvelentGameLib STATIC ${GAME_SOURCES})
source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${GAME_SOURCES})
set_target_properties(RvelentGameLib PROPERTIES FOLDER "Rvelent")
target_link_libraries(RvelentGameLib PUBLIC RvelentRuntime)

# --- 7. APPLICATIONS: RVELENT EDITOR ---
if(RVELENT_BUILD_EDITOR)
    # Temporary Editor backend bridge deps (removed from Editor in Phase 3)
    rv_use_thirdparty(SDL3)
    if(EXISTS "${CMAKE_SOURCE_DIR}/Addons/Modules/Render_Diligent/Render_Diligent.cmake")
        include("${CMAKE_SOURCE_DIR}/Addons/Modules/Render_Diligent/Render_Diligent.cmake")
    endif()

    file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.h"
    )

    add_executable(RvelentEditor
        ${EDITOR_SOURCES}
        "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends/imgui_impl_sdl3.cpp"
    )
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${EDITOR_SOURCES})

    set_target_properties(RvelentEditor PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentEditor>"
    )

    target_include_directories(RvelentEditor
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools"
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends"
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"
    )

    target_link_libraries(RvelentEditor
        PRIVATE
            RvelentRuntime
            SDL3::SDL3
            Diligent-Common
            Diligent-Imgui
    )
    target_compile_definitions(RvelentEditor
        PRIVATE
            $<$<PLATFORM_ID:Windows>:PLATFORM_WIN32=1>
            $<$<PLATFORM_ID:Linux>:PLATFORM_LINUX=1>
            $<$<PLATFORM_ID:Darwin>:PLATFORM_MACOS=1>
    )

    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
endif()

# --- 8. APPLICATIONS: RVELENT GAME ---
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
    target_link_libraries(RvelentGame PRIVATE RvelentGameLib)
endif()
