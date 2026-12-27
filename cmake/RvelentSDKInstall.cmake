# Versioned Engine SDK install rules (COMPONENT RvelentSDK).

if(NOT RVELENT_SHARED_RUNTIME OR RVELENT_SHIPPING)
    return()
endif()

include(CMakePackageConfigHelpers)

set(RVELENT_SDK_TARGETS RvelentCore)
foreach(rv_addon Scene Renderer Audio Physics Assets GameUI Threading)
    if(TARGET ${rv_addon})
        list(APPEND RVELENT_SDK_TARGETS ${rv_addon})
    endif()
endforeach()
install(TARGETS ${RVELENT_SDK_TARGETS}
    RUNTIME DESTINATION "bin/$<CONFIG>" COMPONENT RvelentSDK
    LIBRARY DESTINATION "lib/$<CONFIG>" COMPONENT RvelentSDK
    ARCHIVE DESTINATION "lib/$<CONFIG>" COMPONENT RvelentSDK
)

install(FILES $<TARGET_FILE:spdlog>
    DESTINATION "lib/$<CONFIG>" RENAME spdlog.lib COMPONENT RvelentSDK)
install(FILES $<TARGET_FILE:glm>
    DESTINATION "lib/$<CONFIG>" RENAME glm.lib COMPONENT RvelentSDK)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/Source/Core"
    DESTINATION "include/Source"
    COMPONENT RvelentSDK
    FILES_MATCHING PATTERN "*.h")

install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Frameworks/Scene/Public/"
    DESTINATION "include/Addons/Scene"
    COMPONENT RvelentSDK
    FILES_MATCHING PATTERN "*.h")
foreach(rv_mod Renderer Audio Physics Assets GameUI Threading)
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/Addons/Modules/${rv_mod}/Public/"
        DESTINATION "include/Addons/${rv_mod}"
        COMPONENT RvelentSDK
        FILES_MATCHING PATTERN "*.h")
endforeach()

install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/spdlog/include/"
    DESTINATION "include/ThirdParty/spdlog" COMPONENT RvelentSDK)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/glm/glm/"
    DESTINATION "include/ThirdParty/glm/glm" COMPONENT RvelentSDK)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/ThirdParty/EnTT/src/"
    DESTINATION "include/ThirdParty/EnTT" COMPONENT RvelentSDK)

configure_package_config_file(
    "${CMAKE_SOURCE_DIR}/cmake/RvelentConfig.cmake.in"
    "${CMAKE_BINARY_DIR}/RvelentConfig.cmake"
    INSTALL_DESTINATION "lib/cmake/Rvelent"
)
write_basic_package_version_file(
    "${CMAKE_BINARY_DIR}/RvelentConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMinorVersion
)
install(FILES
    "${CMAKE_BINARY_DIR}/RvelentConfig.cmake"
    "${CMAKE_BINARY_DIR}/RvelentConfigVersion.cmake"
    "${CMAKE_SOURCE_DIR}/cmake/RvelentAddons.cmake"
    DESTINATION "lib/cmake/Rvelent"
    COMPONENT RvelentSDK)
