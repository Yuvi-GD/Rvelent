#include "Runtime/Simulation/SimulationSession.h"

#include "Interfaces/Platform/IInputSystem.h"
#include "Interfaces/UI/IUISystem.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Kernel/Services/AddonSettings.h"
#include "Runtime/Assets/AssetManager.h"
#include "Runtime/Core/BuiltinModules.h"
#include "Runtime/Project/Project.h"

namespace Rvelent {

    SimulationSession::~SimulationSession() {
        DetachFromKernel();
    }

    void SimulationSession::BindKernel(RvelentEngine& kernel) {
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

    void SimulationSession::AttachToInitializedKernel() {
        if (!m_Kernel || m_Attached) {
            return;
        }
        m_Attached = true;
        AssetManager::Refresh();

        m_Kernel->GetEventBus().Sink<VfsMountsChangedEvent>().connect<&SimulationSession::OnVfsMountsChanged>(this);
        m_Kernel->GetServices().RegisterExternal<ISimulationSession>(this);

        m_Kernel->GetScheduler().Schedule(
            UpdateStage::Update,
            UpdatePriority::High,
            "SimulationWorldStep",
            [this](float dt) {
                StepSimulation(dt);
            });
    }

    void SimulationSession::DetachFromKernel() {
        if (!m_Kernel) {
            return;
        }
        if (m_Simulating) {
            StopSimulation(false);
        }
        if (m_Attached) {
            m_Kernel->GetEventBus().Sink<VfsMountsChangedEvent>().disconnect<&SimulationSession::OnVfsMountsChanged>(this);
            m_Kernel->GetServices().Unregister<ISimulationSession>();

            // Clear project config directory for AddonSettingsRegistry
            if (auto* settingsReg = m_Kernel->GetServices().TryGet<AddonSettingsRegistry>()) {
                settingsReg->SetProjectConfigDir({});
            }

            m_Attached = false;
        }
        m_Kernel = nullptr;
    }

    void SimulationSession::OnVfsMountsChanged(const VfsMountsChangedEvent&) {
        AssetManager::Refresh();
    }

    IWorldService* SimulationSession::GetWorld() const {
        return m_Kernel ? m_Kernel->GetServices().TryGet<IWorldService>() : nullptr;
    }

    WorldPlayContext SimulationSession::MakePlayContext() const {
        if (!m_Kernel) {
            return {};
        }
        return WorldPlayContext{
            .world = GetWorld(),
            .events = &m_Kernel->GetEventBus(),
            .input = m_Kernel->GetServices().TryGet<IInputSystem>(),
            .ui = m_Kernel->GetServices().TryGet<IUISystem>(),
            .isPIE = m_IsPIE
        };
    }

    Result<void> SimulationSession::OpenProject(const std::filesystem::path& rprojPath, bool editorMode) {
        if (!m_Kernel) {
            return std::unexpected(Error{"SimulationSession is not attached to Kernel"});
        }
        auto res = ProjectManager::LoadProject(rprojPath);
        if (!res) {
            return std::unexpected(res.error());
        }

        // Set project config directory for AddonSettingsRegistry so Framework/Plugin settings load from project
        if (auto* settingsReg = m_Kernel->GetServices().TryGet<AddonSettingsRegistry>()) {
            settingsReg->SetProjectConfigDir(res->projectDir / "Config");
            // Reload any active Framework/Plugin sections
            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Framework)) {
                section->onChanged(*section);
            }
            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Plugin)) {
                section->onChanged(*section);
            }
        }

        m_Kernel->GetAddons().DiscoverAndLoadProjectAddons(*m_Kernel, res->projectDir, res->enabledPlugins, editorMode);
        AssetManager::Refresh();
        return {};
    }

    Result<void> SimulationSession::LoadLevel(const std::filesystem::path& levelPath) {
        auto* world = GetWorld();
        if (!world) {
            return std::unexpected(Error{"No IWorldService active (check Scene_EnTT framework)"});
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

    Result<std::filesystem::path> SimulationSession::CreateLevelFromTemplate(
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

    Result<void> SimulationSession::SaveLevel(const std::filesystem::path& levelPath) {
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

    void SimulationSession::StartSimulation(bool isPIE, bool captureSnapshot) {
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

    void SimulationSession::StopSimulation(bool restoreSnapshot) {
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

    void SimulationSession::StepSimulation(float deltaTime) {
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
