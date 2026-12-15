#include "Editor/Core/EditorLayer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <nlohmann/json.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_process.h>
#include <sstream>

#include <ImGui/interface/ImGuiImplDiligent.hpp>
#include <Graphics/GraphicsEngine/interface/DeviceContext.h>
#include <Graphics/GraphicsEngine/interface/RenderDevice.h>
#include <Graphics/GraphicsEngine/interface/SwapChain.h>

#include "Editor/Core/EditorTheme.h"
#include "Editor/Panels/AddonsPanel.h"
#include "Editor/Panels/ContentBrowserPanel.h"
#include "Editor/Panels/DetailsPanel.h"
#include "Editor/Panels/OutlinerPanel.h"
#include "Editor/Panels/OutputLogPanel.h"
#include "Editor/Panels/SettingsPanel.h"
#include "Editor/Panels/UndoHistoryPanel.h"
#include "Editor/Panels/ViewportPanel.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/Events/Events.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Project/Project.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Interfaces/Assets/IAssetImporter.h"
#include "Runtime/Interfaces/Platform/IInputSystem.h"
#include "Runtime/Interfaces/Platform/IWindow.h"
#include "Runtime/Interfaces/Render/IRenderer.h"
#include "Runtime/Interfaces/UI/IUISystem.h"

namespace Rvelent {

    EditorLayer::EditorLayer() : Layer("EditorLayer") {}

    EditorLayer::~EditorLayer() = default;

    Scene* EditorLayer::GetActiveScene() {
        return m_Context.engine ? &m_Context.engine->GetActiveScene() : nullptr;
    }

    void EditorLayer::RegisterPanel(Scope<IEditorPanel> panel) {
        if (panel) {
            m_Panels.push_back(std::move(panel));
        }
    }

    void EditorLayer::RegisterSpawnItem(EditorSpawnItem item) {
        m_Context.extensionSpawnItems.push_back(std::move(item));
    }

    void EditorLayer::RegisterMenuAction(std::string_view menuName, std::string_view itemLabel, std::function<void()> callback) {
        m_ExtensionMenus.push_back(CustomMenuAction{
            .menuName = std::string(menuName),
            .itemLabel = std::string(itemLabel),
            .callback = std::move(callback)
        });
    }

    void EditorLayer::BindLoadedEditorExtensions() {
        if (!m_Context.engine) {
            return;
        }
        const auto loaded = m_Context.engine->GetAddons().GetLoadedSharedObjects();
        for (const auto& info : loaded) {
            if (!info.handle || info.kind != AddonKind::Extension) {
                continue;
            }
            const bool alreadyBound = std::any_of(m_BoundExtensions.begin(), m_BoundExtensions.end(),
                [&](const BoundEditorExtension& b) { return b.moduleId == info.addonId; });
            if (alreadyBound) {
                continue;
            }

            using ExportExtFn = const EditorExtensionBinaryExport* (*)();
            auto fn = reinterpret_cast<ExportExtFn>(SDL_LoadFunction(info.handle, "RvelentExportEditorExtension"));
            if (!fn) {
                continue;
            }
            const EditorExtensionBinaryExport* exp = fn();
            if (!exp || exp->magic != kModuleMagic || exp->abiVersion != kModuleAbiVersion ||
                exp->isDebugBuild != kModuleIsDebugBuild || !exp->createExtensionFn || !exp->destroyExtensionFn) {
                RV_ERROR("Editor extension '{}' ABI/build mismatch during IEditorExtension binding", info.addonId);
                continue;
            }

            IEditorExtension* ext = exp->createExtensionFn();
            if (!ext) {
                continue;
            }
            ext->OnRegister(*this);
            m_BoundExtensions.push_back(BoundEditorExtension{
                .moduleId = info.addonId,
                .instance = ext,
                .destroyFn = exp->destroyExtensionFn
            });
            RV_INFO("Bound editor extension '{}' ({}) to IEditorHost", ext->GetName(), info.addonId);
        }
    }

    void EditorLayer::UnbindLoadedEditorExtensions() {
        while (!m_BoundExtensions.empty()) {
            auto bound = m_BoundExtensions.back();
            m_BoundExtensions.pop_back();
            if (bound.instance) {
                bound.instance->OnUnregister();
                if (bound.destroyFn) {
                    bound.destroyFn(bound.instance);
                }
            }
        }
    }

