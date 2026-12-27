# Rvelent Roadmap & Capability Status

This document tracks what is implemented today and which tracks come next. Check [CHANGELOG.md](../CHANGELOG.md) for recent engineering changes and handoffs before starting work.

---

## Completed Foundation

- **Unified `RvelentCore` Library:** Merged `RvelentKernel` and `RvelentRuntime` into a single `RvelentCore` target (`RV_API` export macro) with `RvelentEngine` (`IModuleHost`), `ServiceRegistry`, `UpdateScheduler`, pure C++ `EventBus`, `AddonRegistry`, `AddonSettingsRegistry`, `CrashGuard`, `VFS`, `AssetManager`, detached `ProjectSession`, and private SDL3 `PlatformWindow` / `PlatformInput` (zero `<SDL3/...>` in public headers; headless mode skips `SDL_Init`).
- **Unified `.raddon` Pipeline & Dependency Rules:** Removed `.rinterface` and all 5 `Sample_*` stubs (`Sample_TelemetryBridge`, `Sample_Telemetry`, `Sample_GameFramework`, `Sample_SceneStats`, `Sample_Profiler`) plus unused interface stubs (`IMeshOptimizer`, `IGpuMesh`, `IMaterial`, `ITexture`, `IProfiler`). All add-ons now share one `.raddon` manifest format with `"kind"` metadata (`Module`, `Framework`, `Plugin`, `Extension`), `"backend"` / `"availableBackends"` fields, and strict dependency-direction enforcement (higher→lower and same-layer DAG allowed; lower→higher and cycles rejected with `AddonStatus::MissingDependency`).
- **Role-Based Add-ons Owning Clean Public Headers:** `Source/Interfaces/` has been removed; each add-on owns its third-party-free public header under `Public/<Addon>/`:
  - `Renderer` (`Module`, backend `Diligent`): D3D12 offscreen viewport, PBR multi-light shader, debug-line pass, and `DiligentEditorBridge` (linking Editor-owned `imgui`).
  - `Physics` (`Module`, backend `Jolt`): Fixed-step rigid bodies, sensors, raycasts, contact events, and debug wireframes.
  - `Audio` (`Module`, backend `SDL`): Playback device, WAV/tone playback, Z-Up listener sync, and distance attenuation.
  - `Assets` (`Module`, backend `glTF`): tinygltf `.gltf`/`.glb`/`.obj` import into shared `Core/Assets/MeshData.h`.
  - `GameUI` (`Module`, backend `Tether`): Lightweight runtime overlay and HUD system.
  - `Threading` (`Module`, backend `Default`): Multi-threaded task and `ParallelFor` pool.
  - `Scene` (`Framework`, backend `EnTT`): EnTT entity registry, Z-Up scene graph, `GameManager`, `SceneSerializer`, and fixed-step physics sync / render interpolation.
- **3 Thin Executables & Editor Separation:** `RvelentEditor.exe` (separate app owning Dear ImGui, borderless `Window`, concrete `Panel`, `PropertyGrid`, and 4-tab **Add-ons** panel: **Modules | Frameworks | Extensions | Plugins**), `RvelentGame.exe` (lean runtime with zero ImGui/Editor), and `RvelentProgram.exe` (headless CLI host for CI, automated simulation, and future AI/MCP tooling).
- **External Project Root & Editor Project Manager:** `VFS::GetProjectsRoot()` anchors at `<UserDocuments>/Rvelent Projects`; Editor-only `ProjectManager` owns creation/templates/`Config/Projects.json`, while `ProjectSession` owns active project state and simulation.
- **Versioned SDK & Security:** `RvelentConfig.cmake` exports `Rvelent::Core`, `Rvelent::SDK`, and role-named add-on targets; `AddonTrustStore`, ABI/SDK/toolchain handshakes, VFS traversal checks, and `RVELENT_SHIPPING=ON` compile-time lockout remain enforced.

---

## Upcoming Tracks (`feat/gameplay-stack` follow-ups)

| Domain | Add-on | Next Milestone |
| :--- | :--- | :--- |
| **Physics Verification** | `Physics` + `Scene` | Transient ECS rigidbody/collider drop & PIE reset verification, serialized shape-scale edge coverage, and external `.rplugin` `SceneController` authoring. |
| **Presentation & Shadows** | `Renderer` | Directional shadow maps, glTF albedo/normal/roughness textures, post-processing, and multi-API/additional backends selectable via `"backend"`. |
| **Audio Looping & Modulation** | `Audio` | Continuous looping voices, runtime pitch/gain modulation, stereo panning, and mixer buses. |
| **Runtime HUD Binding** | `GameUI` | Live vehicle/gameplay telemetry binding overlaid on the 3D viewport. |
| **Headless AI / MCP Tooling** | `RvelentProgram` | Expose headless project/scene inspection and simulation commands for automated tooling. |
| **External Showcase Proof** | Standalone Project | Build & validate an external 3D showcase project in `<UserDocuments>/Rvelent Projects/` across Editor PIE, headless CLI, and locked `RVELENT_SHIPPING=ON`. |
