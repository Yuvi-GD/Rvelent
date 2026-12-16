function(rv_configure_addon_Sample_Telemetry target_name)
    target_link_libraries(${target_name} PRIVATE Sample_TelemetryBridge)
endfunction()
