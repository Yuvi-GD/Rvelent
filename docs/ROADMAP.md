# Rvelent Roadmap & Capability Status

This document tracks what is implemented today and which modular domains are ready for contributors. Check [CHANGELOG.md](../CHANGELOG.md) for recent engineering changes and handoffs before picking up a track.

---

## Completed Foundation

- **Thin Engine Kernel (`RvelentKernel`):** Pure OS/STL kernel (`RvelentEngine` / `IModuleHost`, `ServiceRegistry`, `UpdateScheduler`, pure C++ `EventBus`, `AddonRegistry`) with native `OSProcess` / `DynamicLibrary` loading, `Logs/Rvelent.log` file sink, `BootSpec` profiles (`Headless`, `App`, `Game`, `Editor`), and `CrashGuard` boot-lock quarantine. Zero EnTT/SDL3/Diligent/Tether/ImGui linkage in `RvelentKernel.dll` and `RvelentRuntime.dll`.
- **Unified Add-on System & SDK:** Five manifest-driven add-on kinds under `Addons/<KindPlural>/<Category>/<AddonName>/`: `.rinterface` multi-file contract bridges (discovered first), `.rmodule`, `.rframework`, `.rplugin`, and `.rextension`, each with per-addon `<AddonName>.cmake` build declarations referencing global `ThirdParty/`, loaded via `DynamicLibrary` (`RV_EXPORT_DYNAMIC_MODULE` / `RV_EXPORT_EDITOR_EXTENSION`), `RVELENT_SHARED_RUNTIME=ON` + `RvelentSDK` target, and one working sample per kind (`Sample_TelemetryBridge`, `Scene_EnTT`, `Sample_GameFramework`, `Sample_Telemetry`, `Sample_SceneStats`). Engine Frameworks, Plugins, and Extensions are discovered in one topologically sorted batch; dependency cycles are rejected with `AddonStatus::MissingDependency`; deferred dynamic modules validate `requiresModules`/`requiresInterfaces` topologically during `StartupAll`.
- **Cross-DLL Foundation:** Shared dynamic CRT (`/MD`, `/MDd`) across engine and `ThirdParty/`, recursive `Source/` + `Public/` add-on layouts, Windows dev-DLL symbol export, `ENTT_API_EXPORT`/`ENTT_API_IMPORT` for `Scene_EnTT`, `sdkVersion` + `toolchainFingerprint` binary handshake, and one chronological reverse-startup shutdown stack across static and dynamic add-ons.
- **Stack Profiles:** `BootSpec::stackProfile` + `allowedAddons`, `BootProfileIO::ApplyStackProfile`, `AddonRegistry::SetStackAllowlist`, curated `Config/Stacks/Stack_3DGame.json` and `Stack_HeadlessSim.json`, and `--stack <name>` CLI selection in `RvelentProgram` and `RvelentGame`. Engine add-ons outside an active stack allowlist are recorded `Disabled` (`Excluded by active stack profile`); `.rinterface` contracts and project-local plugins are not stack-filtered.
- **Concrete Audio Stack:** `Audio_SDL` provides SDL3 playback-device discovery, WAV/tone playback, per-voice/master gain, Z-Up primary-camera listener sync, smooth distance attenuation, active voice cleanup, and an SDL-header-free `IAudioService` SDK boundary. Headless stacks exclude the module and retain silent null-device behavior.
- **Versioned SDK Distribution:** `cmake --install <build> --config <Config> --prefix <prefix>` (`COMPONENT RvelentSDK`) installs runtime libraries, compiled `spdlog`/`glm`, SDK headers, and `RvelentConfig.cmake` + `RvelentAddons.cmake`. Out-of-tree add-ons build with `find_package(Rvelent CONFIG REQUIRED)` and `rv_add_external_addon(...)` against `Rvelent::Kernel`, `Rvelent::Runtime`, `Rvelent::SDK`, `Rvelent::Scene_EnTT`, `Rvelent::Render_Diligent`, `Rvelent::Audio_SDL`, and `Rvelent::Sample_TelemetryBridge`; `Samples/ExternalPlugin` is the reference consumer.
- **Security Boundaries:** Native add-on trust gate (`Config/TrustedAddons.json`) + approval UI, `CrashGuard` (`Logs/BootState.lock`, `Logs/CrashReport.log`) dirty-exit quarantine, VFS traversal guard (`SafeJoinUnder`), DLL-safe singletons (`RV_KERNEL_API` / `RV_RUNTIME_API`), and `RVELENT_SHIPPING=ON` compile-time lockout.
- **Core Runtime Modules & Frameworks:**
  - `Threading_Default` (`IJobSystem` thread-pool implementation)
  - `Scene_EnTT` (`.rmodule` providing `IWorldService`, Z-Up hierarchy, `GameManager`, and `SceneSerializer`)
  - `Sample_GameFramework` (`.rframework` linking `Scene_EnTT` directly for cross-DLL ECS storage parity)
  - `Platform_SDL` (`IWindow` / `IInputSystem` / native file dialogs / high-DPI `GetDisplayScale`)
  - `Assets_glTF` (`IAssetImporter` tinygltf import)
  - `Render_Diligent` (`IRenderer` D3D12 offscreen viewport consuming backend-agnostic `RenderSceneView` + `IEditorRenderBridge` via `DiligentEditorBridge`)
  - `UI_Tether` (`IUISystem` Tether ECS runtime HUD integration)
