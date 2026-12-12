# Rvelent Architecture

Rvelent is a modular **C++23** 3D game engine structured around strict dependency boundaries between **Runtime**, **Pluggable Backend Modules**, and **Editor**.

## 1. Subsystem Dependency Rule

```mermaid
flowchart TD
    Editor[RvelentEditor App] --> Runtime[RvelentRuntime Library]
    Game[RvelentGame App] --> Runtime

    Runtime --> Core[Core: Log, Types, std::expected]
    Runtime --> Interfaces[Interfaces: IRenderer, IWindow, IPhysicsSystem, IAudioSystem]
    Runtime --> Scene[Scene: EnTT Registry, Components, SceneSystem]
    Runtime --> Graphics[Graphics: MeshData, MeshPreset, MeshGenerator]
    Runtime --> Platform[Platform: SDL3 Window & Events]
    Runtime --> UI[Runtime UI: TetherHost ECS]

    RenderModule[Render_Diligent] -.implements.-> Interfaces
    PhysicsModule[Physics_Jolt - Planned] -.implements.-> Interfaces
```

**Core Rule:** `RvelentRuntime` never includes or depends on `Editor`, `ImGui`, or any concrete renderer backend (`Diligent`, `Wicked`, `Filament`).

---

## 2. Technology Stack

| Layer | Technology | Role |
| :--- | :--- | :--- |
| **Language** | **C++23** | `std::expected`, `std::format`, `std::filesystem`, zero compiler extensions |
| **Build System** | **CMake 3.30+ & `CMakePresets.json`** | Unified `windows-x64` Visual Studio 2026 preset |
| **Platform HAL** | **SDL3 (`3.4.22`)** | Windowing, high-DPI display scale, OS handles, input events |
| **Renderer Backend** | **Diligent Engine (`DiligentCore`)** | D3D12 (Windows default) with cross-platform Vulkan/Metal/WebGPU architecture |
| **ECS & Scene** | **EnTT (`3.14.0`)** | Entity registry, `Transform`, `Mesh`, `Light`, `Camera`, `Rotator` components |
| **Math** | **GLM (`1.0.1`)** | Unified vectors, matrices, transforms across Runtime and Renderer |
| **Logging** | **spdlog (`1.15.0`)** | Unbuffered structured logging (`RV_CORE_*`, `RV_*`) |
| **Editor UI** | **Dear ImGui (`docking`)** | Dockable Outliner, Details, Output Log, Viewport, and Status Bar |
| **Runtime UI** | **Tether UI (`0.0.4`)** | C99 ECS-driven runtime UI integrated via `TetherHost` |

---

## 3. ECS & Scene Pipeline

1. **Entities** are `entt::entity` identifiers managed by `Rvelent::Scene`.
2. **Components** (`TagComponent`, `TransformComponent`, `MeshComponent`, `LightComponent`, `CameraComponent`, `RotatorComponent`) are pure data structs.
3. **Systems** (`SceneSystem::Update`) process component views each frame before rendering.
4. **Rendering** (`DiligentRenderer::RenderScene`) queries the `entt::registry` directly for the active `CameraComponent`, `LightComponent`, and visible `MeshComponent` entities, rendering GPU-cached `MeshPreset` geometry (`Cube`, `Sphere`, `Torus`, `Cone`, `Plane`) into an offscreen viewport target.

---

## 4. Pluggable Renderer Contract (`IRenderer`)

To keep rendering backends swappable without modifying gameplay or editor code:
- `IRenderer` accepts backend-agnostic `RenderInitParams` (native OS window handle, dimensions, VSync).
- Offscreen scene rendering (`GetViewportTexture()`, `ResizeViewport()`) and UI overlay hooks (`SetUIOverlayCallback()`) are decoupled from the swapchain presentation pass.
- Runtime viewport controls (`SetGridVisible()`, `SetScenePaused()`) communicate through `IRenderer` rather than backend-specific headers.
