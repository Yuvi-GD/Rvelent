function(rv_configure_addon_Scene_EnTT target_name)
    rv_use_thirdparty(EnTT)
    target_include_directories(${target_name}
        PUBLIC  "${CMAKE_CURRENT_LIST_DIR}/Public"
        PRIVATE
            "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
            "${CMAKE_SOURCE_DIR}/Addons/Modules/Physics/Physics_Jolt/Public"
    )
    target_link_libraries(${target_name} PUBLIC EnTT::EnTT glm::glm)
    target_compile_definitions(${target_name} PUBLIC ENTT_USE_ATOMIC=1)
    if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
        target_compile_definitions(${target_name}
            PRIVATE ENTT_API_EXPORT=1
            PUBLIC  ENTT_API_IMPORT=1
        )
    endif()
endfunction()
