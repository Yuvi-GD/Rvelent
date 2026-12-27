# Rvelent Engineering Changelog

Chronological engineering changes, verification, and handoff notes. **Prepend new entries at the top** before ending a session or opening a PR so the next contributor knows the verified repository state.

### Entry Template
```markdown
## YYYY-MM-DD — <Short Summary> (`<branch>` / `<commit>`)
- **Changed:** Concise summary of behavior, modules, or interfaces added/modified.
- **Verified:** Exact build/smoke commands and outcomes observed.
- **Open / Next:** Anything unfinished, deferred, or needing follow-up.
```

---

## 2026-12-17 — Borderless Editor Window Chrome & Modular `EditorComponents` (`feat/gameplay-stack`)
- **Changed:**
  - Added borderless window support and custom window controls to `IWindow` ([IWindow.h](Source/Interfaces/Platform/IWindow.h)) and `SDLWindow` ([Window.h](Addons/Modules/Platform/Platform_SDL/Source/Window.h), [Window.cpp](Addons/Modules/Platform/Platform_SDL/Source/Window.cpp)): `WindowProps::borderless`, `Minimize()`, `ToggleMaximize()`, `IsMaximized()`, and `SetTitleBarHitTest(...)` using `SDL_WINDOW_BORDERLESS` + `SDL_SetWindowHitTest` (6px edge resize + draggable titlebar excluding menus and window buttons). Enabled `borderless = true` in `Source/Editor/main.cpp`.
  - Reworked Editor window ownership around `Window` ([Window.h](Source/Editor/Core/Window.h), [Window.cpp](Source/Editor/Core/Window.cpp)) and `Panel` ([Panel.h](Source/Editor/Core/Panel.h), [Panel.cpp](Source/Editor/Core/Panel.cpp)): `Window` now owns an ImGui frame (`Begin`/`End`), an optional layout directly (`SetLayout`/`DrawLayout`), document/layout tabs (`AddTab`/`OpenOrFocusTab`/`CloseTab`/`DrawTabs`), panels (`RegisterPanel`/`DrawPanels`), and direct drawing (`SetDirectDraw`/`DrawDirect`), with borderless window controls and hit-testing (`DrawControls`/`DrawBorder`) isolated inside `Window.cpp` so platform `IWindow` details do not drive Editor UI. `EditorLayer` registers built-in panels with `m_MainWindow`, assigns the dock layout directly, and `ProjectModal` draws its startup browser through an owned `Window`; the eight built-in panels derive from `Panel` and only implement `OnDraw` body content.
  - Created `Source/Editor/Components/PropertyGrid.h` (`BeginCategorySection`, `BeginKeyValueTable`, `KeyValueLabel`, `EndKeyValueTable`, `ResetValueButton`), migrated `DetailsPanel`, `SettingsPanel`, `AddonsPanel`, `ProjectModal`, and `ImGuiEditorUI` to use it, and removed the duplicate helpers from `EditorWidgets.h`.
- **Verified:**
  - `cmake --preset windows-x64` and `cmake --build --preset windows-x64-debug --target RvelentEditor -j 1` succeeded cleanly.
  - Compile-only verification per request (no runtime/smoke tests executed, no commit created).

## 2026-12-17 — `ProjectSession` Rename, `OpenFolderDialog`, Template Exclusion & Project Browser Polish (`feat/gameplay-stack`)
- **Changed:**
  - Renamed runtime session contract and implementation from `ISimulationSession` / `SimulationSession` (`Source/Runtime/Simulation/`) to `IProjectSession` ([IProjectSession.h](Source/Interfaces/Framework/IProjectSession.h)) and `ProjectSession` ([ProjectSession.h](Source/Runtime/Project/ProjectSession.h), [ProjectSession.cpp](Source/Runtime/Project/ProjectSession.cpp)); updated all Runtime, Editor, Game, and Program callers plus `AGENTS.md`, `README.md`, `docs/ARCHITECTURE.md`, and `docs/ROADMAP.md`. `ProjectDescriptor` and `LoadProjectDescriptor` remain runtime-owned inside `IProjectSession`/`ProjectSession`, while Editor-only `ProjectManager` ([ProjectManager.h](Source/Editor/Project/ProjectManager.h)) owns authoring, templates, and `Config/Projects.json`.
  - Added `IWindow::OpenFolderDialog(defaultLocation, callback)` implemented via `SDL_ShowOpenFolderDialog` in `Platform_SDL` ([Window.cpp](Addons/Modules/Platform/Platform_SDL/Source/Window.cpp)) and wired `EditorContext::browseFolderDialogFn` in `EditorLayer`.
  - Excluded `VFS::GetTemplatesRoot()` paths from `ProjectManager::RecordProjectOpened`, `GetAllTrackedProjects`, and `GetRecentProjects` so starter templates never get tracked or opened as projects, and added `ProjectManager::RemoveTrackedProject` for list cleanup.
  - Polished [ProjectModal.cpp](Source/Editor/Project/ProjectModal.cpp): removed duplicate custom `DrawTitleBar` (startup fills OS `"Rvelent Editor"` window cleanly; popup modal uses native single-close-button title bar), fixed table-aligned header search, moved `New Project` template settings into a clean bottom creation bar (`Location` + inline folder `Browse...`, `Project Name`, single `Creates:` preview), clearly badged `TEMPLATE` cards (never opened as projects), and added `Remove` / right-click removal in project lists.
- **Verified:**
  - `cmake --preset windows-x64` and `cmake --build --preset windows-x64-debug --target Platform_SDL Scene_EnTT Render_Diligent RvelentRuntime RvelentEditor RvelentGame RvelentProgram -j` succeeded with zero errors.
  - `RvelentProgram.exe --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 3` exited `0` and verified Jolt physics drop/raycast + reverse shutdown.
  - `RvelentGame.exe --stack Stack_3DGame --project "Templates/ShowcaseProject/ShowcaseProject.rproj"` and `RvelentEditor.exe` (both no-args Project Browser and `--project "Templates/ShowcaseProject/ShowcaseProject.rproj"`) ran 2s and exited `0` via `WM_CLOSE`.
  - `cmake --install build --config Debug --prefix Bin/SDK` updated `Bin/SDK/include/Source/Interfaces/Framework/IProjectSession.h` and `ProjectSession.h`.
- **Open / Next:** Proceed to Dynamic Component Reflection + `Gameplay_Core` `.rframework` plan next.

