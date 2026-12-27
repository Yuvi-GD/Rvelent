# Rvelent Architecture

Rvelent is a modular **C++23** 3D game engine built around a thin Engine Kernel, strict interface boundaries, and cross-platform package modularity.

---

## 1. Kernel & Subsystem Boundaries

```mermaid
flowchart TD
    Program["RvelentProgram (Headless / CLI / AI Extensions)"] --> Runtime["RvelentRuntime (ProjectSession, Assets)"]
    Game["RvelentGame (Standalone Launch)"] --> Runtime
    Editor["RvelentEditor App (Detached ImGui Shell)"] --> Runtime
    SDK["RvelentSDK Interface"] --> Runtime

    ExtModules[".rmodule Backends (Scene_EnTT, Platform_SDL, Render_Diligent, ...)"] -.DynamicLibrary.-> SDK
    Frameworks[".rframework Subsystems (Sample_GameFramework -> links Scene_EnTT)"] -.DynamicLibrary.-> SDK
    RuntimePlugins[".rplugin Game Features (Sample_Telemetry -> optional ITelemetrySink)"] -.DynamicLibrary.-> SDK
    Extensions[".rextension Editor & Runtime Tools (Sample_SceneStats)"] -.DynamicLibrary.-> SDK
    AddonInterfaces["Addons/Interfaces (.rinterface Multi-File Bridge: Sample_TelemetryBridge / ITelemetrySink)"]
    ExtModules -. optional TryGet bridge .-> AddonInterfaces
    Frameworks -. optional TryGet bridge .-> AddonInterfaces

    Runtime --> Kernel["RvelentKernel (ServiceRegistry, UpdateScheduler, AddonRegistry, EventBus, BootSpec, CrashGuard, VFS)"]
    Kernel --> Interfaces["Source/Interfaces (Native Contracts per Category: IWindow, IInputSystem, IJobSystem, IAssetImporter, IRenderer, IEditorRenderBridge, IWorldService, IProjectSession, IUISystem, IProfiler)"]
    Runtime --> AddonInterfaces
```

**Core Boundary Rule:** `RvelentKernel` links only `spdlog` + OS dynamic loading (zero `EnTT`, `SDL3`, `DiligentCore`, `Tether`, or `Dear ImGui`) and owns the kernel service-backed `AddonSettingsRegistry` with JSON persistence; `Scene_EnTT` consumes `IPhysicsWorld` optionally and never links `Physics_Jolt`. `RvelentRuntime` adds only `AssetManager` and the detached `ProjectSession` project/simulation session: `ProjectDescriptor` is part of `IProjectSession`, `ProjectSession` owns the active project descriptor and parsing (`LoadProjectDescriptor`) and exposes active-project state through `IProjectSession` (`HasActiveProject`, `GetActiveProject`, `GetActiveProjectMutable`) and `WorldPlayContext::projectStartupLevel`; the single Editor-only `ProjectManager` owns project save/create, template discovery, and the `Config/Projects.json` tracked/recent registry, with no runtime `ProjectManager` class or separate runtime project module. `RvelentEditor` links only `RvelentRuntime` + `RvelentKernel` + shared `imgui.dll`, driving rendering through `IEditorRenderBridge` and world inspection through `IWorldService` + `IProjectSession`. Renderer-specific public hooks live under `Render_Diligent/Public/`; backend-safe `IRenderDiligentService` uses STL/glm/native service interfaces only, while `RenderDiligentNative.h` exposes forward-declared Diligent RHI pointers only to opt-in graphics add-ons. Audio-specific public hooks live under `Audio_SDL/Public/`; `IAudioService` stays SDL-header-free and implementations own concrete SDL3 types.

---

## 2. Technology Stack

