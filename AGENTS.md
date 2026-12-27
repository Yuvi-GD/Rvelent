# Rvelent Engineering & Agent Guide

Rvelent is a modular **C++23** 3D engine designed around one lean `RvelentCore` library, role-based capability modules and frameworks owning their own clean public headers, and one unified `.raddon` manifest pipeline. Read the latest entries in [CHANGELOG.md](CHANGELOG.md) and [docs/ROADMAP.md](docs/ROADMAP.md) before starting non-trivial changes, and update them before handing off work.

---

## 1. Core Architecture & Boundary Rules

1. **Zero UI / Backend / ECS Bleed Across Boundaries**
   - `RvelentCore` (`Source/Core/`) never includes or links `Editor/`, `Dear ImGui`, `DiligentCore`, `Jolt`, `Tether`, or `EnTT`.
   - `SDL3` is linked privately inside `RvelentCore` for `PlatformWindow` and `PlatformInput` — `<SDL3/...>` must never appear in public headers, and headless mode skips `SDL_Init`.
   - Dear ImGui is owned by the Editor (`if(RVELENT_BUILD_EDITOR AND NOT RVELENT_SHIPPING)` in `CMakeLists.txt`). `RvelentGame` and `RvelentProgram` never link ImGui.
2. **Thin Engine Lifecycle**
   - `RvelentEngine` (`Source/Core/KernelHost/`) implements `IModuleHost` (`GetServices()`, `GetScheduler()`, `GetEventBus()`, `GetBootWindowProps()`, `GetPlatformWindow()`, `GetPlatformInput()`, `IsShippingBuild()`, `IsHeadlessBoot()`).
   - Add-ons implement `IModule` (`Source/Core/IModule.h`) and hook per-frame work via `UpdateScheduler::Schedule(...)`.
3. **Role-Based Add-on Public Headers (No `.rinterface` Packages)**
   - Each add-on owns its third-party-free public header(s) under `Public/<Addon>/`:
     - Modules: `Renderer` (`Diligent`), `Physics` (`Jolt`), `Audio` (`SDL`), `Assets` (`glTF`), `GameUI` (`Tether`), `Threading` (`Default`).
     - Frameworks: `Scene` (`EnTT`).
   - Shared pure data structs (e.g. `MeshData.h`) and `ProjectSession` live in `Source/Core/`.
   - Editor extension hooks (`IEditorExtension.h`, `IEditorPanel.h`, `IEditorUI.h`) live in `Source/Editor/Core/`.
4. **Coordinate System & ECS Conventions**
   - World space is **Z-Up** (`+Z` Up, yaw around Z, pitch around X).
   - EnTT scene graph (`Scene`, intrusive `HierarchyComponent`, `GameManager`, `SceneControllerBase`) lives cleanly inside `Addons/Frameworks/Scene/` with `ENTT_API_EXPORT`/`ENTT_API_IMPORT` cross-DLL settings. Keep components as pure data structs.
5. **Hardware/OS Neutrality**
   - Never hardcode Windows-only APIs or `.dll` extensions inside engine or add-on code — use `OSProcess`/`DynamicLibrary` and `PlatformWindow::OpenFileDialog` / `OpenFolderDialog`.

---

## 2. Unified `.raddon` System, Dependency Rules & Security

Every add-on uses a single **`.raddon`** manifest format under `Addons/` (and project-local `Addons/`, `Plugins/`, `Extensions/`). The `"kind"` JSON field drives UI filtering (`Modules | Frameworks | Extensions | Plugins`), settings routing, and strict dependency-rank validation:

| Kind | Rank | Layer | Notes |
| :--- | :--- | :--- | :--- |
| **`Module`** | `1` | Layer 2 | Capability drivers (`Renderer`, `Physics`, `Audio`, `Assets`, `GameUI`, `Threading`) |
| **`Framework`** | `2` | Layer 3 | Domain/game rules built on Modules (`Scene`) |
| **`Plugin`** | `3` | Layer 3+ | Game/project features or integrations |
| **`Extension`** | `3` | Layer 3+ | Editor-only tooling (`editorOnly: true`) |