## 2026-12-17 — External `Documents/Rvelent Projects` Root & Editor/Runtime Project Split (`feat/gameplay-stack`)
- **Changed:** Added `OSProcess::GetUserDocumentsDir()` (Windows `SHGetKnownFolderPath(FOLDERID_Documents)` with `%USERPROFILE%/Documents` fallback; `XDG_DOCUMENTS_DIR`/`$HOME/Documents` on POSIX) and pointed `VFS::GetProjectsRoot()` at `<UserDocuments>/Rvelent Projects` instead of `<EngineRepo>/Projects/` (`RvelentKernel` links `shell32` + `ole32` privately on Windows). Slimmed runtime `ProjectManager` to `InspectProjectFile`, `LoadProject`, `ClearActiveProject`, `HasActiveProject`, `GetActiveProject`, `GetActiveProjectMutable`. Moved project authoring (`SaveProject`, `SaveActiveProject`, `CreateProjectFromTemplate`, `DiscoverTemplates`) and the tracked/recent registry (`Config/Projects.json`, gitignored) into Editor-only `EditorProjectManager`. Added `EditorPreferences::maxRecentProjects` (default `10`, range `1..50`, Settings -> Preferences -> Workflow with Undo/Reset). `ProjectModals` now exposes **Recent**, **All Projects**, and **New Project** (editable Location defaulting to `<UserDocuments>/Rvelent Projects`) tabs; `File -> New Project...` opens the New Project tab. Any project opened via CLI, Browse, Recent, or New Project is recorded in both tracked and MRU recent lists.
- **Verified:** `cmake --preset windows-x64`; Debug build of `RvelentKernel`, `RvelentRuntime`, `RvelentEditor`, `RvelentGame`, and `RvelentProgram` succeeded. `RvelentProgram --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 3` exited `0` with empty stderr and left `<EngineRepo>/Projects/` untouched. 4-second smoke runs of `RvelentEditor` (no args and `--project`) and `RvelentGame --stack Stack_3DGame --project` ran with empty stderr; `Config/Projects.json` recorded `ShowcaseProject` and is ignored by git. `dumpbin /EXPORTS Bin/Debug/RvelentRuntime.dll` confirmed `CreateProjectFromTemplate`/`DiscoverTemplates`/`DiscoverLocalProjects`/`SaveActiveProject` are no longer exported; `RvelentKernel.dll` exports `OSProcess::GetUserDocumentsDir`. `cmake --install build --config Debug --prefix Bin/SDK` refreshed SDK headers.
- **Open / Next:** Interactive Editor validation of the Recent/All Projects/New Project tabs and `maxRecentProjects` cap; keep external project tooling anchored on `<UserDocuments>/Rvelent Projects`.

## 2026-12-16 — Per-Add-on Settings & ECS Physics Components (`feat/gameplay-stack`)
- **Changed:** Added kernel-owned `AddonSettingsRegistry` JSON settings service with project/engine config routing, dynamic `SettingsPanel` sections for Modules/Frameworks/Plugins/Extensions, and live settings for `Physics_Jolt`, `Sample_GameFramework`, and `Sample_SceneStats`. Added `RigidBodyComponentData`/`ColliderComponentData`, EnTT components, serializer support, Details Panel authoring, fixed-step Jolt body create/sync/destroy hooks, and PIE reset cleanup in `Scene_EnTT` with no Jolt DLL link dependency.
- **Verified:** `cmake --preset windows-x64` completed once; Debug targets `RvelentKernel`, `RvelentRuntime`, `Physics_Jolt`, `Scene_EnTT`, `Sample_GameFramework`, `Sample_SceneStats`, `RvelentProgram`, `RvelentGame`, and `RvelentEditor` built successfully (existing C4834 warnings remain in EnTT component emplace calls). `RvelentProgram --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 5` exited `0` with empty stderr and verified Jolt Z-drop/raycast, cross-DLL parity, entity count, and clean reverse shutdown. 3-second `RvelentGame` and `RvelentEditor` smoke starts completed cleanly. `cmake --install build --config Debug --prefix Bin/SDK` completed.
- **Open / Next:** Complete transient ECS rigidbody/collider runtime drop/PIE body reset probe in a temporary level, add serialized shape-scale edge handling and settings Undo snapshots for add-on field edits, then proceed to shadow/textured PBR and runtime HUD gates.

## 2026-12-16 — Fixed-Step Simulation & Jolt Physics Module (`feat/gameplay-stack`)
- **Changed:** Added configurable `BootSpec` fixed tick rate/clamped accumulator/capped fixed steps/render alpha and `Scene_EnTT` runtime previous-transform interpolation. Added Jolt v5.2.0 `Physics_Jolt` module with header-free `IPhysicsWorld`, Z-Up gravity, fixed-step stepping, rigid body/sensor/raycast APIs, contact event draining, and optional Diligent debug wireframes. Wired 3D/headless stacks, built-ins, SDK target, and transient `Sample_GameFramework` Z-drop/raycast probe.
- **Verified:** Reconfigured once with `cmake --preset windows-x64`; built Debug `RvelentKernel`, `RvelentRuntime`, `Physics_Jolt`, `Scene_EnTT`, `Sample_GameFramework`, `RvelentProgram`, `RvelentGame`, and `RvelentEditor`. `RvelentProgram --stack Stack_HeadlessSim --simulate-steps 5` exited `0` with empty stderr and logged the successful Z-drop/raycast probe. 3-second `RvelentGame --stack Stack_3DGame` and `RvelentEditor` smoke runs logged clean `Physics_Jolt` initialization and empty stderr. `cmake --install build --config Debug --prefix Bin/SDK` completed.
- **Open / Next:** ECS rigidbody/collider authoring, generic add-on settings UI, `<UserDocuments>/Rvelent/` project workflow, and PIE gameplay input separation remain for subsequent gameplay-stack gates.

## 2026-12-16 — `feat/modular-kernel` Pre-PR Roadmap Alignment (`feat/modular-kernel`)
- **Changed:**
  - Updated `docs/ROADMAP.md` to include `Rvelent::Audio_SDL` in SDK distribution, align Physics/Animation/Navigation tracks with the concrete 3D Stack `.rmodule` architecture, and outline the upcoming `feat/gameplay-stack` gates (`<UserDocuments>/Rvelent/` external projects, fixed-step simulation + transform interpolation, `Physics_Jolt`, PIE gameplay input, `UI_Tether` HUD, and textured PBR/shadows).
- **Verified:** Docs-only alignment; zero C++ or CMake files modified after Stage 4 verification (`6d72dda`).
- **Open / Next:** Merge `feat/modular-kernel` into `main`, then branch `feat/gameplay-stack` for Gate 1.

