# Rvelent Development Log & Handoff Ledger

Short chronological ledger shared across contributors and AI agents. **Prepend new entries at the top** before ending a session or opening a PR so the next person/agent knows the exact repo state without re-reading old chat histories.

### Entry Template
```markdown
## YYYY-MM-DD — <Short Summary> (`<branch>` / `<commit>`)
- **Changed:** Concise summary of behavior, modules, or interfaces added/modified.
- **Verified:** Exact build/smoke commands and outcomes observed.
- **Open / Next:** Anything unfinished, deferred, or needing follow-up.
```

---

## 2026-12-14 — Modular Engine Kernel, Package SDK, Editor Manager & Shipping Lock (`feat/modular-kernel`, Phases 1–5)
- **Changed:**
  - Introduced the thin Engine Kernel (`RvelentEngine` implementing `IModuleHost`), `ServiceRegistry` (`InterfaceId<T>` + `RegisterExternal`), deterministic `UpdateScheduler`, and topological `ModuleRegistry` (`62e9736`).
  - Added DLL-safe singletons (`Log`, `AssetManager`), `RV_API` export macros, `VFS::Resolve` escape protection (`SafeJoinUnder`), and `RVELENT_SHIPPING` option (`43ecdda`).
  - Implemented cross-platform `.rmodule` / `.rplugin` / `.rextension` manifests, `SDL_LoadObject` loader with C ABI + Debug/Release verification (`RV_EXPORT_DYNAMIC_MODULE`), and `PackageTrustStore` (`Config/TrustedPackages.json`) (`8d86d6d`).
  - Enabled `RVELENT_SHARED_RUNTIME=ON` default in `CMakePresets.json`, added `RvelentSDK` CMake target, Editor **Modules & Plugins** (`PackagesPanel`) with Trust Approval modal, `EngineConfig.json` `activeModules` enforcement, `IEditorExtension` (`RV_EXPORT_EDITOR_EXTENSION`) host binding, `SDL_CreateProcess` 1-click **Save & Restart**, and three built sample packages (`Sample_Profiler`, `Sample_Telemetry`, `Sample_SceneStats`) (`da4dfa5`..`94595f3`).
  - Updated `docs/ARCHITECTURE.md`, `README.md`, `CONTRIBUTING.md`, `docs/ROADMAP.md`, Root `AGENTS.md`, and `.agents/skills/` (`4a97f8a`+).
- **Verified:**
  - `RVELENT_SHIPPING=ON` (`RvelentGame.exe` static build): booted `ShowcaseProject` cleanly in `Shipping mode` with external discovery disabled even with `Config/TrustedPackages.json` present.
  - Restored `RVELENT_SHARED_RUNTIME=ON` dev build (`RvelentRuntime.dll`, `RvelentEditor.exe`, `RvelentGame.exe`, `Sample_Profiler.dll`, `Sample_Telemetry.dll`, `Sample_SceneStats.dll`): all built cleanly (`exit code 0`), blocked untrusted packages by default, and started/bound all 3 dynamic packages cleanly when trusted (`RUNNING_CLEAN`, zero stderr).
- **Open / Next:**
  - Ready for PR from `feat/modular-kernel` into `main`, then next domain tracks in [ROADMAP.md](ROADMAP.md) (`IAudioSystem`, `IPhysicsSystem`, TaskFlow/EnkiTS `IJobSystem`).
