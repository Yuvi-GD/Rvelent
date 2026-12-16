function(rv_configure_interface_Rvelent_Navigation target_name)
    target_include_directories(${target_name} INTERFACE
        "${CMAKE_CURRENT_LIST_DIR}/Include"
    )
endfunction()