## 2026-12-16 — SDL3 Audio Module, Spatial Playback & SDK Export (`feat/modular-kernel`)
- **Changed:**
  - Added the categorized `Audio_SDL` engine module with public header-only `IAudioService` (`AudioVoiceId`, `AudioPlayParams`, device/voice controls, master volume, listener sync, active voice count) and no SDL3 headers in `Public/Audio_SDL/`.
  - Added `SDLAudioSystem` using SDL3 audio subsystem initialization, default playback device discovery, `SDL_AudioStream` conversion/binding, WAV loading through `VFS::Resolve`, procedural sine-tone synthesis, voice gain/stop controls, Z-Up camera listener sync, distance attenuation, master/voice volume, and silent fallback for headless or missing playback devices.
  - Added `SDLAudioModule` external `IAudioService` registration, `UpdateStage::Update` listener/voice maintenance scheduling, unschedule-before-shutdown cleanup, and dynamic-module export. `Sample_GameFramework` now optionally resolves/logs `IAudioService` without linking `Audio_SDL.dll`.
  - Added `Audio_SDL` to `Stack_3DGame`, `EngineConfig.activeModules`, static built-in module registration, `STATIC_MODULE_NAMES`, SDK install targets/public headers, and conditional `Rvelent::Audio_SDL` imported target.
  - Updated `Platform_SDL` SDL initialization/destruction to subsystem-scoped video/event/gamepad calls, preserving `Audio_SDL` across reverse-shutdown ordering.
- **Verified:**
  - `cmake --preset windows-x64` configured successfully; affected Debug targets `Audio_SDL`, `Sample_GameFramework`, `RvelentProgram`, `RvelentGame`, and `RvelentEditor` built successfully.
  - `RvelentProgram.exe --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 3` exited `0` with empty stderr and did not load/log `Audio_SDL`.
  - `RvelentGame.exe --stack Stack_3DGame --project "Templates/ShowcaseProject/ShowcaseProject.rproj"` ran 3s alone with the SDL3 playback endpoint ready, `IWorldService`/audio stack initialized, and empty stderr.
  - `RvelentEditor.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj"` ran 3s with `[Audio_SDL] Playback device ready (48000 Hz, 2 channels)`, `[Sample_GameFramework] IAudioService resolved (deviceReady=true)`, `11 modules`, and empty stderr.
  - `cmake --install build --config Debug --prefix Bin/SDK` installed `Audio_SDL.dll/.lib` and `Audio_SDL/AudioService.h`; `Samples/ExternalPlugin` rebuilt successfully against `Bin/SDK`.
- **Open / Next:**
  - Spatial audio currently provides Z-Up listener sync and smooth distance attenuation; channel-specific stereo panning, reverb, mixer buses, and audio asset management remain follow-up work.

## 2026-12-16 — Render_Diligent Public SDK, Debug-Line Pass & PBR Multi-Light (`feat/modular-kernel`)
- **Changed:**
  - Added the `Render_Diligent` public SDK boundary under `Public/Render_Diligent/`: `RenderDiligentService.h` exposes header-only `IRenderDiligentService` (`DrawLine`, `DrawBox`, `DrawWireSphere`, `RegisterCustomPass` / `UnregisterCustomPass`, `GetLastFrameStats`) plus `RenderFrameStats`, using only STL + glm + `Kernel/InterfaceId.h` (no Diligent headers). `RenderDiligentNative.h` forward-declares Diligent RHI types and provides `GetDiligentNativeHandles(const IRenderer&)` guarded by `GetBackendName() == "DiligentEngine"`, keeping `DiligentCore` private to the module.
  - `DiligentRenderer` now implements `IRenderer` + `IRenderDiligentService`; `DiligentRenderModule` registers the renderer as an external `IRenderDiligentService` on startup and unregisters it before renderer shutdown. The service is optional and only present when `Render_Diligent` is active.
  - Added a batched 3D debug-line viewport pass in `DiligentRenderer`: dynamic `PRIMITIVE_TOPOLOGY_LINE_LIST` PSO (`RGBA8_UNORM` / `D32_FLOAT`, depth test `LESS_EQUAL`, depth write off, alpha blend), grow-on-demand dynamic vertex buffer, queued line rendering into the offscreen viewport, registered custom-pass execution before present, per-frame stats reset (`meshCount`, `triangleCount`, `debugLineCount`), and clear-on-shutdown cleanup.
  - Upgraded the mesh shader to a PBR metallic-roughness path (`MeshConstants` with `worldViewProj`, `world`, `cameraPos`, `baseColor`, `materialParams{metallic,roughness,unlit,lightCount}`, and up to 4 packed `GpuLight` entries). Lighting uses GGX + Schlick-Smith Cook-Torrance, Z-Up hemisphere ambient, smooth-windowed inverse-square point/spot attenuation, a soft spot cone, and a fallback directional light when no scene lights are present; `unlit` meshes keep the flat-color path.
  - Extended scene/render data for PBR and multi-light: `MeshComponentData`/`MeshComponent`/`RenderMeshItem` carry `metallic`/`roughness` defaults, `LightComponentData`/`LightComponent` carry `range`, and `RenderLightData` carries world `position` + `range`; `EnTTWorldService` maps them and `SceneSerializer` reads/writes them with defaults for existing `.rlevel` files.
  - `DetailsPanel` now exposes Mesh **Metallic** (`0..1`) and **Roughness** (`0.04..1`) and conditional Light **Range** for Point/Spot lights, using labels-before-controls and per-property Reset/Undo hooks consistent with existing editor widgets.
  - `Sample_GameFramework` now schedules an optional `UpdateStage::Update` debug-marker hook that resolves `IRenderDiligentService` + `IWorldService` via `TryGet` (no link dependency on `Render_Diligent`); it draws cyan wire boxes at mesh-entity origins (camera fallback) when the service exists and no-ops/headless-safe otherwise, unscheduling on shutdown.
  - SDK install/export now includes `Render_Diligent`: `CMakeLists.txt` installs `Render_Diligent` lib/dll and `Public/` headers to `include/Addons/Render_Diligent` (`COMPONENT RvelentSDK`), and `RvelentConfig.cmake.in` defines conditional imported target `Rvelent::Render_Diligent` (includes, `RVELENT_RENDERER_DILIGENT=1`, links `Rvelent::SDK;Rvelent::glm`).
  - Fixed a Diligent HLSL warning in the sky shader by clamping `pow` inputs (`max(up, 0.0)` / `max(-up, 0.0)`).
