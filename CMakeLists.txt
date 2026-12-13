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
set(RVELENT_RENDERER "Diligent" CACHE STRING "Active renderer backend (Diligent)")
set_property(CACHE RVELENT_RENDERER PROPERTY STRINGS "Diligent")

option(RVELENT_BUILD_EDITOR "Build RvelentEditor executable" ON)
option(RVELENT_BUILD_GAME   "Build standalone RvelentGame executable" ON)
option(RVELENT_ENABLE_TETHER "Integrate Tether UI for runtime UI" ON)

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

# --- 4. RVELENT BASE LIBRARY (Core, Platform HAL, Resource/VFS) ---
file(GLOB_RECURSE BASE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Base/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Base/*.h"
)

add_library(RvelentBase STATIC ${BASE_SOURCES})
set_target_properties(RvelentBase PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentBase
    PUBLIC
        ${CMAKE_SOURCE_DIR}/Source
)

target_link_libraries(RvelentBase
    PUBLIC
        SDL3::SDL3
        EnTT::EnTT
        glm::glm
        spdlog::spdlog
)

# --- 5. RVELENT ENGINE LIBRARY (Scene, ECS, Render, Physics, Audio, Runtime UI) ---
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Engine/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Engine/*.h"
)

if(NOT RVELENT_RENDERER STREQUAL "Diligent")
    list(FILTER ENGINE_SOURCES EXCLUDE REGEX ".*/Render/Diligent/.*")
endif()

add_library(RvelentEngineLib STATIC ${ENGINE_SOURCES})
set_target_properties(RvelentEngineLib PROPERTIES FOLDER "Rvelent")

target_link_libraries(RvelentEngineLib PUBLIC RvelentBase)

if(RVELENT_ENABLE_TETHER)
    target_compile_definitions(RvelentEngineLib PUBLIC RVELENT_HAS_TETHER=1)
    target_link_libraries(RvelentEngineLib PUBLIC Tether::tether)
endif()

if(RVELENT_RENDERER STREQUAL "Diligent")
    target_compile_definitions(RvelentEngineLib PUBLIC RVELENT_RENDERER_DILIGENT=1)
    target_include_directories(RvelentEngineLib
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"
    )
    target_link_libraries(RvelentEngineLib
        PUBLIC
            Diligent-Common
            Diligent-GraphicsTools
    )
    if(WIN32)
        target_link_libraries(RvelentEngineLib PUBLIC Diligent-GraphicsEngineD3D12-static)
    elseif(APPLE)
        target_link_libraries(RvelentEngineLib PUBLIC Diligent-GraphicsEngineMetal-static)
    else()
        target_link_libraries(RvelentEngineLib PUBLIC Diligent-GraphicsEngineVk-static)
    endif()
endif()

# --- 6. RVELENT GAME LIBRARY ---
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Game/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Game/*.h"
)

add_library(RvelentGameLib STATIC ${GAME_SOURCES})
set_target_properties(RvelentGameLib PROPERTIES FOLDER "Rvelent")
target_link_libraries(RvelentGameLib PUBLIC RvelentEngineLib)

# --- 7. APPLICATIONS: RVELENT EDITOR ---
if(RVELENT_BUILD_EDITOR)
    file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.h"
        "${CMAKE_SOURCE_DIR}/Source/Applications/Editor/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Applications/Editor/*.h"
    )

    add_executable(RvelentEditor
        ${EDITOR_SOURCES}
        "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends/imgui_impl_sdl3.cpp"
    )

    set_target_properties(RvelentEditor PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentEditor>"
    )

    target_include_directories(RvelentEditor
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends"
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"
    )

    target_link_libraries(RvelentEditor
        PRIVATE
            RvelentEngineLib
            Diligent-Imgui
    )

    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
endif()

# --- 8. APPLICATIONS: RVELENT GAME (Standalone Runtime, zero Editor/ImGui) ---
if(RVELENT_BUILD_GAME)
    file(GLOB_RECURSE RUNTIME_APP_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Applications/Runtime/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Applications/Runtime/*.h"
    )

    add_executable(RvelentGame ${RUNTIME_APP_SOURCES})
    set_target_properties(RvelentGame PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentGame>"
    )
    target_link_libraries(RvelentGame PRIVATE RvelentGameLib)
endif()
