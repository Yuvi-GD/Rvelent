# RvelentCore (merged Kernel + Runtime + private SDL3 Platform) and RvelentSDK interface target.

rv_use_thirdparty(spdlog)
rv_use_thirdparty(glm)
rv_use_thirdparty(SDL3)

function(rv_find_addon_dir addon_root addon_name out_dir_var)
    file(GLOB_RECURSE _rv_addon_manifests CONFIGURE_DEPENDS
        "${addon_root}/*/${addon_name}.raddon"
    )
    if(_rv_addon_manifests)
        list(GET _rv_addon_manifests 0 _rv_addon_manifest)
        get_filename_component(_rv_addon_dir "${_rv_addon_manifest}" DIRECTORY)
        set(${out_dir_var} "${_rv_addon_dir}" PARENT_SCOPE)
    else()
        set(${out_dir_var} "" PARENT_SCOPE)
    endif()
endfunction()

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/Core/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/Core/*.h"
)

set(STATIC_ADDON_NAMES "Threading" "Scene" "Assets" "Audio" "Physics")
if(RVELENT_RENDERER STREQUAL "Diligent")
    list(APPEND STATIC_ADDON_NAMES "Renderer")
endif()
if(RVELENT_ENABLE_TETHER)
    list(APPEND STATIC_ADDON_NAMES "GameUI")
endif()

set(STATIC_ADDON_SOURCES "")
set(STATIC_ADDON_PUBLIC_INCLUDES "")
if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    foreach(addon_name IN LISTS STATIC_ADDON_NAMES)
        rv_find_addon_dir("${CMAKE_SOURCE_DIR}/Addons" "${addon_name}" addon_dir)
        if(addon_dir)
            file(GLOB_RECURSE addon_srcs CONFIGURE_DEPENDS
                "${addon_dir}/Source/*.cpp"
                "${addon_dir}/Source/*.h"
                "${addon_dir}/Public/*.h"
            )
            list(APPEND STATIC_ADDON_SOURCES ${addon_srcs})
            if(EXISTS "${addon_dir}/Public")
                list(APPEND STATIC_ADDON_PUBLIC_INCLUDES "${addon_dir}/Public")
            endif()
        else()
            message(WARNING "Static add-on '${addon_name}' not found under Addons/")
        endif()
    endforeach()
    list(APPEND CORE_SOURCES ${STATIC_ADDON_SOURCES})
else()
    list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/Core/Services/BuiltinModules\\.(cpp|h)")
endif()

set(RVELENT_ADDON_PUBLIC_INCLUDES
    "${CMAKE_SOURCE_DIR}/Addons/Modules/Renderer/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Modules/Physics/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Modules/Audio/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Modules/Assets/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Modules/GameUI/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Modules/Threading/Public"
    "${CMAKE_SOURCE_DIR}/Addons/Frameworks/Scene/Public"
)

if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)
    add_library(RvelentCore SHARED ${CORE_SOURCES})
    target_compile_definitions(RvelentCore
        PUBLIC  RVELENT_BUILD_SHARED=1
        PRIVATE RVELENT_CORE_EXPORTS=1
    )
    if(WIN32)
        set_target_properties(RvelentCore PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
else()
    add_library(RvelentCore STATIC ${CORE_SOURCES})
endif()

source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${CORE_SOURCES})
set_target_properties(RvelentCore PROPERTIES FOLDER "Rvelent")

target_include_directories(RvelentCore
    PUBLIC
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/Source
        ${RVELENT_ADDON_PUBLIC_INCLUDES}
        ${STATIC_ADDON_PUBLIC_INCLUDES}
    PRIVATE
        "${CMAKE_SOURCE_DIR}/ThirdParty/DiligentTools/ThirdParty/json/single_include"
)

target_link_libraries(RvelentCore
    PUBLIC
        spdlog::spdlog
        glm::glm
    PRIVATE
        SDL3::SDL3
)
if(UNIX AND NOT APPLE)
    target_link_libraries(RvelentCore PRIVATE ${CMAKE_DL_LIBS})
endif()
if(WIN32)
    target_link_libraries(RvelentCore PRIVATE shell32 ole32)
endif()
if(RVELENT_SHIPPING)
    target_compile_definitions(RvelentCore PUBLIC RVELENT_SHIPPING=1)
endif()

add_library(RvelentSDK INTERFACE)
target_link_libraries(RvelentSDK INTERFACE RvelentCore)