- **Verified:**
  - `cmake --preset windows-x64` reconfigured cleanly; built Debug `Render_Diligent`, `Scene_EnTT`, `Sample_GameFramework`, `Sample_Profiler`, `Sample_Telemetry`, `Sample_SceneStats`, `RvelentProgram`, `RvelentGame`, and `RvelentEditor` sequentially (`exit code 0`; only pre-existing C4834 warnings in `EnTTWorldService.cpp`).
  - `.\Bin\Debug\RvelentProgram.exe --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 3` exited `0` with empty stderr; `Render_Diligent` did not load, `Sample_GameFramework` + `Scene_EnTT` parity ran, `entities=6`, and modules unloaded in reverse order.
  - `.\Bin\Debug\RvelentGame.exe --stack Stack_3DGame --project "Templates/ShowcaseProject/ShowcaseProject.rproj"` (3s smoke) stayed alive, empty stderr; logs included `3D debug line pass ready (line-list PSO)`, `[Render_Diligent] IRenderDiligentService registered (debug lines, custom viewport passes)`, `Rvelent Kernel initialized (7 modules, renderer 'DiligentEngine')`, and `[Sample_GameFramework] IRenderDiligentService resolved; debug markers active`; no PSO/shader compile errors.
  - `.\Bin\Debug\RvelentEditor.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj"` (3s smoke) stayed alive, empty stderr; debug-line PSO ready + service registered, 10 modules initialized.
  - Default headless run (`RvelentProgram.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 5`) exited `0` with empty stderr; telemetry fallback and reverse unload unchanged.
  - Temporary `Projects/PbrVerifyTmp` project (directional + 2 point lights, metallic/roughness values; removed afterwards): game loaded the level and ran 3s alive with empty stderr and debug markers active.
  - `cmake --install build --config Debug --prefix Bin/SDK` installed `Render_Diligent.lib`/`.dll` and headers to `Bin/SDK/include/Addons/Render_Diligent/Render_Diligent/*.h`; a temp CMake consumer probe linking `Rvelent::Render_Diligent` and including both public headers compiled cleanly; `Samples/ExternalPlugin` rebuilt against `Bin/SDK` into `Samples/ExternalPlugin/build/Debug/ExternalSample.dll` (`exit code 0`).
  - Static shipping verification (temp `build/shipping-verify`, `-DRVELENT_SHIPPING=ON -DRVELENT_SHARED_RUNTIME=OFF -DRVELENT_BUILD_EDITOR=OFF`, Release `RvelentProgram`): built and ran `ShowcaseProject.rproj --simulate-steps 3` with exit `0`, empty stderr, 7 static modules, debug-line pass + service registered, debug markers active, and clean reverse shutdown; temp build dir removed, `cmake --preset windows-x64` restored, Debug `RvelentProgram` rebuilt.
- **Open / Next:**
  - Debug-line/custom-pass hooks are currently exercised by `Sample_GameFramework` markers and the service API; editor gizmo/selection overlays and material asset authoring still need dedicated tools.
  - PBR is a direct-lighting approximation (no shadows, IBL, normal maps, or material assets yet); light count is capped at 4 per draw.

## 2026-12-16 — Strict Cross-Kind Add-on DAG, Stack Profiles & Versioned SDK (`feat/modular-kernel`)
- **Changed:**
  - `AddonRegistry::DiscoverAndLoadEngineAddons` now gathers `Frameworks`, `Plugins`, and `Extensions` into one manifest batch and runs a single topological sort, so dependencies across add-on kinds resolve deterministically while project add-ons keep their per-folder passes.
  - Replaced the silent cycle fallback in `AddonRegistry::LoadManifestList`: unplaceable manifests are no longer loaded; each logs `RV_CORE_ERROR("Circular add-on dependency detected involving '...'")` and is recorded as `AddonStatus::MissingDependency` (`"Circular add-on dependency detected"`).
  - `AddonRegistry::StartupAll` now topologically starts deferred dynamic modules, validating `requiresModules` and `requiresInterfaces` against active static modules, already-started dynamic modules, and service providers; missing dependencies or cycles return `std::unexpected(Error{...})`, and every started dynamic module is appended to the unified startup stack in actual start order for reverse shutdown.
  - Added `BootSpec::stackProfile` + `BootSpec::allowedAddons`, `BootProfileIO::ApplyStackProfile`, and `AddonRegistry::SetStackAllowlist` / `IsExcludedByStack`: engine-origin discovered add-ons outside an active stack allowlist are recorded as `AddonStatus::Disabled` (`"Excluded by active stack profile"`), while `.rinterface` contracts and project-local plugins are never stack-filtered. `RvelentEngine::Initialize` resolves stack names under `Config/Stacks/<name>.json` via `VFS::GetEngineRoot()` and applies them before discovery; empty `allowedAddons` preserves unfiltered dev discovery.
  - Added curated stacks `Config/Stacks/Stack_3DGame.json` and `Config/Stacks/Stack_HeadlessSim.json`, and wired `--stack <name-or-path>` into `RvelentProgram` and `RvelentGame`.
  - Added the `RvelentSDK` install component (`cmake --install <build> --config <Config> --prefix <prefix>`): installed kernel/runtime/`Scene_EnTT` shared libraries, compiled `spdlog`/`glm` libraries renamed to `spdlog.lib`/`glm.lib`, SDK headers, and `RvelentConfig.cmake` + `RvelentConfigVersion.cmake` + `RvelentAddons.cmake`. The config enforces C++23 and the shared MSVC CRT, defines `Rvelent::Kernel`, `Rvelent::Runtime`, `Rvelent::SDK`, `Rvelent::Scene_EnTT`, `Rvelent::Sample_TelemetryBridge`, `Rvelent::spdlog`, `Rvelent::glm`, and `Rvelent::EnTT`, and maps uninstalled configurations to the first available one. `RvelentAddons.cmake` provides `rv_add_external_addon(NAME ... SOURCES ... [REQUIRES ...])` with `/MD`/`/MDd`, C++23, and Windows symbol export.
  - Added standalone out-of-tree reference sample `Samples/ExternalPlugin/` (`find_package(Rvelent CONFIG REQUIRED)`, `ExternalSample.rplugin`, `ExternalSample.dll`) that checks `Scene_EnTT` type-hash/storage parity and resolves optional `ITelemetrySink`; added `Samples/*/build/` and `Samples/*/Bin/` to `.gitignore`. Normal preset builds still emit to `Bin/` unchanged; install rules are skipped for shipping builds.