- **Dependency Direction Rule**: Higher → Lower (`Plugin` → `Framework` → `Module` → `RvelentCore`) and Same-Layer DAGs (`Module` ↔ `Module`) are allowed. **Lower → Higher dependencies and cycles are forbidden** and rejected by `AddonRegistry`.
- **Backend Selection**: Role-named add-ons declare `"backend"` and `"availableBackends"` (persisted under `addonBackends` in `Config/EngineConfig.json`) so backend switches happen cleanly inside the same add-on without duplicating manifests.
- **External Binaries (`RvelentSDK`)**: Export `RV_EXPORT_DYNAMIC_MODULE(Class, "Id")` (and `RV_EXPORT_EDITOR_EXTENSION(Class)` for Editor extensions). Own services inside the `IModule` and use `RegisterExternal<T>(ptr)` + `Unregister<T>()` in `Shutdown()` so `std::shared_ptr` deleters never outlive library unload.
- **Unified MSVC Runtime**: All targets inherit `/MD` or `/MDd` from global `CMAKE_MSVC_RUNTIME_LIBRARY`.
- **Security Boundaries**:
  - Untrusted external binaries are blocked (`AddonStatus::Untrusted`) until approved in gitignored `Config/TrustedAddons.json`.
  - Keep `VFS::Resolve` strict against `..` or root escapes.
  - Preserve `RVELENT_SHIPPING=ON` compile-time lockout (disables external discovery and strips Editor-only add-ons).

---

## 3. Editor UI & Code Style Rules

- **Theme & Naming**: Modern dark DCC styling; never reference third-party engine/product names in UI labels, code comments, or docs. Use `EditorComponents::BeginCategorySection`, `EditorTheme::GetPalette()`, and a single close button next to panel titles.
- **Widgets**: Always place **labels before controls** (`EditorComponents::BeginKeyValueTable` + `EditorComponents::KeyValueLabel`), provide per-property Reset/Undo hooks, and use `EditorWidgets::GreenAddButton` for `+ Add` actions.
- **Window & Panel Ownership**: Editor window chrome, layouts, and document tabs belong in `Source/Editor/Core/Window.h/.cpp`; dockable panels derive from `Source/Editor/Core/Panel.h/.cpp`; reusable UI widgets belong in `Source/Editor/Components/`.
- **Clean Code & Docs**: Keep functions small, avoid duplicate boilerplate, and **never include repository directory/folder-tree layouts** in `README.md` or `docs/`.

---

## 4. Build, Repository & Verification Rules

- **Workspace Hygiene**: Keep submodules untouched in `ThirdParty/`, CMake intermediates in `build/`, executables/DLLs in `Bin/`, starter templates in `Templates/`, and local test projects outside the repo under `<UserDocuments>/Rvelent Projects`.
- **CMake Presets**: Default `windows-x64` sets `RVELENT_SHARED_RUNTIME=ON`. After editing `CMakeLists.txt`, configure with `cmake --preset windows-x64` and build targets sequentially (`RvelentEditor`, `RvelentGame`, `RvelentProgram`).
- **Verification**: Any code change must compile cleanly and pass sequential smoke checks (`RvelentProgram.exe`, `RvelentGame.exe`, `RvelentEditor.exe`) with clean logs and zero unexpected stderr.

---

## 5. Self-Updating Context & Handoff Protocol

1. **Before Starting**: Read top entries in [CHANGELOG.md](CHANGELOG.md) and [docs/ROADMAP.md](docs/ROADMAP.md).
2. **Before Finishing**:
   - Prepend a dated entry to [CHANGELOG.md](CHANGELOG.md) with verified changes, caveats, and exact build/smoke results.
   - Update [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) if contracts, targets, or status changed (no folder structure trees).
   - Never commit `Config/TrustedAddons.json`, `Config/TrustedPackages.json`, `Config/Projects.json`, `imgui.ini`, or local test projects.
