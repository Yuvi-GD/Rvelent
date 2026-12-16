cmake_minimum_required(VERSION 3.30)
project(ExternalSampleAddon LANGUAGES CXX)

find_package(Rvelent CONFIG REQUIRED)

rv_add_external_addon(
    NAME ExternalSample
    SOURCES Source/ExternalSamplePlugin.cpp
    REQUIRES Rvelent::Scene_EnTT Rvelent::Sample_TelemetryBridge
)
