function(rv_configure_addon_Assets_glTF target_name)
    target_include_directories(${target_name} PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/tinygltf"
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/stb"
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
    )
endfunction()
