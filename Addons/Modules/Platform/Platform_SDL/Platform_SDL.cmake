rv_use_thirdparty(SDL3)

function(rv_configure_addon_Platform_SDL target_name)
    target_link_libraries(${target_name} PRIVATE SDL3::SDL3)
endfunction()