| Layer | Technology | Role |
| :--- | :--- | :--- |
| **Language** | **C++23** | `std::expected`, `std::format`, `std::filesystem` |
| **Build System** | **CMake 3.30+ & `CMakePresets.json`** | `windows-x64` Visual Studio 2026 preset + `RvelentSDK` |
| **Platform HAL** | **Native `OSProcess` / `DynamicLibrary` + `Platform_SDL` (`SDL3 3.4.22`)** | Kernel process/library loading and `OSProcess::GetUserDocumentsDir()` (`SHGetKnownFolderPath(FOLDERID_Documents)` on Windows, `XDG_DOCUMENTS_DIR`/`$HOME/Documents` on POSIX); SDL3 module for windowing, DPI scaling, native dialogs |
| **Renderer Backend** | **Diligent Engine (`DiligentCore`)** | D3D12 (Windows default), `IEditorRenderBridge` (`DiligentEditorBridge`), cross-platform Vulkan/Metal/WebGPU architecture |
| **ECS & Scene** | **EnTT (`3.14.0`)** | Entity registry, intrusive `HierarchyComponent`, `SceneSystem` |
| **Math** | **GLM (`1.0.1`)** | Vectors, quaternions, matrices, Z-Up world transforms |
| **Logging** | **spdlog (`1.15.0`)** | Structured logging (`RV_CORE_*`, `RV_*`) with DLL-safe singletons |
| **Editor UI** | **Dear ImGui (`docking`)** | Editor window ownership through `Editor/Core/Window.h` (owned windows, direct layout, tabs, panels, direct draw) with platform `IWindow` window-control handling isolated in `Window.cpp`; borderless chrome and dockable Outliner, Details, Content Browser, Output Log, Undo History, Settings, Add-ons |
| **Runtime UI** | **Tether UI (`0.0.4`)** | C99 ECS-driven runtime UI behind `IUISystem` |

---

## 3. Kernel Services & Frame Pipeline

1. **Service Locator (`ServiceRegistry`)**: Interfaces declare `RV_INTERFACE_NAME(Type)` and register implementations via `Register`, `Replace`, or DLL-safe `RegisterExternal`.
2. **Stage Scheduler (`UpdateScheduler`)**: Modules attach priority-ordered callbacks across deterministic stages (`FrameStart`, `Input`, `FixedSimulation`, `Update`, `PreRender`, `Render`, `PostRender`, `UI`, `FrameEnd`, `Paused`).
3. **Add-on Lifecycle (`AddonRegistry`)**: Discovers and validates add-on manifests and dependency graphs (`requiresAddons`, `requiresInterfaces`, and optional targets). Engine Frameworks, Plugins, and Extensions are combined into one topologically sorted batch; cyclic remnants are never loaded and are recorded `AddonStatus::MissingDependency` (`Circular add-on dependency detected`). `StartupAll` topologically starts deferred dynamic modules after checking their `requiresModules`/`requiresInterfaces` against active static modules, started dynamic modules, and registered services, returning an error on missing or cyclic dependencies. Every started static or dynamic add-on is appended to one chronological startup stack so shutdown and unloading run in strict reverse startup order (dependents before dependencies, across all kinds).
4. **Detached Project & Simulation Session + ECS Module (`ProjectSession` + `Scene_EnTT`)**:
   - `ProjectSession` (`IProjectSession`) manages project open, level load/save, Play/Simulate/Step ticks, and `RenderSceneView` extraction independently of any UI layer.
   - `Scene_EnTT` (`.rmodule` providing `IWorldService`) owns the EnTT registry, Z-Up components (`TagComponent`, `HierarchyComponent`, `TransformComponent`, `MeshComponent`, `LightComponent`, `CameraComponent`, `RotatorComponent`, `SceneSettingsComponent`), `GameManager`, `SceneControllerBase`, and `SceneSerializer`, exposing them through `IWorldService`. Its `Public/Scene_EnTT/` headers and `ENTT_API_EXPORT`/`ENTT_API_IMPORT` + `ENTT_USE_ATOMIC` settings keep EnTT registries safe across DLL boundaries; `Sample_GameFramework` links it directly and verifies type-hash and storage parity at startup. Mesh components carry metallic/roughness material parameters and light components carry range; `RenderSceneView` snapshots world position/range and scene serialization preserves backward-compatible defaults for older levels.
    - `Render_Diligent` consumes those backend-neutral snapshots and draws PBR meshes with a capped four-light GGX/Schlick path, fallback directional lighting, and a batched dynamic line-list pass. Frame debug lines and custom viewport passes are exposed through `IRenderDiligentService`, registered externally by the module and resolved optionally by frameworks and plugins.
    - `RvelentEngine` owns the domain-agnostic fixed-step accumulator and render interpolation alpha. `Physics_Jolt` implements `IPhysicsWorld` and privately owns Jolt types, threading, collision stepping, contact events, raycasts, and debug wireframes.

