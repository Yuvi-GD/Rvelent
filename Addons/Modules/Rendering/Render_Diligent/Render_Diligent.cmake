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

if(RVELENT_BUILD_EDITOR AND NOT RVELENT_SHIPPING)
    rv_use_thirdparty(SDL3)
    if(NOT TARGET imgui)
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
    endif()
    set(DILIGENT_DEAR_IMGUI_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/imgui" CACHE PATH "Path to Dear ImGui docking" FORCE)
endif()

rv_use_thirdparty(DiligentCore)
rv_use_thirdparty(DiligentTools)

function(rv_configure_addon_Render_Diligent target_name)
    target_compile_definitions(${target_name} PUBLIC RVELENT_RENDERER_DILIGENT=1)
    target_include_directories(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentCore")
    target_link_libraries(${target_name} PRIVATE Diligent-Common Diligent-GraphicsTools)
    if(RVELENT_BUILD_EDITOR AND NOT RVELENT_SHIPPING)
        target_compile_definitions(${target_name} PRIVATE RVELENT_HAS_EDITOR_BRIDGE=1)
        target_sources(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends/imgui_impl_sdl3.cpp")
        target_include_directories(${target_name} PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui"
            "${CMAKE_SOURCE_DIR}/ThirdParty/imgui/backends"
        )
        target_link_libraries(${target_name} PRIVATE SDL3::SDL3 imgui Diligent-Imgui)
    endif()
    if(WIN32)
        target_link_libraries(${target_name} PRIVATE Diligent-GraphicsEngineD3D12-static)
    elseif(APPLE)
        target_link_libraries(${target_name} PRIVATE Diligent-GraphicsEngineMetal-static)
    else()
        target_link_libraries(${target_name} PRIVATE Diligent-GraphicsEngineVk-static)
    endif()
endfunction()