- **Verified:**
  - `cmake --preset windows-x64` configured cleanly; built `RvelentProgram`, `RvelentGame`, `RvelentEditor`, `Scene_EnTT`, `Sample_GameFramework`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` in `Debug` (`exit code 0`).
  - `.\Bin\Debug\RvelentProgram.exe --stack Stack_HeadlessSim --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 3` logged `Active stack profile 'Stack_HeadlessSim' (4 allowed, 2 required add-ons)`, started only `Scene_EnTT`, `Threading_Default`, `Assets_glTF`, and `Sample_GameFramework` (4 modules; `Sample_TelemetryBridge` remained active), verified cross-DLL EnTT parity, reported `entities=6`, unloaded in reverse order (`Sample_GameFramework` -> `Threading_Default` -> `Scene_EnTT` -> `Assets_glTF`), and exited `0` with empty stderr.
  - Default dev headless run (`--simulate-steps 5`) still logged `Sample_TelemetryBridge` active, parity verified, `Sample_Telemetry` fallback, `entities=6`, reverse unload order, exit `0`, empty stderr.
  - `cmake --install build --config Debug --prefix Bin/SDK` populated `Bin/SDK/{bin/Debug, lib/Debug, include, lib/cmake/Rvelent}`; standalone `Samples/ExternalPlugin` configured and built with `-DCMAKE_PREFIX_PATH=".../Bin/SDK"` into `Samples/ExternalPlugin/build/Debug/ExternalSample.dll` (`exit code 0`).
  - Temporary project `Projects/SdkVerifyTmp/` (removed afterwards): without trust, host logged `Blocked untrusted binary add-on 'ExternalSample'`; with temporary `Config/TrustedAddons.json` trust entry (removed afterwards), host logged `Loaded & started dynamic add-on 'ExternalSample' (ExternalSample.dll)`, `[ExternalSample] SDK plugin loaded; Scene_EnTT type parity verified; local log fallback`, and `Unloaded dynamic add-on 'ExternalSample'` first in reverse shutdown; exit `0`, empty stderr.
  - Temporary cyclic-plugin project `Projects/CycleVerifyTmp/` (`CycleA` <-> `CycleB`, removed afterwards): host logged `Circular add-on dependency detected involving 'CycleA'` and `... 'CycleB'`, neither loaded, exit `0`, empty stderr.
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe --stack Stack_3DGame` for 3s each: both stayed running with empty stderr; game logged `Active stack profile 'Stack_3DGame' (7 allowed, 4 required add-ons)`, cross-DLL parity verified, and `Rvelent Kernel initialized (7 modules, renderer 'DiligentEngine')`.
  - Static shipping verification (`-DRVELENT_SHIPPING=ON -DRVELENT_SHARED_RUNTIME=OFF -DRVELENT_BUILD_EDITOR=OFF` in temporary `build/shipping-verify`, removed afterwards): built `RvelentProgram` in `Release` and ran with `ShowcaseProject.rproj --simulate-steps 3`; 7 statically compiled modules started (`Threading_Default`, `Platform_SDL`, `Assets_glTF`, `Render_Diligent`, `UI_Tether`, `Scene_EnTT`, `Sample_GameFramework`), parity verified, `entities=6`, reverse shutdown, exit `0`, empty stderr. Restored `cmake --preset windows-x64` and rebuilt `RvelentProgram` Debug afterwards.
- **Open / Next:**
  - Stacks currently filter only manifest-discovered add-ons; static/shipping built-in factories still load by compiled registration.
  - `Bin/SDK/` and `Samples/ExternalPlugin/build/` remain as local gitignored outputs from verification; external add-ons remain subject to trust approval and ABI/SDK/toolchain handshake.

## 2026-12-16 — `Scene_EnTT` Module Promotion, 5-Kind Samples & Cross-DLL Foundation (`feat/modular-kernel`)
- **Changed:**
  - Promoted `Scene_EnTT` from `Addons/Frameworks/World/` to `Addons/Modules/ECS/Scene_EnTT/` as a `Scene_EnTT.rmodule` providing `IWorldService`, organized into `Public/Scene_EnTT/` and `Source/{Scene,Gameplay,Module}/`; removed the empty `ECS_EnTT` module and its factory/descriptor wiring.
  - Retired the speculative `Rvelent_Physics`, `Rvelent_Audio`, `Rvelent_Animation`, and `Rvelent_Navigation` `.rinterface` stubs, plus the `IPhysicsSystem`/`IAudioSystem` default-category mapping and blanket `RV_INTERFACE_TARGETS` linkage into `RvelentRuntime`.
  - Kept one working add-on per kind: `Sample_TelemetryBridge` (`.rinterface`, `ITelemetrySink` with `TryGet<T>()` + local fallback), `Scene_EnTT` (`.rmodule`), `Sample_GameFramework` (`.rframework` linking `Scene_EnTT` directly), `Sample_Telemetry` (`.rplugin`), and `Sample_SceneStats` (`.rextension`).
  - Added `Public/Scene_EnTT/SceneEnTTParity.h` + `SceneEnTTParity.cpp` to export EnTT type-hash values from `Scene_EnTT.dll`; `Sample_GameFramework` now verifies EnTT type hashes, transient `Scene` storage parity, and `IWorldService` entity round-trips at startup.
  - Added the SDK/toolchain binary handshake: `kModuleAbiVersion` bumped to `2`, new `kEngineSdkVersion` + constexpr `kToolchainFingerprint`, matching `ModuleBinaryExport`/`EditorExtensionBinaryExport` fields, and rejection with `AddonStatus::IncompatibleABI` in both `AddonRegistry::LoadManifestList` and `EditorLayer::BindLoadedEditorExtensions`.
  - Unified add-on shutdown into one chronological startup stack reversed at shutdown, so plugins/frameworks/extensions always shut down and unload before the modules they depend on; repo-source plugins and extensions are auto-trusted alongside modules/frameworks.
  - Locked the shared MSVC DLL CRT globally (`MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`), added recursive `Source/` + `Public/` add-on globs, `WINDOWS_EXPORT_ALL_SYMBOLS` on Windows dev add-ons, `source_group(TREE ...)`, and `Public/` include exposure for static builds; `Scene_EnTT` exports `ENTT_API_EXPORT`/`ENTT_API_IMPORT` + `ENTT_USE_ATOMIC`.
  - Fixed the `DiligentEditorBridge` fallback build by conditionalizing its `ImGuiImplDiligent` member on `RVELENT_HAS_EDITOR_BRIDGE`, which unblocked the editor-disabled shipping build.
  - Updated `CHANGELOG.md`, `AGENTS.md`, `README.md`, `CONTRIBUTING.md`, `docs/ARCHITECTURE.md`, and `docs/ROADMAP.md`.
- **Verified:**
  - Stale-reference audit across `Source/`, `Addons/`, `Config/`, and `Templates/` returned 0 matches for `ECS_EnTT`, the four retired interface stubs, and `Addons/Frameworks/World/Scene_EnTT`.
  - `cmake --preset windows-x64` configured cleanly; sequentially built `RvelentProgram`, `RvelentGame`, `RvelentEditor`, `Scene_EnTT`, `Sample_GameFramework`, `Threading_Default`, `Platform_SDL`, `Assets_glTF`, `Render_Diligent`, `UI_Tether`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` in `Debug` (`exit code 0`).
  - `.\Bin\Debug\RvelentProgram.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 5` logged `Sample_TelemetryBridge` active, `Scene_EnTT` registering `IWorldService`, `[Sample_GameFramework] Cross-DLL EnTT type parity verified`, the telemetry fallback, `entities=6`, and reverse unload order (`Sample_Telemetry` -> `Sample_GameFramework` -> `Sample_Profiler` -> `Threading_Default` -> `Scene_EnTT` -> `Assets_glTF`) with exit `0` and empty stderr.
  - `dumpbin /DEPENDENTS` confirmed `RvelentKernel.dll`, `RvelentRuntime.dll`, `RvelentGame.exe`, and `RvelentEditor.exe` import no `EnTT`, `SDL3.dll`, `Diligent`, or `Tether` DLLs; `Sample_GameFramework.dll` imports `Scene_EnTT.dll`, and `Scene_EnTT.dll` exports `RvelentExportModule` plus all three `SceneEnTT*ComponentTypeHash` symbols.
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe` for 3s each: both `RUNNING_CLEAN` with empty stderr.
  - Static shipping verification (`-DRVELENT_SHIPPING=ON -DRVELENT_SHARED_RUNTIME=OFF -DRVELENT_BUILD_EDITOR=OFF` in `build/shipping-verify`): built `RvelentProgram` + `RvelentGame` in `Release`, booted headless with 7 statically linked modules (including `Scene_EnTT` + `Sample_GameFramework`), logged the parity check and reverse shutdown, reported `entities=6`, exited `0`; the temporary build directory was removed afterwards.