    void EditorLayer::OnAttach(RvelentEngine& engine) {
        m_Context.engine = &engine;
        SettingsPanel::LoadAllConfigs(m_Context);
        m_EngineConfigBeforeRestart = m_Context.engineConfig;
        m_TrustedAddonsBeforeRestart = engine.GetAddons().GetTrustStore().GetTrustedIds();

        m_Context.openProjectFn = [this](const std::filesystem::path& p) { OpenProjectAndLoadStartup(p); };
        m_Context.openLevelFn = [this](const std::filesystem::path& p) { OpenLevel(p); };
        m_Context.createLevelFn = [this](const std::string& n, LevelTemplateKind k, const std::filesystem::path& d) { CreateNewLevelAsset(n, k, d); };
        m_Context.createFolderFn = [this](const std::string& n) { CreateNewFolder(n); };
        m_Context.saveLevelFn = [this]() { SaveCurrentLevel(); };
        m_Context.syncPIEFn = [this](bool wantPlay) { SyncPlayInEditorState(wantPlay); };
        m_Context.openSettingsFn = [this]() {
            if (m_SettingsPanel) {
                m_SettingsPanel->SetOpen(true);
                m_FocusSettingsTabOnce = true;
            }
        };
        m_Context.openAddonsFn = [this]() {
            if (m_AddonsPanel) {
                m_AddonsPanel->SetOpen(true);
                m_FocusAddonsOnce = true;
            }
        };
        m_Context.saveAndRestartFn = [this]() {
            if (!m_Context.engine) {
                return;
            }
            SettingsPanel::SavePreferences(m_Context);
            SettingsPanel::SaveEngineConfig(m_Context);
            m_Context.engine->GetAddons().GetTrustStore().Save();
            if (ProjectManager::HasActiveProject()) {
                if (auto saveRes = ProjectManager::SaveActiveProject(); !saveRes) {
                    RV_ERROR("Failed to save active project before restart: {}", saveRes.error().message);
                }
            }
            if (!m_Context.currentLevelPath.empty()) {
                SaveCurrentLevel();
            }

            std::filesystem::path exePath = m_Context.engine->GetExecutablePath();
            if (exePath.empty()) {
                exePath = VFS::GetEngineRoot() / "Bin" / "Debug" / "RvelentEditor.exe";
            }
            const std::string exeStr = exePath.string();
            std::string projStr;
            std::vector<const char*> args{exeStr.c_str()};
            if (ProjectManager::HasActiveProject() && !ProjectManager::GetActiveProject().projectFilePath.empty()) {
                projStr = ProjectManager::GetActiveProject().projectFilePath.string();
                args.push_back("--project");
                args.push_back(projStr.c_str());
            }
            args.push_back(nullptr);

            if (SDL_Process* proc = SDL_CreateProcess(args.data(), false)) {
                SDL_DestroyProcess(proc);
                m_Context.restartRequired = false;
                SDL_Event quitEvent{};
                quitEvent.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quitEvent);
            } else {
                RV_ERROR("Failed to restart Rvelent Editor: {}", SDL_GetError());
            }
        };
        m_Context.cancelRestartFn = [this]() {
            m_Context.engineConfig = m_EngineConfigBeforeRestart;
            if (ProjectManager::HasActiveProject()) {
                ProjectManager::GetActiveProjectMutable().enabledPlugins = m_ProjectPluginsBeforeRestart;
            }
            auto& trust = m_Context.engine->GetAddons().GetTrustStore();
            const auto currentTrusted = trust.GetTrustedIds();
            for (const auto& id : currentTrusted) {
                trust.SetTrusted(id, false);
            }
            for (const auto& id : m_TrustedAddonsBeforeRestart) {
                trust.SetTrusted(id, true);
            }
            m_Context.restartRequired = false;
        };
        m_Context.importAssetDialogFn = [this](const std::filesystem::path& targetDir, std::function<void(const std::filesystem::path&)> onImported) {
            if (!m_Context.engine) {
                return;
            }
            const std::filesystem::path destDir = (!targetDir.empty() && std::filesystem::exists(targetDir))
                ? targetDir
                : VFS::GetContentRoot();

            std::vector<FileDialogFilter> filters{
                {"3D Models (glTF / GLB / OBJ)", "gltf;glb;obj"},
                {"Images & Shaders", "png;jpg;jpeg;tga;hlsl;glsl"},
                {"All Files", "*"}
            };

            m_Context.engine->GetWindow().OpenFileDialog(filters, VFS::GetEngineRoot(), true,
                [this, destDir, onImported = std::move(onImported)](const std::vector<std::filesystem::path>& selectedFiles) {
                    if (selectedFiles.empty()) {
                        return;
                    }
                    auto* importer = m_Context.engine ? m_Context.engine->GetServices().TryGet<IAssetImporter>() : nullptr;
                    std::error_code ec;
                    std::filesystem::create_directories(destDir, ec);

                    auto safeCopy = [](const std::filesystem::path& srcPath, const std::filesystem::path& dstPath) -> bool {
                        std::error_code copyEc;
                        const auto canonSrc = std::filesystem::weakly_canonical(srcPath, copyEc);
                        const auto canonDst = std::filesystem::weakly_canonical(dstPath, copyEc);
                        if (!canonSrc.empty() && canonSrc == canonDst) {
                            return true; // Already inside target directory
                        }
                        std::filesystem::copy_file(srcPath, dstPath, std::filesystem::copy_options::overwrite_existing, copyEc);
                        if (copyEc) {
                            RV_ERROR("Failed to copy '{}' -> '{}': {}", srcPath.string(), dstPath.string(), copyEc.message());
                            return false;
                        }
                        return true;
                    };

                    for (const auto& src : selectedFiles) {
                        if (!std::filesystem::exists(src, ec)) {
                            continue;
                        }
                        const auto dst = destDir / src.filename();
                        if (!safeCopy(src, dst)) {
                            continue;
                        }

                        // Copy companion .bin buffer files referenced by external ASCII .gltf files
                        std::string lowerExt = src.extension().string();
                        std::transform(lowerExt.begin(), lowerExt.end(), lowerExt.begin(), [](unsigned char c) {
                            return static_cast<char>(std::tolower(c));
                        });
                        if (lowerExt == ".gltf") {
                            if (std::ifstream gltfIn(src, std::ios::binary); gltfIn) {
                                try {
                                    std::ostringstream ss;
                                    ss << gltfIn.rdbuf();
                                    const auto j = nlohmann::json::parse(ss.str());
                                    if (j.contains("buffers") && j["buffers"].is_array()) {
                                        for (const auto& b : j["buffers"]) {
                                            const std::string uri = b.value("uri", "");
                                            if (!uri.empty() && uri.find("data:") != 0) {
                                                const auto relUri = std::filesystem::path(uri).relative_path();
                                                const auto depSrc = src.parent_path() / relUri;
                                                const auto depDst = destDir / relUri;
                                                if (std::filesystem::exists(depSrc, ec)) {
                                                    std::filesystem::create_directories(depDst.parent_path(), ec);
                                                    safeCopy(depSrc, depDst);
                                                } else {
                                                    RV_WARN("Missing companion glTF buffer '{}' next to '{}'", uri, src.filename().string());
                                                }
                                            }
                                        }
                                    }
                                } catch (...) {}
                            }
                        }

                        if (importer && importer->CanImport(dst)) {
                            auto importRes = importer->ImportMeshes(dst);
                            if (!importRes) {
                                RV_WARN("Imported '{}' but mesh validation failed: {}", dst.filename().string(), importRes.error().message);
                            } else {
                                RV_INFO("Imported mesh '{}' ({} vertices) -> {}",
                                        dst.filename().string(), importRes->front().mesh.vertices.size(), VFS::ToVirtual(dst));
                            }
                        } else {
                            RV_INFO("Imported asset '{}' -> {}", dst.filename().string(), VFS::ToVirtual(dst));
                        }

                        m_Context.selectedAssetPath = dst;
                        if (onImported) {
                            onImported(dst);
                        }
                    }
                    AssetManager::Refresh();
                });
        };
        m_Context.browseProjectDialogFn = [this]() {
            if (!m_Context.engine) {
                return;
            }
            std::vector<FileDialogFilter> filters{{"Rvelent Project", "rproj"}};
            const auto startDir = std::filesystem::exists(VFS::GetEngineRoot() / "Projects")
                ? (VFS::GetEngineRoot() / "Projects")
                : VFS::GetEngineRoot();

            m_Context.engine->GetWindow().OpenFileDialog(filters, startDir, false,
                [this](const std::vector<std::filesystem::path>& selectedFiles) {
                    if (!selectedFiles.empty()) {
                        OpenProjectAndLoadStartup(selectedFiles.front());
                    }
                });
        };
        m_Context.commitSceneUndoFn = [this](const std::string& label, const std::string& beforeJson) {
            if (!m_Context.engine || m_Context.isPIEPlaying) {
                return;
            }
            auto& scene = m_Context.engine->GetActiveScene();
            const std::string afterJson = SceneSerializer::SerializeToString(scene);
            m_Context.commandHistory.Push(EditorUndoEntry{
                .label = label,
                .beforeState = beforeJson,
                .afterState = afterJson,
                .applyState = [this](const std::string& stateJson) {
                    if (!m_Context.engine) return;
                    auto& sc = m_Context.engine->GetActiveScene();
                    SceneSerializer::DeserializeFromString(sc, stateJson);
                    m_Context.selectedEntity = sc.FindSceneRoot();
                }
            });
        };
        m_Context.undoFn = [this]() { m_Context.commandHistory.Undo(); };
        m_Context.redoFn = [this]() { m_Context.commandHistory.Redo(); };

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        auto* sdlWindow = static_cast<SDL_Window*>(engine.GetWindow().GetNativeWindow());
        const float dpiScale = std::max(1.0f, SDL_GetWindowDisplayScale(sdlWindow));

