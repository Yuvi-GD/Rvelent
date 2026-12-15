# Rvelent Roadmap & Capability Status

This document tracks what is implemented today and which modular domains are ready for contributors. Check [CHANGELOG.md](../CHANGELOG.md) for recent engineering changes and handoffs before picking up a track.

---

## Completed Foundation

- **Thin Engine Kernel (`RvelentCore`):** Pure OS/STL kernel (`RvelentEngine` / `IModuleHost`, `ServiceRegistry`, `UpdateScheduler`, `EventBus`, `AddonRegistry`) with native `OSProcess` / `DynamicLibrary` loading, `Logs/Rvelent.log` file sink, `BootSpec` profiles (`Headless`, `App`, `Game`, `Editor`), and `CrashGuard` boot-lock quarantine. Zero SDL3/Diligent/Tether/ImGui linkage in `RvelentRuntime.dll`.
- **Unified Add-on System & SDK:** `.rmodule`, `.rframework`, `.rplugin`, and `.rextension` manifests represented by `AddonManifest` under `Addons/` with per-addon `<AddonName>.cmake` build declarations referencing global `ThirdParty/`, loaded via `DynamicLibrary` (`RV_EXPORT_DYNAMIC_MODULE` / `RV_EXPORT_EDITOR_EXTENSION`), `RVELENT_SHARED_RUNTIME=ON` + `RvelentSDK` target, and sample add-ons (`Sample_Profiler`, `Sample_Telemetry`, `Sample_SceneStats`).
- **Security Boundaries:** Native add-on trust gate (`Config/TrustedAddons.json`) + approval UI, `CrashGuard` (`Logs/BootState.lock`, `Logs/CrashReport.log`) dirty-exit quarantine, VFS traversal guard (`SafeJoinUnder`), DLL-safe singletons (`RV_API`), and `RVELENT_SHIPPING=ON` compile-time lockout.
- **Core Runtime Modules & Frameworks:**
  - `Threading_Default` (`IJobSystem` thread-pool implementation)
  - `ECS_EnTT` & `Scene_EnTT` (`.rmodule` + `.rframework` scene dependency manifests)
  - `Platform_SDL` (`IWindow` / `IInputSystem` / native file dialogs / high-DPI `GetDisplayScale`)
  - `Assets_glTF` (`IAssetImporter` tinygltf import)
  - `Render_Diligent` (`IRenderer` D3D12 offscreen viewport + `IEditorRenderBridge` via `DiligentEditorBridge`)
  - `UI_Tether` (`IUISystem` Tether ECS runtime HUD integration)
- **Headless Program, Game & Editor:** Minimal `RvelentProgram` headless kernel executable (`--profile` CLI support), standalone `RvelentGame`, and decoupled dockable `RvelentEditor` (links only `RvelentRuntime` + shared `imgui.dll`, zero direct `SDL3`/`DiligentCore` imports) with **Outliner**, **Details** with per-property Undo/Reset, **Content Browser**, **Output Log**, **Undo History**, **Settings**, and **Add-ons** (**Save & Restart**).

---

## Upcoming Tracks (Scaffolded Interfaces Ready)

| Domain | Target Interface / Entry Point | Next Milestone |
| :--- | :--- | :--- |
| **Audio Backend** | `IAudioSystem` (`Source/Runtime/Interfaces/Audio/IAudioSystem.h`) | Implement `Audio_SDL` `.rmodule` using SDL3 audio streams + spatial audio components. |
| **Physics Backend** | `IPhysicsSystem` (`Source/Runtime/Interfaces/Physics/IPhysicsSystem.h`) | Implement Jolt Physics behind a swappable `.rmodule`, rigidbody/collider components, and PIE simulation wiring. |
| **Job System Upgrade** | `IJobSystem` (`Source/Runtime/Interfaces/Threading/IJobSystem.h`) | Parallel task graph backend (TaskFlow / EnkiTS `.rmodule`) with dependency DAGs and fiber/work-stealing execution. |
| **Cross-Platform Renderers** | `IRenderer` (`Source/Runtime/Interfaces/Render/IRenderer.h`) | Enable Vulkan (Linux/Windows), Metal (macOS), and WebGPU (Browser) Diligent backends, plus skeletal mesh & raytracing paths (`IGpuMesh`, `IMaterial`, `ITexture`). |
| **Animation & Navigation** | `IAnimationSystem`, `INavigationSystem` (`Source/Runtime/Interfaces/`) | Skeletal rig/clip playback `.rmodule` and navmesh pathfinding `.rmodule`. |
| **Asset Optimization** | `IMeshOptimizer` (`Source/Runtime/Interfaces/Assets/IMeshOptimizer.h`) | Cooked binary `.rmesh` cache, LOD / meshlet generation, and background async import jobs. |
| **Editor / Runtime Process Isolation** | Kernel IPC / Launcher | Run Play-In-Engine / game runtime out-of-process from `RvelentEditor` so runtime crashes never bring down the Editor workspace. |
