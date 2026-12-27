# Rvelent Engineering & Agent Guide

Rvelent is a modular **C++23** 3D engine designed around thin kernel orchestration, backend-agnostic interfaces, and cross-platform package modularity. Read the latest entries in [CHANGELOG.md](CHANGELOG.md) and [docs/ROADMAP.md](docs/ROADMAP.md) before starting non-trivial changes, and update them before handing off work.

---

## 1. Core Architecture & Boundary Rules

1. **Zero UI / Backend / ECS Bleed Across Boundaries**
   - `RvelentKernel` and `RvelentRuntime` must never include `Editor/`, `Dear ImGui`, concrete backend headers (`DiligentCore`, `SDL3`, `Tether`), or concrete ECS/scene implementations (`EnTT`, `Scene_EnTT`).
   - All subsystems communicate strictly through pure interfaces registered in `ServiceRegistry` (`InterfaceId<T>` + `RV_INTERFACE_NAME`): native contracts live under per-category `Source/Interfaces/<Category>/`; optional domain contracts live as `.rinterface` packs under `Addons/Interfaces/<Category>/<AddonName>/`.
2. **Thin Kernel Lifecycle**
   - `RvelentEngine` (`Source/Kernel/`) implements `IModuleHost` (`GetServices()`, `GetScheduler()`, `GetEventBus()`, `GetBootWindowProps()`, `IsShippingBuild()`, `IsHeadlessBoot()`).
   - Modules and Frameworks implement `IModule` (`GetDescriptor()`, `Startup(IModuleHost&)`, `Shutdown(IModuleHost&)`) and hook per-frame work via `UpdateScheduler::Schedule(...)`. Simulation and Editor stay cleanly detached via `IProjectSession` and `IWorldService`.
3. **Existing Abstract Interfaces (Extend or Implement—Do Not Bypass)**
   - Platform & Threading: `IWindow`, `IInputSystem`, `IJobSystem`
   - Assets & Rendering: `IAssetImporter`, `IMeshOptimizer`, `IRenderer` (`RenderSceneView`), `IEditorRenderBridge`, `IGpuMesh`, `IMaterial`, `ITexture`
   - UI & Profiling: `IUISystem`, `IProfiler`, `IEditorUI`, `IEditorHost`, `IEditorExtension`
   - Gameplay & Domain Slots: `IWorldService`, `IProjectSession`, `ISceneController` (native), plus optional `.rinterface` bridges such as `ITelemetrySink` (resolved with `TryGet<T>()` + local fallback; never hard-required by `RvelentRuntime`).
4. **Coordinate System & ECS Conventions**
   - World space is **Z-Up** (`+Z` Up, yaw around Z, pitch around X).
   - EnTT scene graph (`Scene`, intrusive `HierarchyComponent`, `GameManager`, `SceneControllerBase`) lives cleanly inside `Addons/Modules/ECS/Scene_EnTT/` as a `.rmodule` providing `IWorldService`, with public headers under `Public/Scene_EnTT/` and explicit `ENTT_API_EXPORT`/`ENTT_API_IMPORT` cross-DLL settings. Keep components as pure data structs.
5. **Dual UI & Hardware/OS Neutrality**
   - Editor workspace uses **Dear ImGui** (docking) behind `IEditorUI` / `IEditorHost`; runtime/in-game HUD uses **Tether UI** behind `IUISystem`.
   - Never hardcode Windows-only APIs or `.dll` extensions inside engine or package code—use `OSProcess`/`DynamicLibrary` in `Core` and `IWindow::OpenFileDialog` / `IEditorRenderBridge` at subsystem boundaries.

---

## 2. Modular Packages & Security Model

| Package Type | Manifest | Scope | Activation / Binding |
| :--- | :--- | :--- | :--- |
| **Interface Contract** | `.rinterface` | `EngineRuntime` (header-only) | Multi-file contract bridge (`Include/<Category>/*.h`); discovered before other add-ons |
| **Engine Module** | `.rmodule` | `EngineRuntime` | `Config/EngineConfig.json` (`activeModules`) |
| **Framework** | `.rframework` | `GameRuntime` | Subsystem built on Modules (`requiresAddons`) |
| **Runtime Plugin** | `.rplugin` | `GameRuntime` | Project `.rproj` (`enabledPlugins`) |
| **Editor Extension** | `.rextension` | `EditorOnly` | `IEditorExtension` bound to `IEditorHost` |