- **Open / Next:**
  - All external dynamic add-ons built before this change must be rebuilt: `abiVersion: 2` plus the SDK/toolchain handshake will reject stale binaries as `AddonStatus::IncompatibleABI` by design.
  - Static shipping currently includes `Sample_GameFramework` for parity verification; future shipping configurations may want to swap it for a production gameplay framework.


## 2026-12-16 — Categorized Add-ons, `AddonKind::Interface` (`.rinterface`) & Contract Bridges (`feat/modular-kernel`)
- **Changed:**
  - Added `AddonKind::Interface` (`.rinterface`) and `AddonManifest::exportedHeaders` (`headers`/`exportedHeaders` manifest array plus `DiscoverInDirectory` extension handling that never derives a binary stem for contract packs).
  - Added `AddonRegistry::DiscoverAndLoadInterfaces` (engine `Addons/Interfaces/` and project `Interfaces/`), invoked before `DiscoverAndPrepareEngineModules` in `RvelentEngine::Initialize` so `.rinterface` contracts become `AddonStatus::Active` before modules, frameworks, plugins, and extensions validate `requiresAddons`.
  - Moved optional domain interfaces out of `Source/Interfaces/` into multi-file `.rinterface` packages: `Addons/Interfaces/Physics/Rvelent_Physics/`, `Addons/Interfaces/Audio/Rvelent_Audio/`, `Addons/Interfaces/Animation/Rvelent_Animation/`, and `Addons/Interfaces/Navigation/Rvelent_Navigation/`, each holding `<AddonName>.rinterface`, `<AddonName>.cmake`, and split `Include/<Category>/{<Domain>Types.h, I<Domain>System.h}`.
  - Removed optional `IPhysicsSystem` / `IAudioSystem` calls and includes from `SimulationSession::StepSimulation`; `SimulationSession` now only drives `IWorldService` (`Update` / `TickPlay`), leaving domain modules to schedule their own ticks through `UpdateScheduler`.
  - Re-homed all existing add-ons into `Addons/<KindPlural>/<Category>/<AddonName>/` (Rendering, Platform, Threading, ECS, Assets, UI, Profiling, World, Diagnostics, Scene) and updated internal `Addons/...` include paths and manifest categories.
  - Updated `CMakeLists.txt` to register `Addons/Interfaces/*.rinterface` packs as header-only `INTERFACE` targets propagated through `RvelentRuntime`, recursively discover add-ons by manifest extension (`.rmodule`, `.rframework`, `.rplugin`, `.rextension`), and locate static/shipping add-ons by manifest name (`rv_find_addon_dir`).
  - Added the **Interfaces** tab (now 5 tabs: Interfaces / Modules / Frameworks / Extensions / Plugins) in `AddonsPanel`, including `KindLabel`/`KindColor`, config-based enable toggling via `disabledAddons`, `"Interface Contract (Header Pack)"` binary row, and exported header listing.
  - Updated `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`, `AGENTS.md`, `README.md`, and `CONTRIBUTING.md` for the five add-on kinds, categorized layout, and native vs. `.rinterface` interface homes.
