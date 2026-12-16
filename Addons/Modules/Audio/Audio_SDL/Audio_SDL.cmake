rv_use_thirdparty(SDL3)

function(rv_configure_addon_Audio_SDL target_name)
    target_include_directories(${target_name} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/Public")
    target_link_libraries(${target_name} PRIVATE SDL3::SDL3)
    target_link_libraries(${target_name} PUBLIC glm::glm)
endfunction()
