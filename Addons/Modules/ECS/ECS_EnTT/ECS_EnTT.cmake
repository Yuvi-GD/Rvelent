function(rv_configure_addon_ECS_EnTT target_name)
    rv_use_thirdparty(EnTT)
    target_link_libraries(${target_name} PUBLIC EnTT::EnTT)
endfunction()
