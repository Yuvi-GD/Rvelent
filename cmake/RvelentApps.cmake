# Standalone runtime executables: RvelentGame and headless RvelentProgram (CI / AI / MCP).

if(RVELENT_BUILD_GAME)
    file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Game/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Game/*.h"
    )
    add_executable(RvelentGame ${GAME_SOURCES})
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${GAME_SOURCES})
    set_target_properties(RvelentGame PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentGame>"
    )
    target_link_libraries(RvelentGame PRIVATE RvelentCore)
endif()

if(RVELENT_BUILD_PROGRAM)
    file(GLOB_RECURSE PROGRAM_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/Source/Program/*.cpp"
        "${CMAKE_SOURCE_DIR}/Source/Program/*.h"
    )
    add_executable(RvelentProgram ${PROGRAM_SOURCES})
    source_group(TREE "${CMAKE_SOURCE_DIR}/Source" FILES ${PROGRAM_SOURCES})
    set_target_properties(RvelentProgram PROPERTIES
        FOLDER "Rvelent"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:RvelentProgram>"
    )
    target_link_libraries(RvelentProgram PRIVATE RvelentCore)
endif()
