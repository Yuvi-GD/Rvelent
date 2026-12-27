# Dear ImGui (Editor-owned) and RvelentEditor executable.
# Defined before RvelentAddonsBuild.cmake so optional editor bridges (e.g. Renderer) can link imgui.

if(NOT RVELENT_BUILD_EDITOR OR RVELENT_SHIPPING)
    return()
endif()

set(_rv_imgui_srcs
    "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/imgui.cpp"
    "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/imgui_demo.cpp"
    "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/imgui_draw.cpp"
    "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/imgui_tables.cpp"
    "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/imgui_widgets.cpp"
)
if(RVELENT_SHARED_RUNTIME)
    add_library(imgui SHARED ${_rv_imgui_srcs})
    set_target_properties(imgui PROPERTIES
        FOLDER "ThirdParty"
        WINDOWS_EXPORT_ALL_SYMBOLS ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    )
else()
    add_library(imgui STATIC ${_rv_imgui_srcs})
    set_target_properties(imgui PROPERTIES FOLDER "ThirdParty")
endif()
target_include_directories(imgui PUBLIC "${CMAKE_SOURCE_DIR}/ThirdParty/imgui")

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

target_link_libraries(RvelentEditor PRIVATE RvelentCore imgui)
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT RvelentEditor)
