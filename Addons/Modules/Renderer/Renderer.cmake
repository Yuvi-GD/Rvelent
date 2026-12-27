if(RVELENT_BUILD_EDITOR AND NOT RVELENT_SHIPPING)
    set(DILIGENT_DEAR_IMGUI_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/imgui" CACHE PATH "Path to Dear ImGui docking" FORCE)
endif()

rv_use_thirdparty(DiligentCore)
rv_use_thirdparty(DiligentTools)

function(rv_configure_addon_Renderer target_name)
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
