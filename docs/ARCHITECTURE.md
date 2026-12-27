# Rvelent Architecture

Rvelent is a modular **C++23** 3D engine organized around a single `RvelentCore` library, role-based capability modules and frameworks owning their own third-party-free public headers, and one unified `.raddon` manifest pipeline.

---

## 1. Three-Layer Architecture & Boundaries

```mermaid
flowchart TD
    Program["RvelentProgram (Headless / CLI / AI / MCP)"] --> Core["RvelentCore (Engine Loop, AddonRegistry, Scheduler, EventBus, VFS, AssetManager, ProjectSession, Private SDL3 Platform)"]
    Game["RvelentGame (Standalone Launch)"] --> Core
    Editor["RvelentEditor (Detached App owning Dear ImGui, Window, Panel)"] --> Core
    SDK["RvelentSDK Interface"] --> Core

    Extensions[".raddon (kind: Extension, editorOnly: true)"] -.-> Editor
    Plugins[".raddon (kind: Plugin)"] -.-> Scene["Scene (kind: Framework, backend: EnTT)"]
    Scene -.-> Modules["Capability Modules (.raddon, kind: Module): Renderer, Physics, Audio, Assets, GameUI, Threading"]
    Modules -.-> Core
```

**Core Boundary Rule:** `RvelentCore` merges the former `RvelentKernel` and `RvelentRuntime` libraries into one shared library (static when `RVELENT_SHIPPING=ON` or `RVELENT_SHARED_RUNTIME=OFF`) with a single `RV_API` export macro. `SDL3` is linked privately inside `RvelentCore` for `PlatformWindow` and `PlatformInput` (no `<SDL3/...>` in public headers; headless mode skips `SDL_Init`). `RvelentCore` never links `EnTT`, `DiligentCore`, `Jolt`, `Tether`, or `Dear ImGui`. `Dear ImGui` is defined and owned by the Editor build configuration (`if(RVELENT_BUILD_EDITOR AND NOT RVELENT_SHIPPING)`).

---

## 2. Unified `.raddon` System & Strict Dependency Direction

Every add-on uses a single `.raddon` manifest format discovered recursively under `Addons/` (and project-local `Addons/`, `Plugins/`, `Extensions/`). The `"kind"` metadata field drives filtering in the Editor (`Modules | Frameworks | Extensions | Plugins`), settings routing, and dependency rank validation:

| Kind | Rank | Layer | Role |
| :--- | :--- | :--- | :--- |
| **`Module`** | `1` | Layer 2 | Low-level capability driver (`Renderer`, `Physics`, `Audio`, `Assets`, `GameUI`, `Threading`) |
| **`Framework`** | `2` | Layer 3 | Domain/game rules built on Modules (`Scene`) |
| **`Plugin`** | `3` | Layer 3+ | Game/project features or integrations |
| **`Extension`** | `3` | Layer 3+ | Editor-only tooling (`editorOnly: true`) |

**Dependency Direction Rule (enforced by `AddonRegistry`):**
- **Higher → Lower:** Allowed (`Plugin` → `Framework` → `Module` → `RvelentCore`).
- **Same Layer → Same Layer:** Allowed as an acyclic DAG (`Module` ↔ `Module`, e.g., `Physics` → `Renderer` for debug lines).
- **Lower → Higher:** Forbidden and rejected with `AddonStatus::MissingDependency` and a logged direction error (`m_DiscoveredKinds` covers all engine `.raddon` manifests before module startup).
- **Cycles:** Rejected with `AddonStatus::MissingDependency` (`Circular add-on dependency detected`).

---

## 3. Role-Based Add-ons & Backend Selection

Add-ons are named by **role** rather than vendor library. Each add-on owns its clean, third-party-free public header(s) under `Public/<Addon>/` (no separate `.rinterface` packages) and declares `"backend"` + `"availableBackends"` for restart-based backend selection via `EngineConfig.json` (`addonBackends`):

| Add-on (`id`) | Kind | Current Backend | Public Header Owner |
| :--- | :--- | :--- | :--- |
| **`Renderer`** | `Module` | `Diligent` | `Addons/Modules/Renderer/Public/Renderer/` (`Renderer.h`, `RenderSceneView.h`, `EditorRenderBridge.h`, `RenderDiligentService.h`, `RenderDiligentNative.h`) |
| **`Physics`** | `Module` | `Jolt` | `Addons/Modules/Physics/Public/Physics/Physics.h` |
| **`Audio`** | `Module` | `SDL` | `Addons/Modules/Audio/Public/Audio/Audio.h` |
| **`Assets`** | `Module` | `glTF` | `Addons/Modules/Assets/Public/Assets/Assets.h` (`MeshData.h` shared in `Source/Core/Assets/`) |
| **`GameUI`** | `Module` | `Tether` | `Addons/Modules/GameUI/Public/GameUI/GameUI.h` |
| **`Threading`** | `Module` | `Default` | `Addons/Modules/Threading/Public/Threading/JobSystem.h` |
| **`Scene`** | `Framework` | `EnTT` | `Addons/Frameworks/Scene/Public/Scene/` (`WorldService.h`, `SceneController.h`, `Components.h`, `Scene.h`, `GameManager.h`, `SceneSerializer.h`) |

`IModule.h` lives in `Source/Core/IModule.h` as the single addon lifecycle contract, and Editor extension hooks (`IEditorExtension.h`, `IEditorPanel.h`, `IEditorUI.h`) live inside `Source/Editor/Core/`.

---

## 4. SDK Distribution & Security Boundaries

- **Versioned SDK (`RvelentConfig.cmake`):** `cmake --install <build> --config <Config> --prefix <prefix> --component RvelentSDK` installs `RvelentCore`, role-named addon targets (`Rvelent::Scene`, `Rvelent::Renderer`, `Rvelent::Physics`, `Rvelent::Audio`, `Rvelent::Assets`, `Rvelent::GameUI`, `Rvelent::Threading`), compiled `spdlog`/`glm`, SDK headers, and `RvelentAddons.cmake` (`rv_add_external_addon`).
- **C ABI & Configuration Handshake (`RV_EXPORT_DYNAMIC_MODULE`):** Verified against `kModuleMagic`, `kModuleAbiVersion`, `sdkVersion`, `toolchainFingerprint`, and `kModuleIsDebugBuild`. All MSVC targets inherit `/MD` or `/MDd`.
- **Trust Gate (`AddonTrustStore`):** External native binaries are blocked (`AddonStatus::Untrusted`) until approved into gitignored `Config/TrustedAddons.json`.
- **VFS Escape Guard:** `VFS::Resolve` blocks `..` traversal; `VFS::GetProjectsRoot()` anchors at `<UserDocuments>/Rvelent Projects`.
- **Shipping Lockout (`RVELENT_SHIPPING=ON`):** Disables external directory discovery and dynamic loading, compiling `STATIC_ADDON_NAMES` statically into `RvelentCore` and stripping Editor-only add-ons.
