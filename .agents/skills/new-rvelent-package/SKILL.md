---
name: new-rvelent-package
description: >-
  Create a cross-platform dynamic Engine Module (.rmodule), Runtime Plugin (.rplugin),
  or Editor Extension (.rextension) using RvelentSDK. Use when asked to add a new module,
  plugin, extension, or swappable backend implementation in Rvelent.
---

# Creating a Rvelent Package

Follow this checklist to add a new native dynamic package without breaking cross-platform loading, DLL ownership, or shipping lockouts.

## 1. Choose the Package Kind

- **`.rmodule` (`Modules/<Id>/`)**: Engine backend subsystem (`EngineRuntime` scope), selected via `Config/EngineConfig.json` (`activeModules`). Reference: [Sample_Profiler](../../../Modules/Sample_Profiler/Sample_Profiler.rmodule).
- **`.rplugin` (`Plugins/<Id>/`)**: Runtime/gameplay feature (`GameRuntime` scope), enabled per project via `.rproj` (`enabledPlugins`). Reference: [Sample_Telemetry](../../../Plugins/Sample_Telemetry/Sample_Telemetry.rplugin).
- **`.rextension` (`Extensions/<Id>/`)**: Editor-only menu/panel/spawn tool (`EditorOnly` scope), bound via `IEditorExtension` & `IEditorHost`. Reference: [Sample_SceneStats](../../../Extensions/Sample_SceneStats/Sample_SceneStats.rextension).

## 2. Manifest Rules

- Keep `"binary"` as a **platform-agnostic stem** (no `.dll`, `.so`, `.dylib`, or `lib` prefix). `PackageManifestIO::ResolveSharedLibraryPath` resolves platform prefixes and extensions cleanly.
- Declare all provided (`provides`) and required (`requiresModules`, `requiresInterfaces`, `capabilities`) interfaces accurately so `ModuleRegistry` validates dependencies before `SDL_LoadObject`.

## 3. C++ Module & Ownership Rules

- Implement `Rvelent::IModule` and export via `RV_EXPORT_DYNAMIC_MODULE(ClassName, "PackageId")`.
- For `.rextension`, also implement `Rvelent::IEditorExtension` and export via `RV_EXPORT_EDITOR_EXTENSION(ExtClassName)`. Never include Dear ImGui inside `RvelentRuntime`.
- When registering services into `host.GetServices()`:
  - **Store the service inside the `IModule` class** and call `host.GetServices().RegisterExternal<Interface>(&m_Service)` in `Startup`, then `host.GetServices().Unregister<Interface>()` in `Shutdown` (before `SDL_UnloadObject` runs).
  - Hook per-frame updates via `host.GetScheduler().Schedule(UpdateStage::..., priority, name, fn)` and unschedule in `Shutdown`.

## 4. CMake & Output Directory

- Link `PRIVATE RvelentSDK` on a `SHARED` target.
- Set `RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"` and `LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"` so `ResolveSharedLibraryPath` finds the binary next to `RvelentEditor` / `RvelentGame`.
- Guard `add_subdirectory(...)` in root [CMakeLists.txt](../../../CMakeLists.txt) under `if(RVELENT_SHARED_RUNTIME AND NOT RVELENT_SHIPPING)`.

## 5. Verify

1. Reconfigure `cmake --preset windows-x64` and build the new target plus `RvelentEditor`.
2. Launch `RvelentEditor.exe` and verify the package appears as `Untrusted` (never auto-executed before approval) in **Window -> Modules & Plugins**, then test **Review & Trust...** -> **Trust & Enable** -> **Save & Restart**.
