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
        # Fast Windows dev build: D3D12 only (skip OpenGL, D3D11, Vulkan, glslang, SPIRV-Tools)
        set(DILIGENT_NO_OPENGL ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_VULKAN ON CACHE BOOL "" FORCE)
        set(DILIGENT_NO_GLSLANG ON CACHE BOOL "" FORCE)
    endif()

    add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore"  "${CMAKE_BINARY_DIR}/deps/DiligentCore")
    add_subdirectory("${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools" "${CMAKE_BINARY_DIR}/deps/DiligentTools")
endif()
unset(CMAKE_FOLDER)

# --- 4. RVELENT RUNTIME LIBRARY ---
file(GLOB_RECURSE RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Runtime/*.h"
)

if(RVELENT_RENDERER STREQUAL "Diligent")
    file(GLOB_RECURSE RENDERER_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Modules/Render_Diligent/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Modules/Render_Diligent/*.h"
    )
endif()

add_library(RvelentRuntime STATIC
    ${RUNTIME_SOURCES}
    ${RENDERER_SOURCES}
)

set_target_properties(RvelentRuntime PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentRuntime
    PUBLIC
        ${CMAKE_SOURCE_DIR}/Source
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

# --- 5. RVELENT EDITOR EXECUTABLE ---
if(RVELENT_BUILD_EDITOR)
    file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Editor/*.h"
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
            RvelentRuntime
            Diligent-Imgui
    )

    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
endif()
