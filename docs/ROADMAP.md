# Rvelent Roadmap & Capability Status

This document tracks what is implemented today and which modular domains are ready for contributors. Check [CHANGELOG.md](../CHANGELOG.md) for recent engineering changes and handoffs before picking up a track.

---

## Completed Foundation

- **Thin Engine Kernel (`RvelentKernel`):** Pure OS/STL kernel (`RvelentEngine` / `IModuleHost`, `ServiceRegistry`, `UpdateScheduler`, pure C++ `EventBus`, `AddonRegistry`) with native `OSProcess` / `DynamicLibrary` loading, `Logs/Rvelent.log` file sink, `BootSpec` profiles (`Headless`, `App`, `Game`, `Editor`), and `CrashGuard` boot-lock quarantine. Zero EnTT/SDL3/Diligent/Tether/ImGui linkage in `RvelentKernel.dll` and `RvelentRuntime.dll`.
- **Unified Add-on System & SDK:** Five manifest-driven add-on kinds under `Addons/<KindPlural>/<Category>/<AddonName>/`: `.rinterface` multi-file contract bridges (discovered first), `.rmodule`, `.rframework`, `.rplugin`, and `.rextension`, each with per-addon `<AddonName>.cmake` build declarations referencing global `ThirdParty/`, loaded via `DynamicLibrary` (`RV_EXPORT_DYNAMIC_MODULE` / `RV_EXPORT_EDITOR_EXTENSION`), `RVELENT_SHARED_RUNTIME=ON` + `RvelentSDK` target, and one working sample per kind (`Sample_TelemetryBridge`, `Scene_EnTT`, `Sample_GameFramework`, `Sample_Telemetry`, `Sample_SceneStats`). Engine Frameworks, Plugins, and Extensions are discovered in one topologically sorted batch; dependency cycles are rejected with `AddonStatus::MissingDependency`; deferred dynamic modules validate `requiresModules`/`requiresInterfaces` topologically during `StartupAll`.
- **Cross-DLL Foundation:** Shared dynamic CRT (`/MD`, `/MDd`) across engine and `ThirdParty/`, recursive `Source/` + `Public/` add-on layouts, Windows dev-DLL symbol export, `ENTT_API_EXPORT`/`ENTT_API_IMPORT` for `Scene_EnTT`, `sdkVersion` + `toolchainFingerprint` binary handshake, and one chronological reverse-startup shutdown stack across static and dynamic add-ons.
- **Stack Profiles:** `BootSpec::stackProfile` + `allowedAddons`, `BootProfileIO::ApplyStackProfile`, `AddonRegistry::SetStackAllowlist`, curated `Config/Stacks/Stack_3DGame.json` and `Stack_HeadlessSim.json`, and `--stack <name>` CLI selection in `RvelentProgram` and `RvelentGame`. Engine add-ons outside an active stack allowlist are recorded `Disabled` (`Excluded by active stack profile`); `.rinterface` contracts and project-local plugins are not stack-filtered.
- **Concrete Audio Stack:** `Audio_SDL` provides SDL3 playback-device discovery, WAV/tone playback, per-voice/master gain, Z-Up primary-camera listener sync, smooth distance attenuation, active voice cleanup, and an SDL-header-free `IAudioService` SDK boundary. Headless stacks exclude the module and retain silent null-device behavior.
- **Versioned SDK Distribution:** `cmake --install <build> --config <Config> --prefix <prefix>` (`COMPONENT RvelentSDK`) installs runtime libraries, compiled `spdlog`/`glm`, SDK headers, and `RvelentConfig.cmake` + `RvelentAddons.cmake`. Out-of-tree add-ons build with `find_package(Rvelent CONFIG REQUIRED)` and `rv_add_external_addon(...)` against `Rvelent::Kernel`, `Rvelent::Runtime`, `Rvelent::SDK`, `Rvelent::Scene_EnTT`, `Rvelent::Render_Diligent`, and `Rvelent::Sample_TelemetryBridge`; `Samples/ExternalPlugin` is the reference consumer.
- **Security Boundaries:** Native add-on trust gate (`Config/TrustedAddons.json`) + approval UI, `CrashGuard` (`Logs/BootState.lock`, `Logs/CrashReport.log`) dirty-exit quarantine, VFS traversal guard (`SafeJoinUnder`), DLL-safe singletons (`RV_KERNEL_API` / `RV_RUNTIME_API`), and `RVELENT_SHIPPING=ON` compile-time lockout.
- **Core Runtime Modules & Frameworks:**
  - `Threading_Default` (`IJobSystem` thread-pool implementation)
  - `Scene_EnTT` (`.rmodule` providing `IWorldService`, Z-Up hierarchy, `GameManager`, and `SceneSerializer`)
  - `Sample_GameFramework` (`.rframework` linking `Scene_EnTT` directly for cross-DLL ECS storage parity)
  - `Platform_SDL` (`IWindow` / `IInputSystem` / native file dialogs / high-DPI `GetDisplayScale`)
  - `Assets_glTF` (`IAssetImporter` tinygltf import)
  - `Render_Diligent` (`IRenderer` D3D12 offscreen viewport consuming backend-agnostic `RenderSceneView` + `IEditorRenderBridge` via `DiligentEditorBridge`)
  - `UI_Tether` (`IUISystem` Tether ECS runtime HUD integration)
