#pragma once

#include <filesystem>
#include <vector>

#include "Kernel/Services/EventBus.h"
#include "Kernel/Types.h"
#include "Kernel/Export.h"
#include "Kernel/Services/AddonRegistry.h"
#include "Kernel/Services/BootProfile.h"
#include "Kernel/KernelHost/Layer.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"
#include "Runtime/Engine/Framework/GameManager.h"
#include "Runtime/Engine/Framework/SceneContext.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Interfaces/Audio/IAudioSystem.h"
#include "Interfaces/Core/IModule.h"
#include "Interfaces/Platform/IInputSystem.h"
#include "Interfaces/Platform/IWindow.h"
#include "Interfaces/Profiling/IProfiler.h"
#include "Interfaces/Render/IRenderer.h"
#include "Interfaces/Threading/IJobSystem.h"
#include "Interfaces/UI/IUISystem.h"

namespace Rvelent {

    /**
     * @brief Thin multi-domain Engine Kernel implementing IModuleHost.
     * Owns core services, module lifecycle, stage scheduler, active scene, and layers.
     */
    class RvelentEngine final : public IModuleHost {
    public:
        RvelentEngine();
        ~RvelentEngine() override;

        void SetExecutablePath(const std::filesystem::path& exePath);
        const std::filesystem::path& GetExecutablePath() const { return m_ExecutablePath; }
        void RegisterModule(Scope<IModule> module);

        RV_RUNTIME_API Result<void> Initialize(const BootSpec& spec);
        RV_RUNTIME_API Result<void> Initialize(const WindowProps& windowProps = {}, bool editorMode = false);
        RV_RUNTIME_API void Run();
        RV_RUNTIME_API void RequestExit();
        RV_RUNTIME_API void Shutdown();

        Result<void> OpenProject(const std::filesystem::path& rprojPath);

        void PushLayer(Scope<Layer> layer);

        void BeginPlay(bool isPIE);
        void EndPlay();

        // IModuleHost
        ServiceRegistry& GetServices() override { return m_Services; }
        const ServiceRegistry& GetServices() const { return m_Services; }
        UpdateScheduler& GetScheduler() override { return m_Scheduler; }
        EventBus& GetEventBus() override { return m_EventBus; }
        const WindowProps& GetBootWindowProps() const override { return m_BootWindowProps; }
        bool IsShippingBuild() const override;

        AddonRegistry& GetAddons() { return m_Addons; }
        const BootSpec& GetBootSpec() const { return m_BootSpec; }
        BootStage GetBootStage() const { return m_BootStage; }

        // Service-backed convenience getters
        IWindow& GetWindow() { return m_Services.Get<IWindow>(); }
        IInputSystem& GetInput() { return m_Services.Get<IInputSystem>(); }
        IRenderer& GetRenderer() { return m_Services.Get<IRenderer>(); }
        IUISystem& GetRuntimeUI() { return m_Services.Get<IUISystem>(); }
        IJobSystem& GetJobSystem() { return m_Services.Get<IJobSystem>(); }
        IProfiler* GetProfiler() const { return m_Services.TryGet<IProfiler>(); }
        Scene& GetActiveScene() { return *m_ActiveScene; }
        GameManager& GetGameManager() { return *m_GameManager; }

    private:
        void RenderFrame();
        void OnVfsMountsChanged(const VfsMountsChangedEvent&);
        SceneContext MakeSceneContext(bool isPIE);

        BootSpec m_BootSpec;
        WindowProps m_BootWindowProps;
        std::filesystem::path m_ExecutablePath;
        ServiceRegistry m_Services;
        AddonRegistry m_Addons;
        UpdateScheduler m_Scheduler;
        BootStage m_BootStage = BootStage::Uninitialized;

        Scope<Scene> m_ActiveScene;
        Scope<GameManager> m_GameManager;
        EventBus m_EventBus;
        std::vector<Scope<Layer>> m_Layers;

        bool m_Initialized = false;
        bool m_Running = false;
        bool m_IsRenderingFrame = false;
        bool m_IsPIE = false;
        bool m_EditorMode = false;
    };

}
