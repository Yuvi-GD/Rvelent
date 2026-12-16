function(rv_configure_addon_Sample_GameFramework target_name)
    if(TARGET Scene_EnTT)
        target_link_libraries(${target_name} PRIVATE Scene_EnTT)
    endif()
    # Optional render hook: the service contract is header-only, so the framework
    # never links Render_Diligent.dll and stays headless-safe.
    target_include_directories(${target_name} PRIVATE
        "${CMAKE_SOURCE_DIR}/Addons/Modules/Rendering/Render_Diligent/Public"
        "${CMAKE_SOURCE_DIR}/Addons/Modules/Audio/Audio_SDL/Public"
        "${CMAKE_SOURCE_DIR}/Addons/Modules/Physics/Physics_Jolt/Public")
endfunction()
