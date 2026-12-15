function(rv_configure_addon_Scene_EnTT target_name)
    rv_use_thirdparty(EnTT)
    target_include_directories(${target_name}
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
    )
    target_link_libraries(${target_name} PRIVATE EnTT::EnTT glm::glm)
endfunction()
