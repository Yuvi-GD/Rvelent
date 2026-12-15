# Rvelent Roadmap & Capability Status

This document tracks what is implemented today and which modular domains are ready for contributors. Check [CHANGELOG.md](../CHANGELOG.md) for recent engineering changes and handoffs before picking up a track.

---

## Completed Foundation

- **Thin Engine Kernel:** `RvelentEngine` (`IModuleHost`), `ServiceRegistry` (`InterfaceId<T>`), `UpdateScheduler` (`UpdateStage` + priority buckets), `EventBus` (EnTT dispatcher), and `AddonRegistry` for add-on discovery and module lifecycle.
- **Unified Add-on System & SDK:** `.rmodule`, `.rplugin`, and `.rextension` manifests represented by `AddonManifest` and loaded through `AddonRegistry`, with the `SDL_LoadObject` C ABI + Debug/Release handshake (`RV_EXPORT_DYNAMIC_MODULE` / `RV_EXPORT_EDITOR_EXTENSION`), `RVELENT_SHARED_RUNTIME=ON` + `RvelentSDK` target, and sample add-ons (`Sample_Profiler`, `Sample_Telemetry`, `Sample_SceneStats`).
- **Security Boundaries:** Native add-on trust gate (`Config/TrustedAddons.json`) + approval UI, VFS traversal guard (`SafeJoinUnder`), DLL-safe singletons (`RV_API`), and `RVELENT_SHIPPING=ON` compile-time lockout.
- **Core Runtime Modules:**
  - `Threading_Default` (`IJobSystem` thread-pool implementation)
  - `Platform_SDL` (`IWindow` / `IInputSystem` / native file dialogs / high-DPI support)
  - `Assets_glTF` (`IAssetImporter` tinygltf import)
  - `Render_Diligent` (`IRenderer` D3D12 offscreen viewport, lighting, mesh presets)
  - `UI_Tether` (`IUISystem` Tether ECS runtime HUD integration)
- **Scene, Projects & Editor:** EnTT ECS with Z-Up transforms and `HierarchyComponent`, `.rproj` & `.rlevel` serialization, `GameManager` / `SceneControllerBase`, dockable Editor workspace (**Outliner**, **Details** with per-property Undo/Reset, **Content Browser**, **Output Log**, **Undo History**, **Settings**, **Add-ons** with **Save & Restart**).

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
