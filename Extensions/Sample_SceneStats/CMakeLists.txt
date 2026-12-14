add_library(Sample_SceneStats SHARED
    Source/SampleSceneStatsExtension.cpp
)
set_target_properties(Sample_SceneStats PROPERTIES
    FOLDER "Rvelent/Extensions"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
)
target_link_libraries(Sample_SceneStats PRIVATE RvelentSDK)
