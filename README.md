<div align="center">

# Rvelent Engine
### **RVELENT** : Modular C++23 3D Game Engine & Editor

[![License](https://img.shields.io/badge/license-MIT-2ea44f)](LICENSE)
![Language](https://img.shields.io/badge/language-C%2B%2B23-blue)
![Renderer](https://img.shields.io/badge/renderer-Diligent%20Engine-orange)
![Platform HAL](https://img.shields.io/badge/HAL-SDL3-informational)

**Target Platforms:**
![Windows](https://img.shields.io/badge/Windows-0078D6?logo=windows&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)
![macOS](https://img.shields.io/badge/macOS-000000?logo=apple&logoColor=white)
![WebGPU](https://img.shields.io/badge/WebGPU-654FF0?logo=webassembly&logoColor=white)

*Rvelent is in early active development. Built around a modular Engine Kernel, swappable backend modules, and a dockable Editor.*

[**Quick Start**](#quick-start) &nbsp;|&nbsp;
[**Architecture**](docs/ARCHITECTURE.md) &nbsp;|&nbsp;
[**Roadmap**](docs/ROADMAP.md) &nbsp;|&nbsp;
[**Contributing**](CONTRIBUTING.md) &nbsp;|&nbsp;
[**License**](#license)

</div>

---

Rvelent is an open-source, modular 3D engine designed around clean separation between `RvelentRuntime`, installable interface contracts (`.rinterface`), swappable tech modules (`.rmodule`), frameworks (`.rframework`), runtime game plugins (`.rplugin`), Editor extensions (`.rextension`), and `RvelentEditor`. Scene and gameplay run on an **EnTT** ECS, platform and dynamic loading are abstracted through **SDL3**, and 3D rendering is powered by **Diligent Engine** behind `IRenderer`.

---

## Core Systems

### 1. Thin Kernel & Swappable Interfaces
- **`RvelentEngine` (`IModuleHost`)** coordinates `ServiceRegistry`, `UpdateScheduler`, `EventBus`, and `AddonRegistry` without coupling gameplay or editor layers to backend implementations.
- **Abstract Interfaces:** native contracts (`IWindow`, `IInputSystem`, `IJobSystem`, `IAssetImporter`, `IRenderer`, `IUISystem`, `IProfiler`, `IWorldService`, `ISimulationSession`) under categorized `Source/Interfaces/`, plus an optional `.rinterface` bridge example (`ITelemetrySink` in `Sample_TelemetryBridge`) resolved through `TryGet<T>()` with local fallback.
- **Built-in Engine Modules:** `Threading_Default`, `Scene_EnTT`, `Platform_SDL`, `Assets_glTF`, `Audio_SDL` (SDL3 WAV/tone playback and Z-Up spatial listener sync), `Render_Diligent` (D3D12 PBR/procedural mesh & glTF renderer with batched 3D debug lines and optional custom viewport passes), and `UI_Tether`. Public SDK access is available through `Rvelent::Render_Diligent`.

### 2. Data-Oriented ECS (`EnTT`) & Scene Module
- Entities compose `TagComponent`, `HierarchyComponent`, `TransformComponent`, `MeshComponent`, `LightComponent`, `CameraComponent`, `RotatorComponent`, and `SceneSettingsComponent`.
- **Projects & Scenes:** `.rproj` descriptors, level templates (`Blank`, `BasicLit`, `Showcase`), `GameManager` for persistent state, and pluggable `SceneControllerBase` implementations.

### 3. Dual UI Architecture
- **Editor Workspace (`Dear ImGui` docking):** Outliner (drag-drop hierarchy, category spawn menu), Details (per-property Reset/Undo), Content Browser (Project/Engine/Plugin mounts & glTF import), Output Log, Undo History, Settings, and the type-separated **Add-ons** manager.
- **Runtime UI (`Tether UI`):** Integrated behind `IUISystem` for in-game HUDs and overlays.

---

## Modular Packages & SDK

External C++ binaries link against the `RvelentSDK` interface (`RVELENT_SHARED_RUNTIME=ON`) and resolve cross-platform via `SDL_LoadObject`. Every dynamic add-on passes a magic/ABI-version/SDK-version/toolchain-fingerprint handshake before startup. CMake belongs to repository builds only; compiled packages do not require CMake or source-package CMake files to load.

- **Interface Contracts (`.rinterface`):** Header-only multi-file contract packs (`Include/<Category>/*.h`) discovered before all other add-ons, with a working `Sample_TelemetryBridge` (`ITelemetrySink`) example; implementation modules opt in through `ServiceRegistry` while consumers stay decoupled.
- **Engine Modules (`.rmodule`):** Swap or extend core subsystems via `Config/EngineConfig.json` (`activeModules`) — includes `Scene_EnTT` (`IWorldService`, Z-Up scene graph, `GameManager`, and `SceneSerializer`) and `Sample_Profiler` (`IProfiler`).
- **Frameworks (`.rframework`):** Subsystems built on modules — includes `Sample_GameFramework` (`requiresAddons: Scene_EnTT`, verify cross-DLL EnTT storage parity).
- **Runtime Plugins (`.rplugin`):** Project-enabled gameplay/diagnostic features via `.rproj` (`enabledPlugins`) — includes `Sample_Telemetry`.
- **Editor Extensions (`.rextension`):** Editor-only menu actions, spawn items, and panels via `IEditorExtension` (`IEditorHost`) — includes `Sample_SceneStats`.
- **Security & Shipping Lock:** Untrusted external binaries require explicit approval in the **Add-ons** trust review (`Config/TrustedAddons.json`). Configuring with `-DRVELENT_SHIPPING=ON` builds a locked static runtime that disables external discovery and strips Editor/Developer modules.
- **Stack Profiles & Versioned SDK:** Select curated stacks (`Stack_HeadlessSim`, `Stack_3DGame` under `Config/Stacks/`) with `--stack <name>`; cycles across add-on kinds are rejected as missing dependencies. `cmake --install build --config <Config> --prefix <prefix>` exports `RvelentConfig.cmake` (`find_package(Rvelent CONFIG REQUIRED)`) and `rv_add_external_addon(...)`, demonstrated by the standalone `Samples/ExternalPlugin` project.

---

## Quick Start

### Prerequisites
- **Compiler:** C++23-capable compiler (**Visual Studio 2026** / MSVC on Windows)
- **Build System:** CMake **3.30+**
- **Dependencies:** Submodules in `ThirdParty/` (`SDL3`, `EnTT`, `glm`, `spdlog`, `Tether`, `imgui`, `DiligentCore`, `DiligentTools`)

### Build & Run (Windows)

```bash
git clone --recursive https://github.com/Yuvi-GD/Rvelent.git
cd Rvelent
cmake --preset windows-x64
cmake --build --preset windows-x64-debug --target RvelentEditor -j
cmake --build --preset windows-x64-debug --target RvelentGame Scene_EnTT Sample_GameFramework Sample_Profiler Sample_Telemetry Sample_SceneStats -j
./Bin/Debug/RvelentEditor.exe
```

You can also open `build/Rvelent.slnx` directly in **Visual Studio 2026** (`RvelentEditor` is configured as the startup project).

---

## License

This project is licensed under the [**MIT License**](LICENSE).