- **Detached Runtime, Headless Program, Game & Editor:** `SimulationSession` (`ISimulationSession`) drives project/level loading and simulation identically across headless `RvelentProgram` (`--project`, `--level`, `--simulate-steps`, `--profile`, `--stack`), standalone `RvelentGame`, and decoupled dockable `RvelentEditor` (**Outliner**, **Details** with per-property Undo/Reset, **Content Browser**, **Output Log**, **Undo History**, **Settings**, and **Add-ons** with **Interfaces / Modules / Frameworks / Extensions / Plugins** tabs + **Save & Restart**).

---

## Upcoming Tracks (Scaffolded Interfaces Ready)

| Domain | Target Interface / Entry Point | Next Milestone |
| :--- | :--- | :--- |
| **Audio Backend** | `IAudioService` (`Addons/Modules/Audio/Audio_SDL/Public/`) | Extend `Audio_SDL` from WAV/tone playback + distance attenuation toward stereo panning, reverb/mixer buses, audio assets, and richer spatial emitter components; keep the public service SDL-header-free. |
| **Physics Backend** | New `Physics` `.rinterface` contract + `IPhysicsSystem` | Implement Jolt Physics behind a swappable `.rmodule`, rigidbody/collider components, and PIE simulation wiring, scheduling its own fixed-step tick via `UpdateScheduler`. |
| **Job System Upgrade** | `IJobSystem` (`Source/Interfaces/Threading/IJobSystem.h`) | Parallel task graph backend (TaskFlow / EnkiTS `.rmodule`) with dependency DAGs and fiber/work-stealing execution. |
| **Cross-Platform Renderers** | `IRenderer` (`Source/Interfaces/Render/IRenderer.h`) | Extend the working Diligent D3D12 PBR/debug-line implementation to Vulkan (Linux/Windows), Metal (macOS), and WebGPU (Browser), plus shadows, IBL/material assets, skeletal mesh, and raytracing paths (`IGpuMesh`, `IMaterial`, `ITexture`). |
| **Animation & Navigation** | New `Animation` / `Navigation` `.rinterface` contracts + `IAnimationSystem` / `INavigationSystem` | Skeletal rig/clip playback `.rmodule` and navmesh pathfinding `.rmodule`. |
| **Asset Optimization** | `IMeshOptimizer` (`Source/Interfaces/Assets/IMeshOptimizer.h`) | Cooked binary `.rmesh` cache, LOD / meshlet generation, and background async import jobs. |
| **Editor / Runtime Process Isolation** | Kernel IPC / Launcher | Run Play-In-Engine / game runtime out-of-process from `RvelentEditor` so runtime crashes never bring down the Editor workspace. |