- **Verified:**
  - `cmake --preset windows-x64` configured cleanly; sequentially built `RvelentProgram`, `RvelentGame`, `RvelentEditor`, `ECS_EnTT`, `Scene_EnTT`, `Threading_Default`, `Platform_SDL`, `Assets_glTF`, `Render_Diligent`, `UI_Tether`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` in `Debug` (`exit code 0`).
  - Verified CMake recursive discovery resolves all categorized add-ons and `.rinterface` packs; syntax-checked the four `.rinterface` header sets with MSVC `/Zs`.
  - Stale-path audit (`Addons/(Modules|Frameworks|Plugins|Extensions)/<Name>/` includes and `Source/Runtime` domain interface includes) returned 0 matches.
  - `.\Bin\Debug\RvelentProgram.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 5` logged all four `.rinterface` contracts as active, dynamically loaded `ECS_EnTT.dll` and `Scene_EnTT.dll`, reported `entities=6`, and exited `0` with empty stderr.
  - `RvelentEditor.exe` and `RvelentGame.exe` (`--project "Templates/ShowcaseProject/ShowcaseProject.rproj"`) stayed running at 3s (`RUNNING_CLEAN`) with empty stderr.
  - `dumpbin /DEPENDENTS` confirmed `RvelentKernel.dll`, `RvelentRuntime.dll`, `RvelentProgram.exe`, `RvelentGame.exe`, and `RvelentEditor.exe` link no `EnTT`, `SDL3.dll`, `Diligent`, or `Tether` DLLs (`RvelentEditor.exe` links only `RvelentRuntime.dll`, `RvelentKernel.dll`, `imgui.dll`, and CRT/Win32).
- **Open / Next:**
  - Shipping/static builds (`RVELENT_SHIPPING=ON` / `RVELENT_SHARED_RUNTIME=OFF`) were not recompiled in this pass; re-run the static/shipping smoke check when touching CMake again.
  - Manual Editor check of the new **Interfaces** tab card layout remains for the user.

## 2026-12-15 — 4-Layer `Source/` Architecture, `Scene_EnTT` Framework Extraction & Detached Simulation (`feat/modular-kernel`)
- **Changed:**
  - Reorganized `Source/` into 4 architectural layers + headless runner (`Source/Kernel/`, `Source/Interfaces/`, `Source/Runtime/`, `Source/Editor/`, `Source/Program/`), eliminating the `Source/Runtime/Core/` vs `Source/Runtime/Engine/Core/` duplication and removing `Source/Game/`.
  - Purged all `EnTT`, `Scene`, and `GameManager` dependencies from `Source/` and `Render_Diligent`: replaced `EventBus` with pure standard C++, abstracted rendering inputs behind `RenderSceneView` (`IRenderer::RenderScene(const RenderSceneView&)`), moved `MeshGenerator` into `Addons/Modules/Render_Diligent/`, moved `Scene`, `Components`, `SceneSystem`, `SceneSerializer`, `GameManager`, `SceneControllerBase`, and `DefaultSceneController` into `Addons/Frameworks/Scene_EnTT/`, and backed `Addons/Modules/ECS_EnTT/` with a compiled `.rmodule` owning `EnTT`.
  - Added `IWorldService` (`Source/Interfaces/Framework/IWorldService.h`) and detached `ISimulationSession` / `SimulationSession` (`Source/Runtime/Simulation/`), porting `OutlinerPanel`, `DetailsPanel`, `ViewportPanel`, `ContentBrowserPanel`, `EditorLayer`, `IGizmo`, and `Sample_SceneStats` off concrete EnTT types.
  - Enabled non-`EditorOnly` `.rextension` loading and project/level/simulation CLI flags (`--project`, `--level`, `--simulate-steps`) in headless `RvelentProgram` (`IModuleHost::IsHeadlessBoot()`), and exposed **Frameworks** as a dedicated segment tab with `disabledAddons` config persistence in `AddonsPanel` and `SettingsPanel`.
- **Verified:**
  - Configured `windows-x64` (`cmake --preset windows-x64`) and sequentially built `RvelentProgram`, `RvelentGame`, `RvelentEditor`, `ECS_EnTT`, `Scene_EnTT`, `Threading_Default`, `Platform_SDL`, `Assets_glTF`, `Render_Diligent`, `UI_Tether`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` cleanly (`exit code 0`).
  - `dumpbin /DEPENDENTS` confirmed `RvelentKernel.dll`, `RvelentRuntime.dll`, `RvelentProgram.exe`, `RvelentGame.exe`, and `RvelentEditor.exe` have zero `EnTT`, `SDL3.dll`, `DiligentCore`, or `Tether` DLL dependencies (`RvelentEditor.exe` links only `RvelentRuntime.dll`, `RvelentKernel.dll`, `imgui.dll`, and CRT/Win32).
  - `.\Bin\Debug\RvelentProgram.exe --project "Templates/ShowcaseProject/ShowcaseProject.rproj" --simulate-steps 5` dynamically loaded `ECS_EnTT.dll` and `Scene_EnTT.dll`, stepped 5 headless ticks (`entities=6`), and shut down cleanly (`exit code 0`).
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe` (`--project Templates/ShowcaseProject/ShowcaseProject.rproj`): both `RUNNING_CLEAN` for 3s with zero stderr.

## 2026-12-15 — `AddonKind::Framework`, `ECS_EnTT` / `Scene_EnTT`, & Headless `RvelentProgram` (`feat/modular-kernel`)
- **Changed:**
  - Enabled `AddonKind::Framework` (`.rframework`) in `AddonManifest`, `AddonRegistry` (including `HasAddonId` validation across active manifest-only add-ons), `CMakeLists.txt` (`Addons/Frameworks`), and `AddonsPanel` (grouped under the **Engine** tab alongside Modules).
  - Added `Addons/Modules/ECS_EnTT/ECS_EnTT.rmodule` and `Addons/Frameworks/Scene_EnTT/Scene_EnTT.rframework` (`requiresAddons: ["ECS_EnTT"]`).
  - Added `RvelentProgram` (`Source/Program/main.cpp`) as a minimal headless Kernel host booting via `WorkspaceRole::Headless` without `IWindow` or `IRenderer`.
  - Updated `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`, and `AGENTS.md`.
- **Verified:**
  - Configured `windows-x64` and built `RvelentProgram`, `RvelentEditor`, and `RvelentGame` cleanly (`exit code 0`).
  - `RvelentProgram.exe` booted headless, ran a Kernel update tick, and exited cleanly with code `0`.
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe` (`--project Templates/ShowcaseProject/ShowcaseProject.rproj`): both `RUNNING_CLEAN` for 3s with zero stderr.

## 2026-12-15 — Decouple Editor UI from Direct SDL3 & DiligentCore (`feat/modular-kernel`)
- **Changed:**
  - Added `IEditorRenderBridge` (`Source/Runtime/Interfaces/Render/IEditorRenderBridge.h`) and `IWindow::GetDisplayScale()`, implemented in `DiligentEditorBridge` (`Addons/Modules/Render_Diligent/Source/DiligentEditorBridge.h/.cpp`) and `SDLWindow` (`Addons/Modules/Platform_SDL`).
  - Built shared `imgui.dll` when `RVELENT_BUILD_EDITOR` & `RVELENT_SHARED_RUNTIME` are on so `RvelentEditor` and `Render_Diligent` share one `ImGui` context without duplicate globals, while keeping `RvelentRuntime` and `RvelentGame` completely ImGui-free.
  - Removed all `#include <SDL3/...>`, `imgui_impl_sdl3.h`, and `DiligentCore` / `ImGuiImplDiligent.hpp` includes from `EditorLayer` and `ProjectModals`, and stripped `SDL3` / `Diligent` links from `RvelentEditor` in `CMakeLists.txt`.
- **Verified:**
  - Configured `windows-x64` and built `RvelentEditor`, `RvelentGame`, `Platform_SDL`, and `Render_Diligent` cleanly (`exit code 0`).
  - `dumpbin /DEPENDENTS Bin\Debug\RvelentEditor.exe` confirmed zero `SDL3.dll` or Diligent dependencies on `RvelentEditor.exe`.
  - Smoke-tested `RvelentEditor.exe --project Templates/ShowcaseProject/ShowcaseProject.rproj`: `RUNNING_CLEAN` for 3s with zero stderr.

## 2026-12-15 — Workspace `BootSpec` Profiles & `CrashGuard` Recovery (`feat/modular-kernel`)
- **Changed:**
  - Added `BootSpec`, `WorkspaceRole` (`Headless`, `App`, `Game`, `Editor`), and `BootProfileIO::LoadFromFile` (`Source/Runtime/Engine/Core/BootProfile.h/.cpp`) with `--profile` CLI support in `RvelentGame`.
  - Added `CrashGuard` (`Source/Runtime/Core/Diagnostics/CrashGuard.h/.cpp`) tracking `Logs/BootState.lock`, writing `Logs/CrashReport.log` on unhandled SEH/signals, and quarantining add-ons that crashed during the previous boot.
  - Updated `RvelentEngine::Initialize(const BootSpec&)`, `Run()`, and `RequestExit()` + `IWindow::RequestClose()` so headless roles boot and tick without `IWindow` or `IRenderer`.
- **Verified:**
  - Built `RvelentEditor`, `RvelentGame`, and `Platform_SDL` cleanly (`exit code 0`).
  - Verified `CrashGuard` quarantine recovery on `RvelentEditor.exe` with a simulated dirty `Logs/BootState.lock` (`Sample_Telemetry` quarantined cleanly, `RUNNING_CLEAN`, zero stderr).

