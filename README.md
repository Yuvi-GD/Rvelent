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

*Rvelent is in early active development. Built as a clean, modular C++23 runtime with pluggable rendering and a dedicated editor.*

[**Quick Start**](#quick-start) &nbsp;|&nbsp;
[**Architecture**](docs/ARCHITECTURE.md) &nbsp;|&nbsp;
[**Core Systems**](#core-systems) &nbsp;|&nbsp;
[**License**](#license)

</div>

---

Rvelent is an open-source, modular **C++23** 3D game engine designed around strict separation between `RvelentRuntime`, backend modules, and `RvelentEditor`. Gameplay and scene logic run on an **EnTT** Entity Component System, platform services are abstracted through **SDL3**, and 3D rendering is powered by **Diligent Engine** behind a backend-agnostic `IRenderer` interface.

---

## Core Systems

### 1. Decoupled Runtime & Pluggable Rendering
- **`RvelentRuntime`** is a standalone C++23 static library with zero dependency on `RvelentEditor` or `Dear ImGui`.
- **`IRenderer`** isolates the graphics backend (`Render_Diligent` using Direct3D 12 on Windows by default), supporting offscreen viewport rendering, live camera/light queries, and swappable backends.
- **`MeshGenerator`** provides `Static`, `Dynamic`, and `Skeletal` mesh abstractions alongside built-in procedural presets (`Cube`, `Sphere`, `Torus`, `Cone`, `Plane`).

### 2. Data-Oriented ECS (`EnTT`)
- Entities are lightweight IDs with composable components: `TagComponent`, `TransformComponent`, `MeshComponent`, `LightComponent`, `CameraComponent`, and `RotatorComponent`.
- `SceneSystem` drives runtime component updates each frame, while `DiligentRenderer` renders directly from the active `entt::registry`.

### 3. Dual UI Architecture
- **Editor Workspace (`Dear ImGui` docking):** Dockable **Outliner** (with actor search & entity creation), **Details** (with live component inspection and `+ Add Component`), **Output Log**, **Viewport**, and status bars.
- **Runtime / In-Game UI (`Tether UI`):** Integrated via `TetherHost` for ECS-driven runtime UI layouts and interactive viewport controls.

---

## Quick Start

### Prerequisites
- **Compiler:** C++23-capable compiler (**Visual Studio 2026** / MSVC `v145` on Windows)
- **Build System:** CMake **3.30+**
- **Dependencies:** Submodules in `ThirdParty/` (`SDL3`, `EnTT`, `glm`, `spdlog`, `Tether`, `imgui`, `DiligentCore`, `DiligentTools`)

### Build & Run (Windows)

```bash
git clone --recursive https://github.com/Yuvi-GD/Rvelent.git
cd Rvelent
cmake --preset windows-x64
cmake --build --preset windows-x64-debug --target RvelentEditor -j
./Bin/Debug/RvelentEditor.exe
```

You can also open `build/Rvelent.slnx` directly in **Visual Studio 2026** (`RvelentEditor` is configured as the startup project).

---

## License

This project is licensed under the [**MIT License**](LICENSE).
