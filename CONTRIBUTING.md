# Contributing to Rvelent

Thanks for building with Rvelent! Before writing code or opening a PR, please review [AGENTS.md](AGENTS.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/ROADMAP.md](docs/ROADMAP.md), and [CHANGELOG.md](CHANGELOG.md).

---

## Development Setup (Windows)

- **Compiler:** Visual Studio 2026 (`MSVC` with C++23 support)
- **Build Tool:** CMake **3.30+**
- **Submodules:** Clone with `--recursive` (or run `git submodule update --init --recursive`) so `ThirdParty/` dependencies are present.

Configure and build using the included CMake presets (`RVELENT_SHARED_RUNTIME=ON` is enabled by default in `windows-x64`):

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-debug --target RvelentEditor -j
cmake --build --preset windows-x64-debug --target RvelentGame -j
cmake --build --preset windows-x64-debug --target Sample_Profiler Sample_Telemetry Sample_SceneStats -j
```

> **Tip:** If you modify `CMakeLists.txt`, run `cmake --preset windows-x64` first and build `RvelentEditor` and `RvelentGame` sequentially to avoid parallel `ZERO_CHECK` races. Never create build directories inside `ThirdParty/`.

---

## Extending Rvelent Without Core Bloat

Prefer building new subsystems, backends, or tools as standalone modular packages linked against `RvelentSDK` rather than hardcoding dependencies into `RvelentRuntime` or `EditorLayer`:

- **Interface Contracts (`.rinterface`):** Multi-file header-only contract packs (`Include/<Category>/*.h`) for optional domains (`IPhysicsSystem`, `IAudioSystem`, `IAnimationSystem`, `INavigationSystem`). They are optional bridges: implementation modules register the contract in `ServiceRegistry`, and consumers call `TryGet<T>()` with local fallback when no provider is loaded.
- **Engine Modules (`.rmodule`):** Implement a native or `.rinterface` contract (`IRenderer`, `IProfiler`, `IJobSystem`, `IPhysicsSystem`, `IAudioSystem`, etc.) and register it in `ServiceRegistry` (`RegisterExternal` + `Unregister` for dynamic DLLs). Switch active providers in `Config/EngineConfig.json`.
- **Frameworks (`.rframework`):** Build higher-level subsystems on top of modules (`requiresAddons`) and expose services such as `IWorldService`.
- **Runtime Plugins (`.rplugin`):** Implement gameplay/runtime features enabled per project via `.rproj` (`enabledPlugins`).
- **Editor Extensions (`.rextension`):** Export `RV_EXPORT_EDITOR_EXTENSION` implementing `IEditorExtension` (`OnRegister(IEditorHost&)`) to add menus, spawn presets, or panels cleanly without polluting `RvelentRuntime`.

Add-ons live in categorized folders under `Addons/<KindPlural>/<Category>/<AddonName>/` (for example `Addons/Modules/Rendering/Render_Diligent/` or `Addons/Interfaces/Physics/Rvelent_Physics/`).

To test external native packages in **Rvelent Editor**, open **Window -> Add-ons**, click **Review & Trust...**, approve the binary, then choose **Save & Restart** in the global restart prompt.

---

## Commit, Documentation & Handoff Hygiene

1. **Logical Commits:** Split multi-domain changes into clean, single-purpose commits (`feat(...)`, `fix(...)`, `docs(...)`).
2. **Keep Local Files Uncommitted:** Never commit `Config/TrustedAddons.json`, legacy `Config/TrustedPackages.json`, `imgui.ini`, `Projects/`, `Bin/`, or `build/`.
3. **Update Shared Context Before Wrapping Up:**
   - Prepend a concise dated entry to [CHANGELOG.md](CHANGELOG.md) summarizing what changed, which symbols/interfaces were added or touched, and what checks passed.
   - Update [docs/ROADMAP.md](docs/ROADMAP.md) if a planned item moved to `In Progress` or `Completed`.
   - Keep `README.md` and `docs/` free of project directory-tree diagrams.
