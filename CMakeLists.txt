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
set(RVELENT_RENDERER "Diligent" CACHE STRING "Active renderer plugin (Diligent)")
set_property(CACHE RVELENT_RENDERER PROPERTY STRINGS "Diligent")

option(RVELENT_BUILD_EDITOR   "Build RvelentEditor executable" ON)
option(RVELENT_BUILD_GAME     "Build standalone RvelentGame executable" ON)
option(RVELENT_ENABLE_TETHER  "Enable UI_Tether runtime UI plugin" ON)
option(RVELENT_SHARED_RUNTIME "Build RvelentRuntime as a shared library (enables external dynamic packages)" OFF)
option(RVELENT_SHIPPING       "Shipping security lock: disable external dynamic module/plugin discovery" OFF)

# --- 3. THIRD-PARTY DEPENDENCIES (Submodules in ThirdParty/, intermediates in build/deps/) ---
set(CMAKE_FOLDER "ThirdParty")
add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/SDL3"   "${CMAKE_BINARY_DIR}/deps/SDL3")
add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/EnTT"   "${CMAKE_BINARY_DIR}/deps/EnTT")
add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/glm"    "${CMAKE_BINARY_DIR}/deps/glm")
add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/spdlog" "${CMAKE_BINARY_DIR}/deps/spdlog")