- **Categorized Add-on Layout**: Every add-on kind lives under `Addons/<KindPlural>/<Category>/<AddonName>/` (e.g. `Addons/Interfaces/Diagnostics/Sample_TelemetryBridge/`, `Addons/Modules/Rendering/Render_Diligent/`, `Addons/Frameworks/Gameplay/Sample_GameFramework/`). CMake discovers packages recursively by manifest extension; runtime discovery also walks category subfolders.
- **Optional Interface Bridges**: `.rmodule` implementations register `.rinterface` contracts with `RegisterExternal<T>`/`Unregister<T>`; consumers resolve with `TryGet<T>()` and fall back locally when no implementation is loaded. Never bake optional domain calls into `ProjectSession` or `RvelentRuntime`.
- **External Binaries (`RvelentSDK`)**: Export `RV_EXPORT_DYNAMIC_MODULE(Class, "Id")` (and `RV_EXPORT_EDITOR_EXTENSION(Class)` for Editor extensions). When a dynamic DLL registers a service into `ServiceRegistry`, own the instance inside the `IModule` and use `RegisterExternal<T>(ptr)` + `Unregister<T>()` in `Shutdown()` so `std::shared_ptr` deleters never outlive `SDL_UnloadObject`.
- **Unified Add-on Manifests (`AddonManifest` / `AddonRegistry`)**: All `.rinterface`, `.rmodule`, `.rframework`, `.rplugin`, and `.rextension` manifests share `author`, `category`, `tags`, `requiresAddons`, `requiresInterfaces`, `requiresRestart`, and optional `target` (for Extensions); `.rinterface` packs also list their contract `headers`.
- **Singletons Across DLLs**: Static/global registries (`Log`, `AssetManager`) must hide STL containers inside `.cpp` anonymous namespaces behind `RV_API` accessors.
- **Unified MSVC Runtime**: All engine, add-on, and `ThirdParty/` targets inherit the shared DLL CRT (`/MD` / `/MDd`) from the global `CMAKE_MSVC_RUNTIME_LIBRARY`; never override to `/MT` or a static runtime inside a target or subproject, since allocations cross DLL boundaries.
- **Security Boundaries**:
  - Untrusted external binaries are blocked (`AddonStatus::Untrusted`) until approved into gitignored `Config/TrustedAddons.json`.
  - Keep `VFS::Resolve` (`SafeJoinUnder`) strict against `..` or root escapes.
  - Preserve `RVELENT_SHIPPING=ON` compile-time lockout (disables external directory discovery and strips `EditorOnly` / `DeveloperOnly` modules).

---

## 3. Editor UI & Code Style Rules

- **Theme & Naming**: Use modern dark DCC workflow styling; never reference third-party engine or product names in UI labels, code comments, or docs. Use neutral slate headers (`EditorComponents::BeginCategorySection`), dark theme tokens (`EditorTheme::GetPalette()`), and a single close button next to panel titles.
- **Widgets**: Always place **labels before controls** (`EditorComponents::BeginKeyValueTable` + `EditorComponents::KeyValueLabel`), provide per-property Reset/Undo hooks, and use `EditorWidgets::GreenAddButton` for `+ Add` actions.
- **Clean Code & Comments**: Keep functions small, avoid duplicating widget/scene boilerplate, avoid hardcoded demo data, and do not add tutorial narration comments.
- **Documentation Rule**: **Never include repository directory/folder-tree layouts** in `README.md` or `docs/` markdown files.

---

## 4. Build, Repository & Verification Rules

- **Workspace Hygiene**: Keep submodules untouched in `ThirdParty/`, CMake intermediates in `build/`, executables/DLLs in `Bin/`, starter project templates in `Templates/`, and local test projects in gitignored `Projects/`. Never mix build directories inside `ThirdParty/` or nested subdirs like `build/vs2026/`.
- **CMake Presets**: Default `windows-x64` sets `RVELENT_SHARED_RUNTIME=ON`. After editing `CMakeLists.txt`, build targets sequentially (`cmake --preset windows-x64`, then build `RvelentEditor`, then `RvelentGame`) so parallel MSBuild doesn't race `ZERO_CHECK`.
- **Verification**: Any code change must compile cleanly and pass a headless boot check (`RvelentEditor.exe` and/or `RvelentGame.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj"`) with clean logs and zero unexpected stderr.

---

## 5. Self-Updating Context & Handoff Protocol (Mandatory for AI Agents)

Because multiple developers and AI assistants work across sessions, keep shared repository memory current before wrapping up meaningful work:

1. **Before Starting**: Read [CHANGELOG.md](CHANGELOG.md) (top recent entries) and [docs/ROADMAP.md](docs/ROADMAP.md) to see what changed since the last session and avoid redoing solved problems.
2. **Before Finishing a Feature or Preparing a PR**:
   - **Prepend a brief dated entry to [CHANGELOG.md](CHANGELOG.md)** recording: branch/commit focus, what changed (only verified symbols/behaviors), any newly introduced caveats, and exact verified build/runtime checks.
   - **Update [docs/ROADMAP.md](docs/ROADMAP.md)** if an item moved from planned -> in-progress -> completed, or new follow-up work was identified.
   - **Update [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** if kernel contracts, dependencies, or package ABIs changed (strictly without adding folder structure trees).
   - **Update [AGENTS.md](AGENTS.md)** *only* if a permanent cross-cutting rule changed—keep this file concise.
3. **Git Hygiene**: Prefer logical, bisectable commits per subsystem/concern instead of one giant catch-all commit, and never commit `Config/TrustedAddons.json`, `Config/TrustedPackages.json`, `imgui.ini`, or local test projects under `Projects/`.