        EditorTheme::SetupFontsAndStyle(dpiScale);
        ImGui_ImplSDL3_InitForOther(sdlWindow);

        auto* device = static_cast<Diligent::IRenderDevice*>(engine.GetRenderer().GetNativeDevice());
        auto* swapChain = static_cast<Diligent::ISwapChain*>(engine.GetRenderer().GetNativeSwapChain());
        const auto& scDesc = swapChain->GetDesc();

        Diligent::ImGuiDiligentCreateInfo imguiCI{device, scDesc};
        m_ImGuiDiligent = std::make_unique<Diligent::ImGuiImplDiligent>(imguiCI);

        // Register modular Editor panels
        m_Panels.push_back(CreateScope<OutlinerPanel>());
        m_Panels.push_back(CreateScope<DetailsPanel>());
        m_Panels.push_back(CreateScope<ContentBrowserPanel>());
        m_Panels.push_back(CreateScope<OutputLogPanel>());
        auto undoPanel = CreateScope<UndoHistoryPanel>();
        m_UndoHistoryPanel = undoPanel.get();
        m_Panels.push_back(std::move(undoPanel));
        m_Panels.push_back(CreateScope<ViewportPanel>());
        auto settings = CreateScope<SettingsPanel>();
        m_SettingsPanel = settings.get();
        m_Panels.push_back(std::move(settings));
        auto addons = CreateScope<AddonsPanel>();
        m_AddonsPanel = addons.get();
        m_Panels.push_back(std::move(addons));

