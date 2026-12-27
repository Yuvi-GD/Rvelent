#include "Editor/Core/EditorLayer.h"
#include "Editor/Core/Window.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <imgui.h>
#include <imgui_internal.h>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Editor/Core/EditorTheme.h"
#include "Editor/Panels/AddonsPanel.h"
#include "Editor/Panels/ContentBrowserPanel.h"
#include "Editor/Panels/DetailsPanel.h"
#include "Editor/Panels/OutlinerPanel.h"
#include "Editor/Panels/OutputLogPanel.h"
#include "Editor/Panels/SettingsPanel.h"
#include "Editor/Panels/UndoHistoryPanel.h"
#include "Editor/Panels/ViewportPanel.h"
#include "Editor/Project/ProjectManager.h"
#include "Assets/Assets.h"
#include "Core/Project/ProjectSession.h"
#include "Core/Platform/PlatformInput.h"
#include "Core/Platform/PlatformWindow.h"
#include "Renderer/EditorRenderBridge.h"
#include "Renderer/Renderer.h"
#include "GameUI/GameUI.h"
#include "Core/Diagnostics/Log.h"
#include "Core/IO/VFS.h"
#include "Core/KernelHost/RvelentEngine.h"
#include "Core/Platform/OSProcess.h"
#include "Core/Services/EventBus.h"
#include "Core/Assets/AssetManager.h"

namespace Rvelent {

    EditorLayer::EditorLayer() : Layer("EditorLayer") {}

    EditorLayer::~EditorLayer() = default;

    IWorldService* EditorLayer::GetActiveWorld() {
        return m_Context.world;
    }

