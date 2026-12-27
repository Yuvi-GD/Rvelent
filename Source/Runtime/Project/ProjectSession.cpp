#include "Runtime/Project/ProjectSession.h"

#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Interfaces/Platform/IInputSystem.h"
#include "Interfaces/UI/IUISystem.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Kernel/Services/AddonSettings.h"
#include "Runtime/Assets/AssetManager.h"
#include "Runtime/Core/BuiltinModules.h"

namespace Rvelent {

    Result<ProjectDescriptor> LoadProjectDescriptor(const std::filesystem::path& rprojPath) {
        std::ifstream in(rprojPath, std::ios::binary);
        if (!in) {
            return std::unexpected(Error{"Could not open project file: " + rprojPath.string()});
        }
        std::ostringstream ss;
        ss << in.rdbuf();

        nlohmann::json root;
        try {
            root = nlohmann::json::parse(ss.str());
        } catch (const std::exception& ex) {
            return std::unexpected(Error{"Invalid .rproj JSON: " + std::string(ex.what())});
        }

        ProjectDescriptor desc;
        desc.name = root.value("name", rprojPath.stem().string());
        desc.description = root.value("description", "");
        desc.engineVersion = root.value("engineVersion", "0.1");
        desc.startupLevel = root.value("startupLevel", "project://Levels/Main.rlevel");
        desc.gameManagerClass = root.value("gameManagerClass", "GameManager");
        if (root.contains("enabledPlugins") && root["enabledPlugins"].is_array()) {
            for (const auto& p : root["enabledPlugins"]) {
                if (p.is_string()) {
                    desc.enabledPlugins.push_back(p.get<std::string>());
                }
            }
        }
        desc.projectDir = rprojPath.parent_path();
        desc.projectFilePath = std::filesystem::weakly_canonical(rprojPath);
        return desc;
    }

    ProjectSession::~ProjectSession() {
        DetachFromKernel();
    }

    void ProjectSession::BindKernel(RvelentEngine& kernel) {
        m_Kernel = &kernel;

        #if !defined(RVELENT_BUILD_SHARED) || !RVELENT_BUILD_SHARED
        kernel.SetBuiltinAddonRegistrar([](AddonRegistry& registry) {
            RegisterBuiltinModules(registry);
        });
        #endif

        kernel.SetSimulationActivePredicate([this]() { return m_Simulating; });
        kernel.SetPreFixedStepCallback([this]() {
            if (auto* world = GetWorld()) {
                world->SnapshotPreviousTransforms();
            }
        });
        kernel.SetRenderViewBuilder([this](RenderSceneView& outView, float alpha) {
            if (auto* world = GetWorld()) {
                world->UpdateWorldTransforms();
                world->BuildRenderView(outView, alpha);
            }
        });
    }

    void ProjectSession::AttachToInitializedKernel() {
        if (!m_Kernel || m_Attached) {
            return;
        }
        m_Attached = true;
        AssetManager::Refresh();

        m_Kernel->GetEventBus().Sink<VfsMountsChangedEvent>().connect<&ProjectSession::OnVfsMountsChanged>(this);
        m_Kernel->GetServices().RegisterExternal<IProjectSession>(this);

        m_Kernel->GetScheduler().Schedule(
            UpdateStage::Update,
            UpdatePriority::High,
            "SimulationWorldStep",
            [this](float dt) {
                StepSimulation(dt);
            });
    }

    void ProjectSession::DetachFromKernel() {
        if (!m_Kernel) {
            return;
        }
        if (m_Simulating) {
            StopSimulation(false);
        }
        if (m_Attached) {
            m_Kernel->GetEventBus().Sink<VfsMountsChangedEvent>().disconnect<&ProjectSession::OnVfsMountsChanged>(this);
            m_Kernel->GetServices().Unregister<IProjectSession>();

            if (auto* settingsReg = m_Kernel->GetServices().TryGet<AddonSettingsRegistry>()) {
                settingsReg->SetProjectConfigDir({});
            }

            m_Attached = false;
        }
        if (m_HasActiveProject) {
            m_HasActiveProject = false;
            m_ActiveProject = {};
            VFS::ClearProjectContentRoot();
            AssetManager::Refresh();
        }
        m_Kernel = nullptr;
    }

    void ProjectSession::OnVfsMountsChanged(const VfsMountsChangedEvent&) {
        AssetManager::Refresh();
    }

    IWorldService* ProjectSession::GetWorld() const {
        return m_Kernel ? m_Kernel->GetServices().TryGet<IWorldService>() : nullptr;
    }

    WorldPlayContext ProjectSession::MakePlayContext() const {
        if (!m_Kernel) {
            return {};
        }
        return WorldPlayContext{
            .world = GetWorld(),
            .events = &m_Kernel->GetEventBus(),
            .input = m_Kernel->GetServices().TryGet<IInputSystem>(),
            .ui = m_Kernel->GetServices().TryGet<IUISystem>(),
            .isPIE = m_IsPIE,
            .projectStartupLevel = m_HasActiveProject ? m_ActiveProject.startupLevel : std::string{}
        };
    }