## 2026-12-15 — Pure RvelentCore, Global ThirdParty Per-Addon CMake & Unified `Addons/` (`feat/modular-kernel`)
- **Changed:**
  - Added cross-platform `DynamicLibrary` and `OSProcess::LaunchDetached` in `Source/Runtime/Core/Platform/OSProcess.h/.cpp` and added flushed file logging (`Logs/Rvelent.log`) in `Log.cpp`, removing `SDL3` from `RvelentRuntime` and `AddonRegistry`.
  - Consolidated `Modules/`, `Plugins/`, and `Extensions/` into `Addons/{Modules,Plugins,Extensions}` (with `Addons/Frameworks/` placeholder) and updated `AddonRegistry` discovery roots.
  - Added per-addon `<AddonName>.cmake` entry points (`Platform_SDL.cmake`, `Render_Diligent.cmake`, `Assets_glTF.cmake`, `UI_Tether.cmake`) using `rv_use_thirdparty(...)` against the single root `ThirdParty/` directory, stripping `SDL3`, `DiligentCore`, `DiligentTools`, `Tether`, `tinygltf`, and `stb` from `RvelentRuntime` and `RvelentSDK`.
  - Kept `Threading_Default` as a default-enabled `.rmodule` rather than bloating `RvelentCore`.
- **Verified:**
  - Built `RvelentEditor`, `RvelentGame`, and all 8 Add-on DLLs cleanly (`exit code 0`).
  - `dumpbin /DEPENDENTS Bin\Debug\RvelentRuntime.dll` confirmed zero `SDL3.dll`, Diligent, or Tether dependencies on `RvelentRuntime.dll`.
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe` (`--project Templates/ShowcaseProject/ShowcaseProject.rproj`): both stayed `RUNNING_CLEAN` for 3s with zero stderr and wrote `Logs/Rvelent.log`.

## 2026-12-15 — Unified Add-on Model & Settings-Style Add-ons UI (`feat/modular-kernel`)
- **Changed:**
  - Refactored `PackageManifest` / `ModuleRegistry` / `PackagesPanel` into `AddonManifest`, `AddonRegistry`, `AddonTrustStore` (`Config/TrustedAddons.json` with legacy `TrustedPackages.json` read fallback), and `AddonsPanel`.
  - Added unified manifest fields across `.rmodule`, `.rplugin`, and `.rextension`: `author`, `category`, `tags`, `target` (target add-on validation for Extensions), `requiresAddons` (with `requiresModules` fallback), and `requiresRestart` (controlling whether toggling triggers the global restart prompt).
  - Topologically ordered discovered manifests in `AddonRegistry::LoadManifestList` so `provides` / `requiresInterfaces` / `requiresAddons` / `target` resolve deterministically regardless of directory traversal order, and included dynamic `m_SharedObjects` in `GetLoadedDescriptors()`.
  - Reworked `AddonsPanel` to mirror `SettingsPanel`: 3 top segments (`Engine`, `Extensions`, `Plugins`), search bar, 2-column category sidebar + sectioned cards (`EditorWidgets::BeginSection`), left enable/provider/trust toggle before monogram preview icon, wrapped descriptions + tag pills, right-aligned version & author, and an inline expandable technical drawer.
  - Enriched `Render_Diligent.rmodule`, `Sample_Profiler.rmodule`, `Sample_Telemetry.rplugin`, and `Sample_SceneStats.rextension` with `author`, `category`, `tags`, `requiresRestart`, and `target` metadata.
- **Verified:**
  - Built `RvelentEditor`, `RvelentGame`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` sequentially with the `windows-x64-debug` preset (`exit code 0`).
  - Smoke-tested `RvelentEditor.exe` and `RvelentGame.exe --project Templates/ShowcaseProject/ShowcaseProject.rproj`; both stayed running for 3 seconds with empty stderr. Trust approval and extension binding were not re-tested in this pass.

## 2026-12-15 — Add-ons Workspace Refresh
- **Changed:**
  - Reworked the Add-ons panel into a grouped sidebar, package list, and selected add-on details view with separate module/plugin/extension colors.
  - Moved version text below add-on titles and kept normal active state out of repeated status labels.
  - Added a global, non-scrollable restart notification with Cancel and Save & Restart actions. Restart-sensitive engine, trust, and plugin changes stay pending until Save & Restart; Cancel restores their startup/project baselines.
  - Kept engine-wide plugins distinct from project plugins and made an empty project `enabledPlugins` list disable all project-local plugins.
  - Renamed the engineering handoff log to `CHANGELOG.md`.
- **Verified:**
  - Built `RvelentEditor` and `RvelentGame` with the `windows-x64-debug` preset.
  - Smoke-tested both executables with `--project Templates/ShowcaseProject/ShowcaseProject.rproj`; both remained running and produced zero stderr output.

## 2026-12-14 — Centralized Source Package Discovery (`feat/modular-kernel`)
- **Changed:**
  - Moved core implementations from `Source/Plugins/*` into `Modules/<Id>/Source`, including SDL platform, threading, glTF assets, Diligent rendering, and Tether UI.
  - Removed the remaining direct `Source/Plugins` build/include dependency. `RvelentEngine` only registers static built-ins or loads packages through `IModule`/`ModuleRegistry`.
  - Added repository-source package trust derivation and source-`Source/` binary-stem derivation in package discovery.
  - Removed package-local CMake projects from `Modules/Sample_Profiler`, `Plugins/Sample_Telemetry`, and `Extensions/Sample_SceneStats`.
  - Updated the root CMake project to discover `Source/*.cpp` under `Modules/*`, `Plugins/*`, and `Extensions/*` and build them as shared targets centrally.
  - Clarified in README and architecture documentation that CMake is a repository build tool, not a runtime package dependency.
- **Verified:**
  - Static `RVELENT_SHARED_RUNTIME=OFF` build of `RvelentEditor` and `RvelentGame` succeeded after module sources moved.
  - Restored shared `RVELENT_SHARED_RUNTIME=ON` and rebuilt `RvelentEditor` and `RvelentGame`.
  - Reconfigured `windows-x64` and built `RvelentEditor`, `RvelentGame`, `Sample_Profiler`, `Sample_Telemetry`, and `Sample_SceneStats` successfully.
  - Smoke-tested `RvelentEditor.exe --project Templates/ShowcaseProject/ShowcaseProject.rproj` and `RvelentGame.exe --project Templates/ShowcaseProject/ShowcaseProject.rproj`; both remained running and produced zero stderr output.
- **Open / Next:**
  - Add package source discovery for recursive or custom source layouts if repository sample growth requires it; external package loading remains CMake-independent.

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
  - Ready for PR from `feat/modular-kernel` into `main`, then next domain tracks in [ROADMAP.md](docs/ROADMAP.md) (`IAudioSystem`, `IPhysicsSystem`, TaskFlow/EnkiTS `IJobSystem`).
