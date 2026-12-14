add_library(Sample_Profiler SHARED
    Source/SampleProfilerModule.cpp
)
set_target_properties(Sample_Profiler PROPERTIES
    FOLDER "Rvelent/Modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
)
target_link_libraries(Sample_Profiler PRIVATE RvelentSDK)