    Result<void> ProjectSession::OpenProject(const std::filesystem::path& rprojPath, bool editorMode) {
        if (!m_Kernel) {
            return std::unexpected(Error{"ProjectSession is not attached to Kernel"});
        }
        auto res = LoadProjectDescriptor(rprojPath);
        if (!res) {
            return std::unexpected(res.error());
        }

        m_ActiveProject = *res;
        m_HasActiveProject = true;
        VFS::SetProjectContentRoot(m_ActiveProject.projectDir / "Content", m_ActiveProject.name + " Content");
        AssetManager::Refresh();
        RV_CORE_INFO("Loaded project '{}' ({})", m_ActiveProject.name, m_ActiveProject.projectFilePath.string());

        if (auto* settingsReg = m_Kernel->GetServices().TryGet<AddonSettingsRegistry>()) {
            settingsReg->SetProjectConfigDir(m_ActiveProject.projectDir / "Config");
            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Framework)) {
                section->onChanged(*section);
            }
            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Plugin)) {
                section->onChanged(*section);
            }
        }

        m_Kernel->GetAddons().DiscoverAndLoadProjectAddons(*m_Kernel, m_ActiveProject.projectDir, m_ActiveProject.enabledPlugins, editorMode);
        AssetManager::Refresh();
        return {};
    }

    Result<void> ProjectSession::LoadLevel(const std::filesystem::path& levelPath) {
        auto* world = GetWorld();
        if (!world) {
            return std::unexpected(Error{"No IWorldService active (check Scene_EnTT module)"});
        }
        if (m_Simulating) {
            StopSimulation(false);
        }
        auto res = world->LoadFromFile(levelPath);
        if (!res) {
            return std::unexpected(res.error());
        }
        world->SnapshotPreviousTransforms();
        m_CurrentLevelPath = levelPath;
        return {};
    }

    Result<std::filesystem::path> ProjectSession::CreateLevelFromTemplate(
        const std::string& levelName,
        LevelTemplateKind kind,
        const std::filesystem::path& targetDir) {

        auto* world = GetWorld();
        if (!world || levelName.empty()) {
            return std::unexpected(Error{"Cannot create level without active IWorldService and name"});
        }
        if (m_Simulating) {
            StopSimulation(false);
        }

        const char* tplRelPath = "engine://Starter/Levels/Showcase.rlevel";
        if (kind == LevelTemplateKind::Blank) {
            tplRelPath = "engine://Starter/Levels/Blank.rlevel";
        } else if (kind == LevelTemplateKind::BasicLit) {
            tplRelPath = "engine://Starter/Levels/BasicLit.rlevel";
        }

        const auto tplPhysical = VFS::Resolve(tplRelPath);
        if (!std::filesystem::exists(tplPhysical) || !world->LoadFromFile(tplPhysical)) {
            world->BuildFromTemplate(kind, "Scene Root");
        }

        std::filesystem::path folder = targetDir;
        if (folder.empty()) {
            folder = VFS::HasProjectContentRoot()
                ? (VFS::GetProjectContentRoot() / "Levels")
                : (VFS::GetEngineContentRoot() / "Starter" / "Levels");
        }
        m_CurrentLevelPath = folder / (levelName + ".rlevel");
        if (auto saveRes = SaveLevel(m_CurrentLevelPath); !saveRes) {
            return std::unexpected(saveRes.error());
        }
        return m_CurrentLevelPath;
    }

    Result<void> ProjectSession::SaveLevel(const std::filesystem::path& levelPath) {
        auto* world = GetWorld();
        if (!world) {
            return std::unexpected(Error{"No IWorldService active"});
        }
        const auto dest = levelPath.empty() ? m_CurrentLevelPath : levelPath;
        if (dest.empty()) {
            return std::unexpected(Error{"No level file path specified"});
        }
        if (m_Simulating) {
            return std::unexpected(Error{"Stop active simulation before saving level"});
        }
        auto res = world->SaveToFile(dest);
        if (res) {
            m_CurrentLevelPath = dest;
            AssetManager::Refresh();
        }
        return res;
    }

    void ProjectSession::StartSimulation(bool isPIE, bool captureSnapshot) {
        if (m_Simulating) {
            return;
        }
        auto* world = GetWorld();
        if (world && captureSnapshot) {
            m_SnapshotJson = world->SerializeToString();
        }
        m_IsPIE = isPIE;
        m_Simulating = true;
        if (world) {
            world->BeginPlay(MakePlayContext());
        }
    }

    void ProjectSession::StopSimulation(bool restoreSnapshot) {
        if (!m_Simulating) {
            return;
        }
        auto* world = GetWorld();
        if (world) {
            world->EndPlay(MakePlayContext());
            if (restoreSnapshot && !m_SnapshotJson.empty()) {
                world->DeserializeFromString(m_SnapshotJson);
            }
            world->SnapshotPreviousTransforms();
        }
        m_SnapshotJson.clear();
        m_Simulating = false;
        m_IsPIE = false;
    }

    void ProjectSession::StepSimulation(float deltaTime) {
        if (!m_Kernel) {
            return;
        }
        if (auto* world = GetWorld()) {
            world->Update(deltaTime, m_Simulating);
            if (m_Simulating) {
                world->TickPlay(MakePlayContext(), deltaTime);
            }
        }
    }

}