- **Detached Runtime, Headless Program, Game & Editor:** `ProjectSession` (`IProjectSession`) drives project/level loading and simulation identically across headless `RvelentProgram` (`--project`, `--level`, `--simulate-steps`, `--profile`, `--stack`), standalone `RvelentGame`, and decoupled dockable `RvelentEditor` (**Outliner**, **Details** with per-property Undo/Reset, **Content Browser**, **Output Log**, **Undo History**, **Settings**, and **Add-ons** with **Interfaces / Modules / Frameworks / Extensions / Plugins** tabs + **Save & Restart**), with Editor window/panel/tab ownership centralized in `Editor/Core/Window.h` and `Editor/Core/Panel.h` alongside borderless window chrome.
- **External Project Root & Editor Project Manager:** `OSProcess::GetUserDocumentsDir()` anchors `VFS::GetProjectsRoot()` at `<UserDocuments>/Rvelent Projects`. Runtime project state lives in `ProjectSession` (`IProjectSession` owns `ProjectDescriptor` and `LoadProjectDescriptor`), while Editor-only `ProjectManager` owns project save/create, template discovery (templates under `Templates/` are strictly starting points copied into new folders—never tracked or listed as projects), and `Config/Projects.json` tracked + MRU recent tracking (with `RemoveTrackedProject` support and configurable `EditorPreferences::maxRecentProjects`). `ProjectModal` renders natively inside the OS startup window or as a standard close-button popup modal in-editor, with an inline folder `Browse...` dialog (`IWindow::OpenFolderDialog`) and single resolved destination preview.

---

## Upcoming Tracks (Concrete 3D Stack & Earned Interfaces)

| Domain | Target Module / Service | Next Milestone |
| :--- | :--- | :--- |
| **Audio Backend** | `IAudioService` (`Addons/Modules/Audio/Audio_SDL/Public/`) | Extend `Audio_SDL` from WAV/tone playback + distance attenuation toward continuous looping voices, runtime pitch/gain modulation, stereo panning, mixer buses, and audio assets; keep the public service SDL-header-free. |
| **Physics Backend** | `IPhysicsWorld` (`Addons/Modules/Physics/Physics_Jolt/Public/`) | `Physics_Jolt` now exposes live gravity, collision steps, and debug-draw settings; `Scene_EnTT` adds rigidbody/collider serialization and fixed-step create/sync/destroy hooks. Remaining work: transient ECS drop/PIE reset verification and broader collider/scale edge coverage. |
| **Job System Upgrade** | `IJobSystem` (`Source/Interfaces/Threading/IJobSystem.h`) | Parallel task graph backend (TaskFlow / EnkiTS `.rmodule`) with dependency DAGs and fiber/work-stealing execution. |
| **Cross-Platform Renderers** | `IRenderer` (`Source/Interfaces/Render/IRenderer.h`) | Extend the Diligent D3D12 PBR/debug-line implementation with directional shadow maps, glTF albedo/normal/roughness textures, post-processing, and Vulkan (Linux/Windows), Metal (macOS), and WebGPU (Browser) backends. |
| **Animation & Navigation** | Concrete `.rmodule`s (`Animation_*`, `Navigation_*`) | Build concrete skeletal rig/clip playback and navmesh pathfinding `.rmodule`s (introduce `.rinterface` bridges only when two implementations coexist or editor/kernel isolation requires it). |
| **Asset Optimization** | `IMeshOptimizer` (`Source/Interfaces/Assets/IMeshOptimizer.h`) | Cooked binary `.rmesh` cache, LOD / meshlet generation, and background async import jobs. |
| **Editor / Runtime Process Isolation** | Kernel IPC / Launcher | Run Play-In-Engine / game runtime out-of-process from `RvelentEditor` so runtime crashes never bring down the Editor workspace. |

---

## Next PR Track (`feat/gameplay-stack`)

Vertical engine milestones required to build and ship an external 3D showcase project (e.g. a Kinetic Vehicle Proving Ground in `<UserDocuments>/Rvelent Projects/` consuming `RvelentSDK` outside the engine repository):

1. **Gate 1 — Core Simulation & Physics:** Fixed-timestep `UpdateStage::FixedSimulation`, `Scene_EnTT` transform interpolation, `Physics_Jolt`, generic add-on settings, ECS rigidbody/collider authoring, and the `<UserDocuments>/Rvelent Projects/` tracked/recent project workflow are landed; remaining work includes transient PIE reset/drop verification, external `.rplugin` `ISceneController` registration, and PIE gameplay input separation.
2. **Gate 2 — Presentation, Audio & HUD:** `Render_Diligent` directional shadows + textured glTF PBR materials, `Audio_SDL` continuous looping/pitch modulation, and `UI_Tether` live runtime HUD binding.
3. **Gate 3 — External Flagship Proof & Shipping:** End-to-end validation of the external `<UserDocuments>/Rvelent Projects/` game project across `RvelentEditor` (PIE), `RvelentProgram` (headless), and locked `RVELENT_SHIPPING=ON` builds.
