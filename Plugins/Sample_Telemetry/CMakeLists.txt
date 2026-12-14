add_library(Sample_Telemetry SHARED
    Source/SampleTelemetryPlugin.cpp
)
set_target_properties(Sample_Telemetry PROPERTIES
    FOLDER "Rvelent/Plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
)
target_link_libraries(Sample_Telemetry PRIVATE RvelentSDK)