        if (ProjectManager::HasActiveProject()) {
            m_Context.contentActiveRoot = VFS::GetProjectContentRoot();
            m_Context.contentCurrentDir = m_Context.contentActiveRoot;
            m_Context.preferences.showEngineContent = false;
            m_Context.currentLevelPath = VFS::Resolve(ProjectManager::GetActiveProject().startupLevel);
            if (std::filesystem::exists(m_Context.currentLevelPath)) {
                OpenLevel(m_Context.currentLevelPath);
            } else {
                SceneSerializer::BuildFromTemplate(engine.GetActiveScene(), LevelTemplateKind::Showcase, "Scene Root");
                m_Context.selectedEntity = engine.GetActiveScene().FindSceneRoot();
            }
        } else {
            m_Context.contentActiveRoot = VFS::GetEngineContentRoot();
            m_Context.contentCurrentDir = m_Context.contentActiveRoot;
            m_Context.currentLevelPath.clear();
            SceneSerializer::BuildFromTemplate(engine.GetActiveScene(), LevelTemplateKind::Blank, "Scene Root");
            m_Context.selectedEntity = engine.GetActiveScene().FindSceneRoot();
        }

        if (auto* ui = engine.GetServices().TryGet<IUISystem>()) {
            ui->SetPlaying(false);
        }
        m_Context.isPIEPlaying = false;
        m_Context.resetLayoutRequested = !std::filesystem::exists("imgui.ini");

        engine.GetEventBus().Sink<KeyPressedEvent>().connect<&EditorLayer::OnKeyPressed>(this);
        engine.GetEventBus().Sink<EntitySelectedEvent>().connect<&EditorLayer::OnEntitySelected>(this);

        BindLoadedEditorExtensions();

