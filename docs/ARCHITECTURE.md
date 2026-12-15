# Rvelent Architecture

Rvelent is a modular **C++23** 3D game engine built around a thin Engine Kernel, strict interface boundaries, and cross-platform package modularity.

---

## 1. Kernel & Subsystem Boundaries

```mermaid
flowchart TD
    Editor["RvelentEditor App (ImGui Workspace + IEditorHost)"] --> Runtime["RvelentRuntime Kernel"]
    Game["RvelentGame App (Standalone Runtime)"] --> Runtime
    SDK["RvelentSDK Interface"] --> Runtime

    ExtModules[".rmodule Backends"] -.SDL_LoadObject.-> SDK
    RuntimePlugins[".rplugin Game Features"] -.SDL_LoadObject.-> SDK
    EditorExtensions[".rextension Editor Tools"] -.SDL_LoadObject.-> SDK

    Runtime --> Kernel["Engine Kernel (ServiceRegistry, UpdateScheduler, AddonRegistry, EventBus)"]
    Kernel --> Interfaces["Abstract Interfaces (IWindow, IInputSystem, IJobSystem, IAssetImporter, IRenderer, IUISystem, IAudioSystem, IPhysicsSystem, IProfiler)"]
    Runtime --> Scene["Scene & Framework (EnTT Registry, HierarchyComponent, GameManager, SceneControllerBase)"]
    Runtime --> Assets["VFS, AssetManager & MeshData"]
```

**Core Boundary Rule:** `RvelentRuntime` never includes or depends on `Editor`, `Dear ImGui`, or concrete backend internals across module boundaries. Subsystems register and resolve purely through typed `InterfaceId<T>` interfaces in `ServiceRegistry`.

---

## 2. Technology Stack

| Layer | Technology | Role |
| :--- | :--- | :--- |
| **Language** | **C++23** | `std::expected`, `std::format`, `std::filesystem` |
| **Build System** | **CMake 3.30+ & `CMakePresets.json`** | `windows-x64` Visual Studio 2026 preset + `RvelentSDK` |
| **Platform HAL** | **SDL3 (`3.4.22`)** | Windowing, DPI scaling, native dialogs, `SDL_LoadObject`, `SDL_CreateProcess` |
| **Renderer Backend** | **Diligent Engine (`DiligentCore`)** | D3D12 (Windows default), cross-platform Vulkan/Metal/WebGPU architecture |
| **ECS & Scene** | **EnTT (`3.14.0`)** | Entity registry, intrusive `HierarchyComponent`, `SceneSystem` |
| **Math** | **GLM (`1.0.1`)** | Vectors, quaternions, matrices, Z-Up world transforms |
| **Logging** | **spdlog (`1.15.0`)** | Structured logging (`RV_CORE_*`, `RV_*`) with DLL-safe singletons |
| **Editor UI** | **Dear ImGui (`docking`)** | Dockable Outliner, Details, Content Browser, Output Log, Undo History, Settings, Add-ons |
| **Runtime UI** | **Tether UI (`0.0.4`)** | C99 ECS-driven runtime UI behind `IUISystem` |

---

## 3. Kernel Services & Frame Pipeline

1. **Service Locator (`ServiceRegistry`)**: Interfaces declare `RV_INTERFACE_NAME(Type)` and register implementations via `Register`, `Replace`, or DLL-safe `RegisterExternal`.
2. **Stage Scheduler (`UpdateScheduler`)**: Modules attach priority-ordered callbacks across deterministic stages (`FrameStart`, `Input`, `FixedSimulation`, `Update`, `PreRender`, `Render`, `PostRender`, `UI`, `FrameEnd`, `Paused`).
3. **Add-on Lifecycle (`AddonRegistry`)**: Discovers and validates add-on manifests and dependency graphs (`requiresAddons`, `requiresInterfaces`, and optional targets), starts built-in and dynamic modules through `IModule::Startup(IModuleHost&)`, and shuts them down in reverse order.
4. **Data-Oriented ECS (`Scene`)**:
   - Entities are `entt::entity` identifiers paired with composable components (`TagComponent`, `HierarchyComponent`, `TransformComponent`, `MeshComponent`, `LightComponent`, `CameraComponent`, `RotatorComponent`, `SceneSettingsComponent`).
   - Game flow delegates to `GameManager` (persistent) and `SceneControllerBase` (per-scene lifecycle) via `SceneContext`.

---

## 4. Unified Add-on System & Security

Rvelent separates extendability into three manifest-driven add-on kinds resolved cross-platform from a single binary stem (`.dll` / `.dylib` / `.so`) via `SDL_LoadObject`:

| Add-on Kind | Manifest | Scope | Activation Control |
| :--- | :--- | :--- | :--- |
| **Engine Module** | `.rmodule` | `EngineRuntime` | `Config/EngineConfig.json` (`activeModules`) |
| **Runtime Plugin** | `.rplugin` | `GameRuntime` | Project `.rproj` (`enabledPlugins`) |
| **Editor Extension** | `.rextension` | `EditorOnly` | Editor host only (`IEditorExtension` / `IEditorHost`) |

### Security Boundaries

- **C ABI & Configuration Handshake (`RV_EXPORT_DYNAMIC_MODULE`)**: External binaries export `RvelentExportModule()` returning `ModuleBinaryExport`, verified against `kModuleMagic`, `kModuleAbiVersion`, and `kModuleIsDebugBuild`. Editor extensions also export `RV_EXPORT_EDITOR_EXTENSION` for guarded `IEditorHost` binding.
- **Explicit Trust Gate (`AddonTrustStore`)**: Unrecognized native binaries discovered in development/Editor builds are blocked as `AddonStatus::Untrusted` until approved in the Editor's **Add-ons** panel (persisted to `Config/TrustedAddons.json`).
- **VFS Escape Guard**: `VFS::Resolve` validates paths under `engine://`, `project://`, and package content mounts, rejecting `..` traversal or escapes outside mount roots.
- **Shipping Lockout (`RVELENT_SHIPPING=ON`)**: Disables all external directory discovery and dynamic `SDL_LoadObject` loading at compile time, and strips `EditorOnly` and `DeveloperOnly` modules.

### Repository Source Package Builds

The repository CMake project centrally discovers source packages under `Modules/*`, `Plugins/*`, and `Extensions/*`. Each source package keeps only source and manifest files; it does not own or require a package-local `CMakeLists.txt`. This is a repository build convenience only. A shipped `.dll`, `.dylib`, or `.so` is loaded through its manifest and C ABI without CMake.

Core engine implementations live as `.rmodule` source packages under `Modules/*/Source`. They do not live under `Source/Plugins` and are not referenced by concrete implementation headers from `RvelentEngine`. Shared builds export these sources as ordinary dynamic modules; static and shipping builds compile the same sources as built-in `IModule` implementations and expose no duplicate C ABI exports.