---

## 4. Unified Add-on System & Security

Rvelent separates extendability into five manifest-driven add-on kinds under `Addons/`, each stored in a category folder (`Addons/<KindPlural>/<Category>/<AddonName>/`) with per-addon `<AddonName>.cmake` dependency declarations referencing global `ThirdParty/`, resolved cross-platform from a single binary stem (`.dll` / `.dylib` / `.so`) via `DynamicLibrary`:

| Add-on Kind | Manifest | Scope | Activation Control |
| :--- | :--- | :--- | :--- |
| **Interface Contract** | `.rinterface` | `EngineRuntime` (header-only, no binary) | Always discovered before Modules/Frameworks/Plugins/Extensions; `Config/EngineConfig.json` (`disabledAddons`) |
| **Engine Module** | `.rmodule` | `EngineRuntime` | `Config/EngineConfig.json` (`activeModules`, `disabledAddons`) |
| **Framework** | `.rframework` | `GameRuntime` / `EngineRuntime` | `Config/EngineConfig.json` (`activeModules`, `disabledAddons`) |
| **Runtime Plugin** | `.rplugin` | `GameRuntime` | Project `.rproj` (`enabledPlugins`) |
| **Extension** | `.rextension` | `EditorOnly` or `EngineRuntime` | `IEditorExtension` in Editor; non-Editor tools load in Headless/Game too |

### Interface Homes & Optional Bridges

- **Native contracts** live under per-category folders in `Source/Interfaces/` (`Core`, `Platform`, `Threading`, `Assets`, `Render`, `UI`, `Profiling`, `Framework`, `Editor`) and are compiled into the kernel/runtime build.
- **Installable domain contracts** live as multi-file `.rinterface` packs under `Addons/Interfaces/<Category>/<AddonName>/` (`<AddonName>.rinterface`, `<AddonName>.cmake`, and `Include/<Category>/*.h`). `Sample_TelemetryBridge` (`ITelemetrySink` + `TelemetryMetricEvent`) is the working reference pack. Contract include paths are opt-in per add-on target; they are never blanket-propagated through `RvelentRuntime`.
- `.rinterface` packs are **standard bridges, never forced**: an implementing `.rmodule` registers the contract in `ServiceRegistry` (`RegisterExternal<T>` + `Unregister<T>`), while frameworks, plugins, and extensions resolve it with `TryGet<T>()` and fall back to local behavior when no implementation is loaded. `ProjectSession` only steps `IWorldService`; optional domain modules schedule their own ticks through `UpdateScheduler`.
- `AddonRegistry::DiscoverAndLoadInterfaces` discovers `Addons/Interfaces/` (and project-level `Interfaces/` on project load) and marks contract packs `AddonStatus::Active` before modules, frameworks, plugins, and extensions validate `requiresAddons`.

### Stack Profiles

`BootSpec` carries `stackProfile` and `allowedAddons`. When a stack is selected (`--stack <name-or-path>` in `RvelentProgram` / `RvelentGame`, or a profile JSON `"stackProfile"` field), `RvelentEngine::Initialize` resolves the name to `Config/Stacks/<name>.json` under `VFS::GetEngineRoot()` and calls `BootProfileIO::ApplyStackProfile` before add-on discovery. `AddonRegistry::SetStackAllowlist` then records discovered engine-origin manifests outside the allowlist as `AddonStatus::Disabled` (`Excluded by active stack profile`); `.rinterface` contracts and project-local add-ons are exempt. Required add-ons are validated after startup and are always appended to the effective allowlist by `ApplyStackProfile`, which avoids silently filtering a required dependency. `Stack_3DGame` covers the full windowed render/UI/runtime stack, and `Stack_HeadlessSim` restricts discovery to simulation-only modules. An empty allowlist (no `--stack`) preserves unfiltered development discovery.