        RV_INFO("EditorLayer attached (DPI scale: {:.2f})", dpiScale);
    }

    void EditorLayer::OnDetach() {
        UnbindLoadedEditorExtensions();

        if (m_Context.engine) {
            m_Context.engine->GetEventBus().Sink<KeyPressedEvent>().disconnect<&EditorLayer::OnKeyPressed>(this);
            m_Context.engine->GetEventBus().Sink<EntitySelectedEvent>().disconnect<&EditorLayer::OnEntitySelected>(this);
        }
        m_Panels.clear();
        m_AddonsPanel = nullptr;
        m_SettingsPanel = nullptr;
        m_UndoHistoryPanel = nullptr;

        ImGui_ImplSDL3_Shutdown();
        m_ImGuiDiligent.reset();
        if (ImGui::GetCurrentContext()) {
            ImGui::DestroyContext();
        }
        m_Context.engine = nullptr;
    }

    void EditorLayer::OpenProjectAndLoadStartup(const std::filesystem::path& rprojPath) {
        if (!m_Context.engine) {
            return;
        }
        auto res = m_Context.engine->OpenProject(rprojPath);
        if (!res) {
            RV_ERROR("Failed to open project: {}", res.error().message);
            return;
        }
        BindLoadedEditorExtensions();
        const auto& proj = ProjectManager::GetActiveProject();
        m_ProjectPluginsBeforeRestart = proj.enabledPlugins;

        m_Context.contentActiveRoot = VFS::GetProjectContentRoot();
        m_Context.contentCurrentDir = m_Context.contentActiveRoot;
        m_Context.preferences.showEngineContent = false;

        const auto startupPath = VFS::Resolve(proj.startupLevel);
        if (std::filesystem::exists(startupPath)) {
            OpenLevel(startupPath);
        } else {
            CreateNewLevelAsset("Main", LevelTemplateKind::Showcase, m_Context.contentActiveRoot / "Levels");
        }
    }

    void EditorLayer::CreateNewFolder(const std::string& folderName) {
        if (folderName.empty()) {
            return;
        }
        const auto baseDir = std::filesystem::exists(m_Context.contentCurrentDir) ? m_Context.contentCurrentDir : VFS::GetContentRoot();
        const auto newDir = baseDir / folderName;
        std::error_code ec;
        if (std::filesystem::create_directories(newDir, ec)) {
            RV_INFO("Created folder {}", VFS::ToVirtual(newDir));
            AssetManager::Refresh();
        } else if (ec) {
            RV_ERROR("Failed to create folder '{}': {}", folderName, ec.message());
        }
    }

    void EditorLayer::CreateNewLevelAsset(const std::string& levelName, LevelTemplateKind templateKind, const std::filesystem::path& targetDir) {
        if (!m_Context.engine || levelName.empty()) {
            return;
        }
        SyncPlayInEditorState(false);
        if (auto* ui = m_Context.engine->GetServices().TryGet<IUISystem>()) {
            ui->SetPlaying(false);
        }

        auto& scene = m_Context.engine->GetActiveScene();
        const char* tplRelPath = "engine://Starter/Levels/Showcase.rlevel";
        if (templateKind == LevelTemplateKind::Blank) {
            tplRelPath = "engine://Starter/Levels/Blank.rlevel";
        } else if (templateKind == LevelTemplateKind::BasicLit) {
            tplRelPath = "engine://Starter/Levels/BasicLit.rlevel";
        }

        const auto tplPhysical = VFS::Resolve(tplRelPath);
        if (!std::filesystem::exists(tplPhysical) || !SceneSerializer::LoadFromFile(scene, tplPhysical)) {
            SceneSerializer::BuildFromTemplate(scene, templateKind, "Scene Root");
        }

        std::filesystem::path folder = targetDir;
        if (folder.empty()) {
            if (VFS::HasProjectContentRoot()) {
                std::error_code ec;
                const auto rel = std::filesystem::relative(m_Context.contentCurrentDir, VFS::GetProjectContentRoot(), ec);
                if (!ec && !rel.empty() && !rel.generic_string().starts_with("..")) {
                    folder = m_Context.contentCurrentDir;
                } else {
                    folder = VFS::GetProjectContentRoot() / "Levels";
                }
            } else {
                folder = std::filesystem::exists(m_Context.contentCurrentDir)
                    ? m_Context.contentCurrentDir
                    : (VFS::GetEngineContentRoot() / "Starter" / "Levels");
            }
        }
        m_Context.currentLevelPath = folder / (levelName + ".rlevel");
        m_Context.selectedEntity = scene.FindSceneRoot();
        SaveCurrentLevel();
    }

    void EditorLayer::OpenLevel(const std::filesystem::path& path) {
        if (!m_Context.engine) {
            return;
        }
        SyncPlayInEditorState(false);
        if (auto* ui = m_Context.engine->GetServices().TryGet<IUISystem>()) {
            ui->SetPlaying(false);
        }

        if (auto res = SceneSerializer::LoadFromFile(m_Context.engine->GetActiveScene(), path); res) {
            m_Context.currentLevelPath = path;
            m_Context.commandHistory.Clear();
            m_Context.selectedEntity = m_Context.engine->GetActiveScene().FindSceneRoot();
            auto view = m_Context.engine->GetActiveScene().GetRegistry().view<MeshComponent>();
            if (view.begin() != view.end()) {
                m_Context.selectedEntity = *view.begin();
            }
        } else {
            RV_ERROR("Failed to open level: {}", res.error().message);
        }
    }

    void EditorLayer::SaveCurrentLevel() {
        if (!m_Context.engine || m_Context.currentLevelPath.empty()) {
            return;
        }
        if (m_Context.isPIEPlaying) {
            RV_WARN("Stop Play-In-Editor before saving level");
            return;
        }
        if (auto res = SceneSerializer::SaveToFile(m_Context.engine->GetActiveScene(), m_Context.currentLevelPath); !res) {
            RV_ERROR("Failed to save level: {}", res.error().message);
        } else {
            AssetManager::Refresh();
        }
    }

    void EditorLayer::SyncPlayInEditorState(bool wantPlay) {
        if (!m_Context.engine || wantPlay == m_Context.isPIEPlaying) {
            return;
        }

        auto& scene = m_Context.engine->GetActiveScene();
        if (wantPlay) {
            m_SceneBackupJson = SceneSerializer::SerializeToString(scene);
            m_Context.isPIEPlaying = true;
            m_Context.engine->BeginPlay(true);
            RV_INFO("Entered Play-In-Editor mode");
        } else {
            m_Context.engine->EndPlay();
            m_Context.isPIEPlaying = false;
            if (!m_SceneBackupJson.empty()) {
                SceneSerializer::DeserializeFromString(scene, m_SceneBackupJson);
                m_SceneBackupJson.clear();
                m_Context.selectedEntity = scene.FindSceneRoot();
            }
            RV_INFO("Exited Play-In-Editor mode (scene restored)");
        }
    }

    void EditorLayer::OnKeyPressed(const KeyPressedEvent& e) {
        if (e.repeat || !m_Context.engine) {
            return;
        }
        const auto& input = m_Context.engine->GetInput();
        const bool ctrlHeld = input.IsKeyDown(KeyCode::LeftCtrl) || input.IsKeyDown(KeyCode::RightCtrl);
        if (ctrlHeld && e.key == KeyCode::Z && m_Context.commandHistory.CanUndo()) {
            m_Context.commandHistory.Undo();
            return;
        }
        if (ctrlHeld && e.key == KeyCode::Y && m_Context.commandHistory.CanRedo()) {
            m_Context.commandHistory.Redo();
            return;
        }
        if (ctrlHeld && e.key == KeyCode::S) {
            SaveCurrentLevel();
            return;
        }
        if (!m_Context.viewportHovered) {
            return;
        }
        if (e.key == KeyCode::F && m_Context.selectedEntity != entt::null) {
            auto& reg = m_Context.engine->GetActiveScene().GetRegistry();
            if (auto* targetTr = reg.try_get<TransformComponent>(m_Context.selectedEntity)) {
                auto camView = reg.view<TransformComponent, CameraComponent>();
                for (auto c : camView) {
                    if (camView.get<CameraComponent>(c).primary) {
                        auto& camTr = camView.get<TransformComponent>(c);
                        camTr.position = glm::vec3(targetTr->worldMatrix[3]) + glm::vec3{0.0f, -4.2f, 1.4f};
                        camTr.rotationEuler = {-18.0f, 0.0f, 90.0f};
                        break;
                    }
                }
            }
        }
    }

    void EditorLayer::OnEntitySelected(const EntitySelectedEvent& e) {
        m_Context.selectedEntity = e.entity;
    }

    void EditorLayer::OnUpdate(float deltaTime) {
        if (!m_Context.engine || !m_Context.viewportHovered) {
            return;
        }

        const auto& input = m_Context.engine->GetInput();
        auto& reg = m_Context.engine->GetActiveScene().GetRegistry();

        TransformComponent* camTr = nullptr;
        auto camView = reg.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            if (camView.get<CameraComponent>(e).primary) {
                camTr = &camView.get<TransformComponent>(e);
                break;
            }
        }
        if (!camTr) {
            return;
        }

        const float pitchRad = glm::radians(camTr->rotationEuler.x);
        const float yawRad = glm::radians(camTr->rotationEuler.z);
        const glm::vec3 forward = glm::normalize(glm::vec3{
            std::cos(pitchRad) * std::cos(yawRad),
            std::cos(pitchRad) * std::sin(yawRad),
            std::sin(pitchRad)
        });
        const glm::vec3 up{0.0f, 0.0f, 1.0f};
        const glm::vec3 right = glm::normalize(glm::cross(forward, up));

        const float scrollY = input.GetScrollDelta().y;
        if (std::abs(scrollY) > 0.001f) {
            camTr->position += forward * (scrollY * 0.65f);
        }

        const bool altHeld = input.IsKeyDown(KeyCode::LeftAlt) || input.IsKeyDown(KeyCode::RightAlt);
        if (altHeld && input.IsMouseButtonDown(MouseButton::Left)) {
            glm::vec3 pivot{0.0f, 0.0f, 0.0f};
            if (m_Context.selectedEntity != entt::null && reg.valid(m_Context.selectedEntity) &&
                !reg.all_of<SceneSettingsComponent>(m_Context.selectedEntity)) {
                if (const auto* targetTr = reg.try_get<TransformComponent>(m_Context.selectedEntity)) {
                    pivot = glm::vec3(targetTr->worldMatrix[3]);
                }
            }
            const float dist = std::max(0.75f, glm::length(camTr->position - pivot));
            const glm::vec2 delta = input.GetMouseDelta();
            const float sens = m_Context.preferences.mouseSensitivity;
            camTr->rotationEuler.z -= delta.x * sens;
            camTr->rotationEuler.x = std::clamp(camTr->rotationEuler.x - delta.y * sens, -89.0f, 89.0f);

            const float newPitch = glm::radians(camTr->rotationEuler.x);
            const float newYaw = glm::radians(camTr->rotationEuler.z);
            const glm::vec3 newForward = glm::normalize(glm::vec3{
                std::cos(newPitch) * std::cos(newYaw),
                std::cos(newPitch) * std::sin(newYaw),
                std::sin(newPitch)
            });
            camTr->position = pivot - newForward * dist;
        } else if (input.IsMouseButtonDown(MouseButton::Right)) {
            const glm::vec2 delta = input.GetMouseDelta();
            const float sens = m_Context.preferences.mouseSensitivity;
            camTr->rotationEuler.z -= delta.x * sens;
            camTr->rotationEuler.x = std::clamp(camTr->rotationEuler.x - delta.y * sens, -89.0f, 89.0f);

            const float speed = m_Context.preferences.cameraMoveSpeed
                * (input.IsKeyDown(KeyCode::LeftShift) ? m_Context.preferences.cameraFastMultiplier : 1.0f)
                * deltaTime;
            if (input.IsKeyDown(KeyCode::W)) camTr->position += forward * speed;
            if (input.IsKeyDown(KeyCode::S)) camTr->position -= forward * speed;
            if (input.IsKeyDown(KeyCode::D)) camTr->position += right * speed;
            if (input.IsKeyDown(KeyCode::A)) camTr->position -= right * speed;
            if (input.IsKeyDown(KeyCode::E)) camTr->position += up * speed;
            if (input.IsKeyDown(KeyCode::Q)) camTr->position -= up * speed;
        }
    }

    void EditorLayer::OnRawEvent(const void* nativeEvent) {
        if (nativeEvent) {
            ImGui_ImplSDL3_ProcessEvent(static_cast<const SDL_Event*>(nativeEvent));
        }
    }

    void EditorLayer::BuildDefaultDockLayout(unsigned int dockspaceId) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

        ImGuiID dockMain = dockspaceId;
        ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.24f, nullptr, &dockMain);
        ImGuiID dockBottom = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.27f, nullptr, &dockMain);
        ImGuiID dockLeft = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.22f, nullptr, &dockMain);

        // AutoHideTabBar on center dock: Viewport fills edge-to-edge alone, and reveals tabs cleanly when Settings opens
        if (ImGuiDockNode* centerNode = ImGui::DockBuilderGetNode(dockMain)) {
            centerNode->LocalFlags |= ImGuiDockNodeFlags_AutoHideTabBar;
        }

        ImGui::DockBuilderDockWindow("Outliner", dockLeft);
        ImGui::DockBuilderDockWindow("Details", dockRight);
        ImGui::DockBuilderDockWindow("Content Browser", dockBottom);
        ImGui::DockBuilderDockWindow("Output Log", dockBottom);
        ImGui::DockBuilderDockWindow("Viewport", dockMain);
        ImGui::DockBuilderDockWindow("Settings", dockMain);
        ImGui::DockBuilderDockWindow("Add-ons", dockMain);

        ImGui::DockBuilderFinish(dockspaceId);
        m_FocusContentTabOnce = true;
    }

    void EditorLayer::OnUIRender() {
        if (!m_ImGuiDiligent || !m_Context.engine) {
            return;
        }

        auto* context = static_cast<Diligent::IDeviceContext*>(m_Context.engine->GetRenderer().GetNativeContext());
        auto* swapChain = static_cast<Diligent::ISwapChain*>(m_Context.engine->GetRenderer().GetNativeSwapChain());
        const auto& scDesc = swapChain->GetDesc();

        ImGui_ImplSDL3_NewFrame();
        m_ImGuiDiligent->NewFrame(scDesc.Width, scDesc.Height, scDesc.PreTransform);

        if (!ProjectManager::HasActiveProject()) {
            m_Modals.DrawProjectBrowser(m_Context, true);
            DrawRestartPrompt();
            ImGui::Render();
            m_ImGuiDiligent->Render(context);
            return;
        }

        DrawMainMenuBar();
        DrawBottomStatusBar();

        ImGuiDockNodeFlags dockFlags = ImGuiDockNodeFlags_PassthruCentralNode;
        if (m_Context.preferences.lockLayout) {
            dockFlags |= ImGuiDockNodeFlags_NoResize | ImGuiDockNodeFlags_NoUndocking;
        }

        const ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), dockFlags);
        if (m_Context.resetLayoutRequested || ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
            BuildDefaultDockLayout(dockspaceId);
            m_Context.resetLayoutRequested = false;
        }

        for (auto& panel : m_Panels) {
            panel->OnDraw(m_Context);
        }
        m_Modals.Draw(m_Context);
        DrawRestartPrompt();

        if (m_FocusContentTabOnce) {
            ImGui::SetWindowFocus("Content Browser");
            m_FocusContentTabOnce = false;
        }
        if (m_FocusSettingsTabOnce) {
            ImGui::SetWindowFocus("Settings");
            m_FocusSettingsTabOnce = false;
        }
        if (m_FocusAddonsOnce) {
            ImGui::SetWindowFocus("Add-ons");
            m_FocusAddonsOnce = false;
        }
        if (m_FocusUndoHistoryOnce) {
            ImGui::SetWindowFocus("Undo History");
            m_FocusUndoHistoryOnce = false;
        }

        ImGui::Render();
        m_ImGuiDiligent->Render(context);
    }

    void EditorLayer::DrawMainMenuBar() {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Project...")) {
                    m_Context.requestedProjectTab = 1;
                    m_Context.openProjectBrowserModal = true;
                }
                if (ImGui::MenuItem("Open Project Browser...")) {
                    m_Context.requestedProjectTab = 0;
                    m_Context.openProjectBrowserModal = true;
                }
                ImGui::Separator();
                if (ImGui::MenuItem("New Level...", "Ctrl+N")) {
                    m_Context.openNewLevelModal = true;
                }
                if (ImGui::MenuItem("Reload Level", "Ctrl+O")) {
                    OpenLevel(m_Context.currentLevelPath);
                }
                if (ImGui::MenuItem("Save Level", "Ctrl+S")) {
                    SaveCurrentLevel();
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Exit", "Alt+F4")) {
                    SDL_Event quitEvent{};
                    quitEvent.type = SDL_EVENT_QUIT;
                    SDL_PushEvent(&quitEvent);
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                const std::string undoText = m_Context.commandHistory.CanUndo()
                    ? ("Undo " + m_Context.commandHistory.GetUndoLabel())
                    : "Undo";
                const std::string redoText = m_Context.commandHistory.CanRedo()
                    ? ("Redo " + m_Context.commandHistory.GetRedoLabel())
                    : "Redo";
                if (ImGui::MenuItem(undoText.c_str(), "Ctrl+Z", false, m_Context.commandHistory.CanUndo())) {
                    m_Context.commandHistory.Undo();
                }
                if (ImGui::MenuItem(redoText.c_str(), "Ctrl+Y", false, m_Context.commandHistory.CanRedo())) {
                    m_Context.commandHistory.Redo();
                }
                if (ImGui::MenuItem("Undo History...") && m_UndoHistoryPanel) {
                    m_UndoHistoryPanel->SetOpen(true);
                    m_FocusUndoHistoryOnce = true;
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Settings...", "Ctrl+,")) {
                    if (m_Context.openSettingsFn) {
                        m_Context.openSettingsFn();
                    }
                }
                if (ImGui::MenuItem("Add-ons...")) {
                    if (m_Context.openAddonsFn) {
                        m_Context.openAddonsFn();
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window")) {
                ImGui::MenuItem("Lock Layout", nullptr, &m_Context.preferences.lockLayout);
                if (ImGui::MenuItem("Reset Default Layout")) {
                    m_Context.resetLayoutRequested = true;
                }
                ImGui::Separator();
                for (auto& panel : m_Panels) {
                    if (panel->GetTitle() == "Viewport") {
                        continue;
                    }
                    bool open = panel->IsOpen();
                    if (ImGui::MenuItem(panel->GetTitle().data(), nullptr, &open)) {
                        panel->SetOpen(open);
                        if (open && panel.get() == m_SettingsPanel) {
                            m_FocusSettingsTabOnce = true;
                        } else if (open && panel.get() == m_AddonsPanel) {
                            m_FocusAddonsOnce = true;
                        }
                    }
                }
                ImGui::EndMenu();
            }

            if (!m_ExtensionMenus.empty() && ImGui::BeginMenu("Extensions")) {
                for (const auto& action : m_ExtensionMenus) {
                    if (ImGui::MenuItem(action.itemLabel.c_str()) && action.callback) {
                        action.callback();
                    }
                }
                ImGui::EndMenu();
            }

            const std::string projLabel = ProjectManager::HasActiveProject()
                ? ProjectManager::GetActiveProject().name
                : "EngineMode";

            char rightText[192]{};
            std::snprintf(rightText, sizeof(rightText), "%s  |  %s  |  %.*s",
                          projLabel.c_str(),
                          m_Context.currentLevelPath.filename().string().c_str(),
                          static_cast<int>(m_Context.engine->GetRenderer().GetBackendName().size()),
                          m_Context.engine->GetRenderer().GetBackendName().data());
            const float textW = ImGui::CalcTextSize(rightText).x;
            const float targetX = ImGui::GetWindowWidth() - textW - 16.0f;
            if (targetX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(targetX);
            }
            ImGui::TextDisabled("%s", rightText);

            ImGui::EndMainMenuBar();
        }
        ImGui::PopStyleVar();
    }

    void EditorLayer::DrawRestartPrompt() {
        if (!m_Context.restartRequired) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const ImVec2 workPos = viewport->WorkPos;
        const ImVec2 workSize = viewport->WorkSize;
        ImGui::SetNextWindowPos(
            ImVec2(workPos.x + workSize.x - 18.0f, workPos.y + 14.0f),
            ImGuiCond_Always,
            ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(430.0f, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.98f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.panelBg);
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(pal.warningText.x, pal.warningText.y, pal.warningText.z, 0.55f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
        const ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_AlwaysAutoResize;

        if (ImGui::Begin("##RestartRequiredPrompt", nullptr, flags)) {
            const ImVec2 winPos = ImGui::GetWindowPos();
            const ImVec2 winSize = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(winPos.x + 1.0f, winPos.y + 6.0f),
                ImVec2(winPos.x + 5.0f, winPos.y + winSize.y - 6.0f),
                EditorTheme::ToCol32(pal.warningText), 2.0f);

            ImGui::TextColored(pal.warningText, "Restart required");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(pal.textPrimary, "Save pending add-on or engine changes and restart to apply them.");
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            const float cancelWidth = 92.0f;
            const float restartWidth = 142.0f;
            const float buttonsWidth = cancelWidth + restartWidth + ImGui::GetStyle().ItemSpacing.x;
            ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - buttonsWidth);
            if (ImGui::Button("Cancel", ImVec2(cancelWidth, 30.0f))) {
                if (m_Context.cancelRestartFn) {
                    m_Context.cancelRestartFn();
                } else {
                    m_Context.restartRequired = false;
                }
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, pal.accentPrimary);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pal.accentHover);
            if (ImGui::Button("Save & Restart", ImVec2(restartWidth, 30.0f)) && m_Context.saveAndRestartFn) {
                m_Context.saveAndRestartFn();
            }
            ImGui::PopStyleColor(2);
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
    }

    void EditorLayer::DrawBottomStatusBar() {
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 4.0f));
        if (ImGui::BeginViewportSideBar("##BottomStatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, 26.0f, flags)) {
            if (ImGui::BeginMenuBar()) {
                const auto entityCount = m_Context.engine->GetActiveScene().GetRegistry().storage<entt::entity>().size();
                ImGui::TextDisabled("%s   |   Entities: %zu   |   Layout: %s",
                                    m_Context.isPIEPlaying ? "Playing (PIE)" : "Editing",
                                    entityCount,
                                    m_Context.preferences.lockLayout ? "Locked" : "Unlocked");

                char rightStatus[96]{};
                std::snprintf(rightStatus, sizeof(rightStatus), "D3D12   |   %.0f FPS", ImGui::GetIO().Framerate);
                const float textW = ImGui::CalcTextSize(rightStatus).x;
                const float targetX = ImGui::GetWindowWidth() - textW - 16.0f;
                if (targetX > ImGui::GetCursorPosX() + 12.0f) {
                    ImGui::SetCursorPosX(targetX);
                }
                ImGui::TextDisabled("%s", rightStatus);

                ImGui::EndMenuBar();
            }
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

}
