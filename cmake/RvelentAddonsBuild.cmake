# Unified .raddon discovery and target wiring (static in shipping/monolithic builds, shared DLLs in dev).

function(rv_configure_addon_from_dir addon_dir addon_name target_name)
    set(addon_cmake "${addon_dir}/${addon_name}.cmake")
    if(EXISTS "${addon_cmake}")
        include("${addon_cmake}")
        if(COMMAND "rv_configure_addon_${addon_name}")
            cmake_language(CALL "rv_configure_addon_${addon_name}" "${target_name}")
        endif()
    endif()
endfunction()

if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    foreach(addon_name IN LISTS STATIC_ADDON_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons" "${addon_name}" addon_dir)
        if(addon_dir)
            rv_configure_addon_from_dir("${addon_dir}" "${addon_name}" RvelentCore)
        endif()
    endforeach()
    return()
endif()

file(GLOB_RECURSE addon_manifest_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/Addons/*.raddon")
foreach(manifest_path IN LISTS addon_manifest_files)
    get_filename_component(addon_dir "${manifest_path}" DIRECTORY)
    get_filename_component(addon_name "${manifest_path}" NAME_WE)
    if(TARGET ${addon_name})
        continue()
    endif()
    file(GLOB_RECURSE addon_sources CONFIGURE_DEPENDS
        "${addon_dir}/Source/*.cpp"
        "${addon_dir}/Source/*.h"
        "${addon_dir}/Public/*.h"
    )
    if(addon_sources)
        add_library(${addon_name} SHARED ${addon_sources})
        set_target_properties(${addon_name} PROPERTIES
            FOLDER "Rvelent/Addons"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        )
        if(WIN32)
            set_target_properties(${addon_name} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
        endif()
        if(EXISTS "${addon_dir}/Public")
            target_include_directories(${addon_name} PUBLIC "${addon_dir}/Public")
        endif()
        target_link_libraries(${addon_name} PRIVATE RvelentSDK)
        rv_configure_addon_from_dir("${addon_dir}" "${addon_name}" ${addon_name})
        source_group(TREE "${addon_dir}" FILES ${addon_sources})
    endif()
endforeach()