if(RVELENT_ENABLE_TETHER)
    set(TETHER_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(TETHER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(TETHER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(TETHER_BUILD_RUNNERS OFF CACHE BOOL "" FORCE)
    set(TETHER_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/Tether" "${CMAKE_BINARY_DIR}/deps/Tether")
endif()

if(RVELENT_BUILD_EDITOR)
    set(DILIGENT_DEAR_IMGUI_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/imgui" CACHE PATH "Path to Dear ImGui docking" FORCE)
endif()

if(RVELENT_RENDERER STREQUAL "Diligent")
    set(DILIGENT_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
    set(DILIGENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(DILIGENT_NO_FORMAT_VALIDATION ON CACHE BOOL "" FORCE)
    set(DILIGENT_NO_NVAPI ON CACHE BOOL "" FORCE)

    if(WIN32)
        set(DILIGENT_NO_OPENGL ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_VULKAN ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_GLSLANG ON CACHE BOOL "" FORCE)
    endif()

    add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"  "${CMAKE_BINARY_DIR}/deps/DiligentCore")
    add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools" "${CMAKE_BINARY_DIR}/deps/DiligentTools")
endif()
unset(CMAKE_FOLDER)

# --- 4. RVELENT RUNTIME LIBRARY (Runtime/ Modules + Enabled Plugins/) ---
file(GLOB_RECURSE RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.h"
)
# Launch/ holds the standalone game entry point (linked only into RvelentGame).
list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Runtime/Launch/.*")

set(CORE_MODULE_SOURCES
    "${CMAKE_SOURCE_DIR}/Modules/Threading_Default/Source/ThreadPoolJobSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Threading_Default/Source/ThreadingModule.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Platform_SDL/Source/SDLInput.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Platform_SDL/Source/Window.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Platform_SDL/Source/SDLPlatformModule.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Assets_glTF/Source/GltfAssetImporter.cpp"
    "${CMAKE_SOURCE_DIR}/Modules/Assets_glTF/Source/GltfImporterModule.cpp"
)

if(RVELENT_RENDERER STREQUAL "Diligent")
    list(APPEND CORE_MODULE_SOURCES
        "${CMAKE_SOURCE_DIR}/Modules/Render_Diligent/Source/DiligentRenderer.cpp"
        "${CMAKE_SOURCE_DIR}/Modules/Render_Diligent/Source/DiligentRenderModule.cpp"
    )
endif()

if(RVELENT_ENABLE_TETHER)
    list(APPEND CORE_MODULE_SOURCES
        "${CMAKE_SOURCE_DIR}/Modules/UI_Tether/Source/TetherUISystem.cpp"
        "${CMAKE_SOURCE_DIR}/Modules/UI_Tether/Source/TetherUIModule.cpp"
    )
endif()

set(PLUGIN_SOURCES "")
if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    list(APPEND RUNTIME_SOURCES ${CORE_MODULE_SOURCES})
else()
    list(FILTER RUNTIME_SOURCES EXCLUDE REGEX ".*/Engine/Core/BuiltinModules\\.(cpp|h)")
endif()

if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    add_library(RvelentRuntime SHARED ${RUNTIME_SOURCES} ${PLUGIN_SOURCES})
    target_compile_definitions(RvelentRuntime
        PUBLIC  RVELENT_BUILD_SHARED=1
        PRIVATE RVELENT_RUNTIME_EXPORTS=1
    )
    if(WIN32)
        set_target_properties(RvelentRuntime PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
else()
    add_library(RvelentRuntime STATIC ${RUNTIME_SOURCES} ${PLUGIN_SOURCES})
endif()
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${RUNTIME_SOURCES} ${PLUGIN_SOURCES})
set_target_properties(RvelentRuntime PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentRuntime
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/Source
    PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/tinygltf"
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/stb"
)

target_link_libraries(RvelentRuntime
    PUBLIC
        SDL3::SDL3
        EnTT::EnTT
        glm::glm
        spdlog::spdlog
)

if(RVELENT_ENABLE_TETHER)
    target_compile_definitions(RvelentRuntime PUBLIC RVELENT_HAS_TETHER=1)
    target_link_libraries(RvelentRuntime PUBLIC Tether::tether)
endif()

if(RVELENT_SHIPPING)
    target_compile_definitions(RvelentRuntime PUBLIC RVELENT_SHIPPING=1)
endif()

if(RVELENT_RENDERER STREQUAL "Diligent")
    target_compile_definitions(RvelentRuntime PUBLIC RVELENT_RENDERER_DILIGENT=1)
    target_include_directories(RvelentRuntime
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"
    )
    target_link_libraries(RvelentRuntime
        PUBLIC
            Diligent-Common
            Diligent-GraphicsTools
    )
    if(WIN32)
        target_link_libraries(RvelentRuntime PUBLIC Diligent-GraphicsEngineD3D12-static)
    elseif(APPLE)
        target_link_libraries(RvelentRuntime PUBLIC Diligent-GraphicsEngineMetal-static)
    else()
        target_link_libraries(RvelentRuntime PUBLIC Diligent-GraphicsEngineVk-static)
    endif()
endif()

# Standalone SDK target for external .rmodule / .rplugin / .rextension binaries
add_library(RvelentSDK INTERFACE)
target_link_libraries(RvelentSDK INTERFACE RvelentRuntime)

if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    function(rv_add_source_packages package_root package_folder)
        file(GLOB package_dirs CONFIGURE_DEPENDS "${package_root}/*")
        foreach(package_dir IN LISTS package_dirs)
            if(IS_DIRECTORY "${package_dir}")
                file(GLOB package_sources CONFIGURE_DEPENDS "${package_dir}/Source/*.cpp")
                if(package_sources)
                    get_filename_component(package_name "${package_dir}" NAME)
                    add_library(${package_name} SHARED ${package_sources})
                    set_target_properties(${package_name} PROPERTIES
                        FOLDER "Rvelent/${package_folder}"
                        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
                    )
                    target_link_libraries(${package_name} PRIVATE RvelentSDK)
                    target_include_directories(${package_name} PRIVATE
                        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
                        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/tinygltf"
                        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/stb"
                        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"
                    )
                    source_group(TREE "${package_root}" FILES ${package_sources})
                endif()
            endif()
        endforeach()
    endfunction()

    rv_add_source_packages("${CMAKE_SOURCE_DIR}/Modules" "Modules")
    rv_add_source_packages("${CMAKE_SOURCE_DIR}/Plugins" "Plugins")
    if(RVELENT_BUILD_EDITOR)
        rv_add_source_packages("${CMAKE_SOURCE_DIR}/Extensions" "Extensions")
    endif()
endif()

# --- 5. RVELENT GAME LIBRARY ---
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Game/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Game/*.h"
)

add_library(RvelentGameLib STATIC ${GAME_SOURCES})
source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${GAME_SOURCES})
set_target_properties(RvelentGameLib PROPERTIES FOLDER "Rvelent")
target_link_libraries(RvelentGameLib PUBLIC RvelentRuntime)

# --- 6. APPLICATIONS: RVELENT EDITOR ---
if(RVELENT_BUILD_EDITOR)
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
            Diligent-Imgui
    )

    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
endif()

# --- 7. APPLICATIONS: RVELENT GAME (Standalone Runtime, zero Editor/ImGui) ---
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