    void EditorLayer::RegisterPanel(Scope<IEditorPanel> panel) {
        if (panel) {
            m_ExtensionPanels.push_back(std::move(panel));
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
            if (!info.library.IsLoaded() || info.kind != AddonKind::Extension) {
                continue;
            }
            const bool alreadyBound = std::any_of(m_BoundExtensions.begin(), m_BoundExtensions.end(),
                [&](const BoundEditorExtension& b) { return b.moduleId == info.addonId; });
            if (alreadyBound) {
                continue;
            }

            using ExportExtFn = const EditorExtensionBinaryExport* (*)();
            auto fn = reinterpret_cast<ExportExtFn>(info.library.GetSymbol("RvelentExportEditorExtension"));
            if (!fn) {
                continue;
            }
            const EditorExtensionBinaryExport* exp = fn();
            if (!exp || exp->magic != kModuleMagic || exp->abiVersion != kModuleAbiVersion ||
                !exp->createExtensionFn || !exp->destroyExtensionFn) {
                RV_ERROR("Editor extension '{}' ABI mismatch during IEditorExtension binding", info.addonId);
                m_Context.engine->GetAddons().MarkAddonIncompatibleABI(info.addonId, "ABI mismatch - rebuild add-on");
                continue;
            }
            if (exp->sdkVersion != kEngineSdkVersion || exp->toolchainFingerprint != kToolchainFingerprint ||
                exp->isDebugBuild != kModuleIsDebugBuild) {
                RV_ERROR("Editor extension '{}' SDK/Toolchain mismatch - rebuild add-on", info.addonId);
                m_Context.engine->GetAddons().MarkAddonIncompatibleABI(info.addonId, "SDK/Toolchain mismatch - rebuild add-on");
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
        m_Context.simulation = engine.GetServices().TryGet<ProjectSession>();
        m_Context.world = engine.GetServices().TryGet<IWorldService>();
        SettingsPanel::LoadAllConfigs(m_Context);
        if (m_Context.simulation && m_Context.simulation->HasActiveProject() &&
            !m_Context.simulation->GetActiveProject().projectFilePath.empty()) {
            ProjectManager::RecordProjectOpened(m_Context.simulation->GetActiveProject().projectFilePath);
        }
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
            if (m_Context.simulation && m_Context.simulation->HasActiveProject()) {
                if (auto saveRes = ProjectManager::SaveProject(m_Context.simulation->GetActiveProject()); !saveRes) {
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
            std::vector<std::string> launchArgs;
            if (m_Context.simulation && m_Context.simulation->HasActiveProject() &&
                !m_Context.simulation->GetActiveProject().projectFilePath.empty()) {
                launchArgs.push_back("--project");
                launchArgs.push_back(m_Context.simulation->GetActiveProject().projectFilePath.string());
            }

            std::string launchErr;
            if (OSProcess::LaunchDetached(exePath, launchArgs, launchErr)) {
                m_Context.restartRequired = false;
                m_Context.engine->RequestExit();
            } else {
                RV_ERROR("Failed to restart Rvelent Editor: {}", launchErr);
            }
        };
        m_Context.cancelRestartFn = [this]() {
            m_Context.engineConfig = m_EngineConfigBeforeRestart;
            if (m_Context.simulation && m_Context.simulation->HasActiveProject()) {
                m_Context.simulation->GetActiveProjectMutable().enabledPlugins = m_ProjectPluginsBeforeRestart;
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
            const auto projectsRoot = VFS::GetProjectsRoot();
            const auto startDir = std::filesystem::exists(projectsRoot)
                ? projectsRoot
                : projectsRoot.parent_path();

            m_Context.engine->GetWindow().OpenFileDialog(filters, startDir, false,
                [this](const std::vector<std::filesystem::path>& selectedFiles) {
                    if (!selectedFiles.empty()) {
                        OpenProjectAndLoadStartup(selectedFiles.front());
                    }
                });
        };
        m_Context.browseFolderDialogFn = [this](const std::filesystem::path& defaultDir, std::function<void(const std::filesystem::path&)> onPicked) {
            if (!m_Context.engine || !onPicked) {
                return;
            }
            std::filesystem::path startDir = defaultDir;
            std::error_code ec;
            if (startDir.empty() || !std::filesystem::exists(startDir, ec)) {
                const auto projectsRoot = VFS::GetProjectsRoot();
                startDir = std::filesystem::exists(projectsRoot, ec) ? projectsRoot : projectsRoot.parent_path();
            }
            m_Context.engine->GetWindow().OpenFolderDialog(startDir,
                [onPicked = std::move(onPicked)](const std::vector<std::filesystem::path>& selectedFolders) {
                    if (!selectedFolders.empty()) {
                        onPicked(selectedFolders.front());
                    }
                });
        };
        m_Context.commitSceneUndoFn = [this](const std::string& label, const std::string& beforeJson) {
            if (!m_Context.engine || !m_Context.world || m_Context.isPIEPlaying) {
                return;
            }
            const std::string afterJson = m_Context.world->SerializeToString();
            m_Context.commandHistory.Push(EditorUndoEntry{
                .label = label,
                .beforeState = beforeJson,
                .afterState = afterJson,
                .applyState = [this](const std::string& stateJson) {
                    if (!m_Context.world) return;
                    m_Context.world->DeserializeFromString(stateJson);
                    m_Context.selectedEntity = m_Context.world->FindSceneRoot();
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

        const float dpiScale = std::max(1.0f, engine.GetWindow().GetDisplayScale());
        EditorTheme::SetupFontsAndStyle(dpiScale);

        m_RenderBridge = engine.GetServices().TryGet<IEditorRenderBridge>();
        if (!m_RenderBridge || !m_RenderBridge->Initialize(engine.GetWindow(), engine.GetRenderer())) {
            RV_ERROR("Failed to initialize IEditorRenderBridge");
        }

        // Register modular Editor panels with the main editor window.
        auto addPanel = [this](Scope<Panel> panel) -> Panel* {
            Panel* raw = panel.get();
            m_MainWindow.RegisterPanel(raw);
            m_Panels.push_back(std::move(panel));
            return raw;
        };
        addPanel(CreateScope<OutlinerPanel>());
        addPanel(CreateScope<DetailsPanel>());
        addPanel(CreateScope<ContentBrowserPanel>());
        addPanel(CreateScope<OutputLogPanel>());
        m_UndoHistoryPanel = static_cast<UndoHistoryPanel*>(addPanel(CreateScope<UndoHistoryPanel>()));
        addPanel(CreateScope<ViewportPanel>());
        m_SettingsPanel = static_cast<SettingsPanel*>(addPanel(CreateScope<SettingsPanel>()));
        m_AddonsPanel = static_cast<AddonsPanel*>(addPanel(CreateScope<AddonsPanel>()));

        // Main editor window owns its dock layout directly.
        m_MainWindow.SetLayout([this](EditorContext& ctx) {
            ImGuiDockNodeFlags dockFlags = ImGuiDockNodeFlags_PassthruCentralNode;
            if (ctx.preferences.lockLayout) {
                dockFlags |= ImGuiDockNodeFlags_NoResize | ImGuiDockNodeFlags_NoUndocking;
            }
            const ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), dockFlags);
            if (ctx.resetLayoutRequested || ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
                BuildDefaultDockLayout(dockspaceId);
                ctx.resetLayoutRequested = false;
            }
        });

        if (m_Context.simulation && m_Context.simulation->HasActiveProject()) {
            m_Context.contentActiveRoot = VFS::GetProjectContentRoot();
            m_Context.contentCurrentDir = m_Context.contentActiveRoot;
            m_Context.preferences.showEngineContent = false;
            m_Context.currentLevelPath = VFS::Resolve(m_Context.simulation->GetActiveProject().startupLevel);
            if (std::filesystem::exists(m_Context.currentLevelPath)) {
                OpenLevel(m_Context.currentLevelPath);
            } else if (m_Context.world) {
                m_Context.world->BuildFromTemplate(LevelTemplateKind::Showcase, "Scene Root");
                m_Context.selectedEntity = m_Context.world->FindSceneRoot();
            }
        } else {
            m_Context.contentActiveRoot = VFS::GetEngineContentRoot();
            m_Context.contentCurrentDir = m_Context.contentActiveRoot;
            m_Context.currentLevelPath.clear();
            if (m_Context.world) {
                m_Context.world->BuildFromTemplate(LevelTemplateKind::Blank, "Scene Root");
                m_Context.selectedEntity = m_Context.world->FindSceneRoot();
            }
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
        m_MainWindow.ClearPanels();
        m_MainWindow.SetLayout(nullptr);
        m_Panels.clear();
        m_ExtensionPanels.clear();
        m_AddonsPanel = nullptr;
        m_SettingsPanel = nullptr;
        m_UndoHistoryPanel = nullptr;

        if (m_RenderBridge) {
            m_RenderBridge->Shutdown();
            m_RenderBridge = nullptr;
        }
        if (ImGui::GetCurrentContext()) {
            ImGui::DestroyContext();
        }
        m_Context.engine = nullptr;
    }

    void EditorLayer::OpenProjectAndLoadStartup(const std::filesystem::path& rprojPath) {
        if (!m_Context.simulation) {
            return;
        }
        auto res = m_Context.simulation->OpenProject(rprojPath, true);
        if (!res) {
            RV_ERROR("Failed to open project: {}", res.error().message);
            return;
        }
        m_Context.closeProjectBrowserModal = true;
        ProjectManager::RecordProjectOpened(m_Context.simulation->GetActiveProject().projectFilePath);
        BindLoadedEditorExtensions();
        m_Context.world = m_Context.simulation->GetWorld();
        const auto& proj = m_Context.simulation->GetActiveProject();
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
        if (!m_Context.engine || !m_Context.simulation || levelName.empty()) {
            return;
        }
        SyncPlayInEditorState(false);
        if (auto* ui = m_Context.engine->GetServices().TryGet<IUISystem>()) {
            ui->SetPlaying(false);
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

        if (auto res = m_Context.simulation->CreateLevelFromTemplate(levelName, templateKind, folder); res) {
            m_Context.currentLevelPath = *res;
            m_Context.selectedEntity = m_Context.world ? m_Context.world->FindSceneRoot() : kNullEntity;
        } else {
            RV_ERROR("Failed to create level '{}': {}", levelName, res.error().message);
        }
    }

    void EditorLayer::OpenLevel(const std::filesystem::path& path) {
        if (!m_Context.engine || !m_Context.simulation) {
            return;
        }
        SyncPlayInEditorState(false);
        if (auto* ui = m_Context.engine->GetServices().TryGet<IUISystem>()) {
            ui->SetPlaying(false);
        }

        if (auto res = m_Context.simulation->LoadLevel(path); res) {
            m_Context.currentLevelPath = path;
            m_Context.commandHistory.Clear();
            m_Context.selectedEntity = m_Context.world ? m_Context.world->FindSceneRoot() : kNullEntity;
            if (m_Context.world) {
                for (const EntityId e : m_Context.world->GetRootEntities()) {
                    if (m_Context.world->HasComponent(e, ComponentKind::Mesh)) {
                        m_Context.selectedEntity = e;
                        break;
                    }
                }
            }
        } else {
            RV_ERROR("Failed to open level: {}", res.error().message);
        }
    }

    void EditorLayer::SaveCurrentLevel() {
        if (!m_Context.simulation || m_Context.currentLevelPath.empty()) {
            return;
        }
        if (m_Context.isPIEPlaying) {
            RV_WARN("Stop Play-In-Editor before saving level");
            return;
        }
        if (auto res = m_Context.simulation->SaveLevel(m_Context.currentLevelPath); !res) {
            RV_ERROR("Failed to save level: {}", res.error().message);
        }
    }

    void EditorLayer::SyncPlayInEditorState(bool wantPlay) {
        if (!m_Context.simulation || wantPlay == m_Context.isPIEPlaying) {
            return;
        }

        if (wantPlay) {
            m_Context.simulation->StartSimulation(true, true);
            m_Context.isPIEPlaying = true;
            RV_INFO("Entered Play-In-Editor mode");
        } else {
            m_Context.simulation->StopSimulation(true);
            m_Context.isPIEPlaying = false;
            m_Context.selectedEntity = m_Context.world ? m_Context.world->FindSceneRoot() : kNullEntity;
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
        if (e.key == KeyCode::F && m_Context.selectedEntity != kNullEntity && m_Context.world) {
            TransformData targetTr{};
            if (m_Context.world->GetTransform(m_Context.selectedEntity, targetTr)) {
                const EntityId camId = m_Context.world->GetPrimaryCameraEntity();
                TransformData camTr{};
                if (camId != kNullEntity && m_Context.world->GetTransform(camId, camTr)) {
                    camTr.position = glm::vec3(targetTr.worldMatrix[3]) + glm::vec3{0.0f, -4.2f, 1.4f};
                    camTr.rotationEuler = {-18.0f, 0.0f, 90.0f};
                    m_Context.world->SetTransform(camId, camTr);
                }
            }
        }
    }

    void EditorLayer::OnEntitySelected(const EntitySelectedEvent& e) {
        m_Context.selectedEntity = e.entityId;
    }

    void EditorLayer::OnUpdate(float deltaTime) {
        if (!m_Context.engine || !m_Context.viewportHovered || !m_Context.world) {
            return;
        }

        const auto& input = m_Context.engine->GetInput();
        const EntityId camId = m_Context.world->GetPrimaryCameraEntity();
        TransformData camTr{};
        if (camId == kNullEntity || !m_Context.world->GetTransform(camId, camTr)) {
            return;
        }

        const float pitchRad = glm::radians(camTr.rotationEuler.x);
        const float yawRad = glm::radians(camTr.rotationEuler.z);
        const glm::vec3 forward = glm::normalize(glm::vec3{
            std::cos(pitchRad) * std::cos(yawRad),
            std::cos(pitchRad) * std::sin(yawRad),
            std::sin(pitchRad)
        });
        const glm::vec3 up{0.0f, 0.0f, 1.0f};
        const glm::vec3 right = glm::normalize(glm::cross(forward, up));

        bool cameraModified = false;
        const float scrollY = input.GetScrollDelta().y;
        if (std::abs(scrollY) > 0.001f) {
            camTr.position += forward * (scrollY * 0.65f);
            cameraModified = true;
        }

        const bool altHeld = input.IsKeyDown(KeyCode::LeftAlt) || input.IsKeyDown(KeyCode::RightAlt);
        if (altHeld && input.IsMouseButtonDown(MouseButton::Left)) {
            glm::vec3 pivot{0.0f, 0.0f, 0.0f};
            if (m_Context.selectedEntity != kNullEntity && m_Context.world->IsValid(m_Context.selectedEntity) &&
                !m_Context.world->HasComponent(m_Context.selectedEntity, ComponentKind::SceneSettings)) {
                TransformData targetTr{};
                if (m_Context.world->GetTransform(m_Context.selectedEntity, targetTr)) {
                    pivot = glm::vec3(targetTr.worldMatrix[3]);
                }
            }
            const float dist = std::max(0.75f, glm::length(camTr.position - pivot));
            const glm::vec2 delta = input.GetMouseDelta();
            const float sens = m_Context.preferences.mouseSensitivity;
            camTr.rotationEuler.z -= delta.x * sens;
            camTr.rotationEuler.x = std::clamp(camTr.rotationEuler.x - delta.y * sens, -89.0f, 89.0f);

            const float newPitch = glm::radians(camTr.rotationEuler.x);
            const float newYaw = glm::radians(camTr.rotationEuler.z);
            const glm::vec3 newForward = glm::normalize(glm::vec3{
                std::cos(newPitch) * std::cos(newYaw),
                std::cos(newPitch) * std::sin(newYaw),
                std::sin(newPitch)
            });
            camTr.position = pivot - newForward * dist;
            cameraModified = true;
        } else if (input.IsMouseButtonDown(MouseButton::Right)) {
            const glm::vec2 delta = input.GetMouseDelta();
            const float sens = m_Context.preferences.mouseSensitivity;
            camTr.rotationEuler.z -= delta.x * sens;
            camTr.rotationEuler.x = std::clamp(camTr.rotationEuler.x - delta.y * sens, -89.0f, 89.0f);

            const float speed = m_Context.preferences.cameraMoveSpeed
                * (input.IsKeyDown(KeyCode::LeftShift) ? m_Context.preferences.cameraFastMultiplier : 1.0f)
                * deltaTime;
            if (input.IsKeyDown(KeyCode::W)) camTr.position += forward * speed;
            if (input.IsKeyDown(KeyCode::S)) camTr.position -= forward * speed;
            if (input.IsKeyDown(KeyCode::D)) camTr.position += right * speed;
            if (input.IsKeyDown(KeyCode::A)) camTr.position -= right * speed;
            if (input.IsKeyDown(KeyCode::E)) camTr.position += up * speed;
            if (input.IsKeyDown(KeyCode::Q)) camTr.position -= up * speed;
            cameraModified = true;
        }

        if (cameraModified) {
            m_Context.world->SetTransform(camId, camTr);
        }
    }

    void EditorLayer::OnRawEvent(const void* nativeEvent) {
        if (m_RenderBridge && nativeEvent) {
            m_RenderBridge->ProcessRawEvent(nativeEvent);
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
        ImGui::DockBuilderDockWindow("Undo History", dockRight);
        ImGui::DockBuilderDockWindow("Content Browser", dockBottom);
        ImGui::DockBuilderDockWindow("Output Log", dockBottom);
        ImGui::DockBuilderDockWindow("Viewport", dockMain);
        ImGui::DockBuilderDockWindow("Settings", dockMain);
        ImGui::DockBuilderDockWindow("Add-ons", dockMain);

        ImGui::DockBuilderFinish(dockspaceId);
        m_FocusContentTabOnce = true;
    }

    void EditorLayer::OnUIRender() {
        if (!m_RenderBridge || !m_Context.engine) {
            return;
        }

        const auto& window = m_Context.engine->GetWindow();
        m_RenderBridge->NewFrame(window.GetWidth(), window.GetHeight());

        if (!m_Context.simulation || !m_Context.simulation->HasActiveProject()) {
            m_ProjectModal.DrawProjectBrowser(m_Context, true);
            DrawRestartPrompt();
            ImGui::Render();
            m_RenderBridge->Render(m_Context.engine->GetRenderer());
            return;
        }

        DrawMainMenuBar();
        DrawBottomStatusBar();
        m_MainWindow.DrawBorder();

        m_MainWindow.DrawLayout(m_Context);
        m_MainWindow.DrawPanels(m_Context);
        for (auto& panel : m_ExtensionPanels) {
            panel->OnDraw(m_Context);
        }
        m_EditorModals.Draw(m_Context);
        m_ProjectModal.Draw(m_Context);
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
        m_RenderBridge->Render(m_Context.engine->GetRenderer());
    }

    void EditorLayer::DrawMainMenuBar() {
        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushStyleColor(ImGuiCol_MenuBarBg, ImVec4(0.067f, 0.070f, 0.078f, 1.00f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 9.0f));
        if (ImGui::BeginMainMenuBar()) {
            ImGui::TextColored(pal.accentHover, "Rvelent");
            ImGui::SameLine(0.0f, 10.0f);
            ImGui::TextDisabled("|");
            ImGui::SameLine(0.0f, 8.0f);

            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Project...")) {
                    m_Context.requestedProjectTab = 2;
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
                if (ImGui::MenuItem("Exit", "Alt+F4") && m_Context.engine) {
                    m_Context.engine->RequestExit();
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
                    if (ImGui::MenuItem(panel->GetTitle().c_str(), nullptr, &open)) {
                        panel->SetOpen(open);
                        if (open && panel.get() == m_SettingsPanel) {
                            m_FocusSettingsTabOnce = true;
                        } else if (open && panel.get() == m_AddonsPanel) {
                            m_FocusAddonsOnce = true;
                        }
                    }
                }
                for (auto& panel : m_ExtensionPanels) {
                    bool open = panel->IsOpen();
                    const std::string title(panel->GetTitle());
                    if (ImGui::MenuItem(title.c_str(), nullptr, &open)) {
                        panel->SetOpen(open);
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

            const float leftMenusEnd = ImGui::GetCursorPosX() + 12.0f;
            const float controlsW = Window::DrawControls(m_Context.engine, ImGui::GetWindowHeight(), leftMenusEnd);

            const std::string projLabel = (m_Context.simulation && m_Context.simulation->HasActiveProject())
                ? m_Context.simulation->GetActiveProject().name
                : "Rvelent";
            const std::string levelLabel = m_Context.currentLevelPath.filename().string();

            char rightText[192]{};
            if (!levelLabel.empty()) {
                std::snprintf(rightText, sizeof(rightText), "%s  |  %s", projLabel.c_str(), levelLabel.c_str());
            } else {
                std::snprintf(rightText, sizeof(rightText), "%s", projLabel.c_str());
            }
            const float textW = ImGui::CalcTextSize(rightText).x;
            const float targetX = ImGui::GetWindowWidth() - controlsW - textW - 16.0f;
            if (targetX > leftMenusEnd) {
                ImGui::SetCursorPosX(targetX);
                ImGui::TextDisabled("%s", rightText);
            }

            ImGui::EndMainMenuBar();
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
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
                const size_t entityCount = m_Context.world ? m_Context.world->GetEntityCount() : 0;
                ImGui::TextDisabled("%s   |   Entities: %zu   |   Layout: %s",
                                    m_Context.isPIEPlaying ? "Playing (PIE)" : "Editing",
                                    entityCount,
                                    m_Context.preferences.lockLayout ? "Locked" : "Unlocked");

                char rightStatus[96]{};
                std::snprintf(rightStatus, sizeof(rightStatus), "Rvelent   |   %.0f FPS", ImGui::GetIO().Framerate);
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