### SDK Distribution (`RvelentConfig.cmake`)

`cmake --install <build> --config <Config> --prefix <prefix> --component RvelentSDK` exports libraries, headers, and package files without changing normal `Bin/` preset outputs. `RvelentConfig.cmake` enforces C++23 and the shared MSVC CRT, creates imported targets `Rvelent::Kernel`, `Rvelent::Runtime`, `Rvelent::SDK`, `Rvelent::Scene_EnTT`, `Rvelent::Render_Diligent`, `Rvelent::Audio_SDL`, `Rvelent::Sample_TelemetryBridge`, `Rvelent::spdlog`, `Rvelent::glm`, and `Rvelent::EnTT`, and maps uninstalled build configurations to the first configuration present under the prefix. It includes `RvelentAddons.cmake`, which defines `rv_add_external_addon(NAME <target> SOURCES <files...> [REQUIRES <targets...>])` to build a shared add-on DLL with exported symbols. `Samples/ExternalPlugin` is the out-of-tree reference project using `find_package(Rvelent CONFIG REQUIRED)` and is still subject to the host trust gate and ABI/SDK/toolchain handshake.

### Security Boundaries

- **C ABI & Configuration Handshake (`RV_EXPORT_DYNAMIC_MODULE`)**: External binaries export `RvelentExportModule()` returning `ModuleBinaryExport`, verified against `kModuleMagic`, `kModuleAbiVersion`, `sdkVersion`, `toolchainFingerprint`, and `kModuleIsDebugBuild`. Editor extensions export `RV_EXPORT_EDITOR_EXTENSION` with the same SDK/toolchain handshake for guarded `IEditorHost` binding. All MSVC targets use the shared DLL CRT (`/MD`, `/MDd`) so allocations can cross dynamic add-on boundaries safely.
- **Explicit Trust Gate (`AddonTrustStore`)**: Unrecognized native binaries discovered in development/Editor builds are blocked as `AddonStatus::Untrusted` until approved in the Editor's **Add-ons** panel (persisted to `Config/TrustedAddons.json`).
- **VFS Escape Guard**: `VFS::Resolve` validates paths under `engine://`, `project://`, and package content mounts, rejecting `..` traversal or escapes outside mount roots. `VFS::GetProjectsRoot()` resolves to `<UserDocuments>/Rvelent Projects` (falling back to `<EngineRoot>/Projects` only when no Documents directory can be resolved) and is never auto-created at startup.
- **Shipping Lockout (`RVELENT_SHIPPING=ON`)**: Disables all external directory discovery and dynamic `SDL_LoadObject` loading at compile time, and strips `EditorOnly` and `DeveloperOnly` modules.

### Repository Source Package Builds

The repository CMake project recursively discovers categorized source packages under `Addons/Modules/`, `Addons/Frameworks/`, `Addons/Plugins/`, and `Addons/Extensions/` by manifest extension (`.rmodule`, `.rframework`, `.rplugin`, `.rextension`), and registers each `Addons/Interfaces/<Category>/<AddonName>/` pack as a header-only `INTERFACE` library. Contract include paths are linked only by the add-ons that opt in (for example `Sample_Telemetry` links `Sample_TelemetryBridge`). Each package declares its own third-party dependencies via `<AddonName>.cmake` referencing the root `ThirdParty/` directory, without owning a standalone `CMakeLists.txt`. Shared development builds (`RVELENT_SHARED_RUNTIME=ON`) compile source add-ons as ordinary shared libraries from recursive `Source/` and `Public/` folders with Windows symbol export enabled; static and shipping builds (`RVELENT_SHIPPING=ON`) locate selected modules/frameworks by manifest name and compile them statically as built-in `IModule` implementations with external directory discovery disabled. Shared non-shipping builds also install a versioned SDK via the `RvelentSDK` install component; the install rules do not affect normal preset output directories.
