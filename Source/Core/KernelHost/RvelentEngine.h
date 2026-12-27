#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>

#include "Interfaces/Core/IModule.h"
#include "Core/Platform/PlatformInput.h"
#include "Core/Platform/PlatformWindow.h"
#include "Interfaces/Render/IRenderer.h"
#include "Interfaces/Threading/IJobSystem.h"
#include "Interfaces/UI/IUISystem.h"
#include "Core/Export.h"
#include "Core/KernelHost/Layer.h"
#include "Core/Services/AddonRegistry.h"
#include "Core/Services/AddonSettings.h"
#include "Core/Services/BootProfile.h"
#include "Core/Services/EventBus.h"
#include "Core/Services/ServiceRegistry.h"
#include "Core/Services/UpdateScheduler.h"
#include "Core/Types.h"

namespace Rvelent {

    /**
     * @brief Thin multi-domain Engine Kernel implementing IModuleHost.
     * Owns core services, add-on lifecycle, stage scheduler, and layers
     * without hardcoding scene, gameplay, UI, or rendering backends.
     */
    class RvelentEngine final : public IModuleHost {
    public:
        using BuiltinAddonRegistrar = std::function<void(AddonRegistry&)>;
        using RenderViewBuilder = std::function<void(RenderSceneView&, float alpha)>;
        using SimulationActiveFn = std::function<bool()>;
        using PreFixedStepFn = std::function<void()>;

        RV_API RvelentEngine();
        RV_API ~RvelentEngine() override;

        RV_API void SetExecutablePath(const std::filesystem::path& exePath);
        const std::filesystem::path& GetExecutablePath() const { return m_ExecutablePath; }
        RV_API void RegisterModule(Scope<IModule> module);
        RV_API void SetBuiltinAddonRegistrar(BuiltinAddonRegistrar fn);
        RV_API void SetRenderViewBuilder(RenderViewBuilder fn);
        RV_API void SetSimulationActivePredicate(SimulationActiveFn fn);
        RV_API void SetPreFixedStepCallback(PreFixedStepFn fn);
        RV_API void SetFixedTickRate(float hz);

        float GetFixedDeltaTime() const { return 1.0f / m_FixedTickRateHz; }
        float GetFixedTickRate() const { return m_FixedTickRateHz; }
        float GetSimulationAlpha() const { return m_SimulationAlpha; }

        RV_API Result<void> Initialize(const BootSpec& spec);
        RV_API Result<void> Initialize(const WindowProps& windowProps = {}, bool editorMode = false);
        RV_API void Run();
        RV_API void RequestExit();
        RV_API void Shutdown();

        RV_API void PushLayer(Scope<Layer> layer);

        // IModuleHost
        ServiceRegistry& GetServices() override { return m_Services; }
        const ServiceRegistry& GetServices() const { return m_Services; }
        UpdateScheduler& GetScheduler() override { return m_Scheduler; }
        EventBus& GetEventBus() override { return m_EventBus; }
        const WindowProps& GetBootWindowProps() const override { return m_BootWindowProps; }
        PlatformWindow* GetPlatformWindow() const override { return m_Window.get(); }
        PlatformInput* GetPlatformInput() const override { return m_Input.get(); }
        bool IsShippingBuild() const override;
        bool IsHeadlessBoot() const override { return !m_BootSpec.requireWindow && !m_BootSpec.requireRenderer; }

        AddonRegistry& GetAddons() { return m_Addons; }
        const BootSpec& GetBootSpec() const { return m_BootSpec; }
        BootStage GetBootStage() const { return m_BootStage; }
        bool IsEditorMode() const { return m_EditorMode; }

        // Platform & optional service-backed getters
        PlatformWindow& GetWindow() { return *m_Window; }
        PlatformWindow* TryGetWindow() const { return m_Window.get(); }
        PlatformInput& GetInput() { return *m_Input; }
        PlatformInput* TryGetInput() const { return m_Input.get(); }
        IRenderer& GetRenderer() { return m_Services.Get<IRenderer>(); }
        IUISystem& GetRuntimeUI() { return m_Services.Get<IUISystem>(); }
        IJobSystem& GetJobSystem() { return m_Services.Get<IJobSystem>(); }

    private:
        void RenderFrame();

        BootSpec m_BootSpec;
        WindowProps m_BootWindowProps;
        std::filesystem::path m_ExecutablePath;
        Scope<PlatformWindow> m_Window;
        Scope<PlatformInput> m_Input;
        ServiceRegistry m_Services;
        AddonRegistry m_Addons;
        UpdateScheduler m_Scheduler;
        BootStage m_BootStage = BootStage::Uninitialized;

        BuiltinAddonRegistrar m_BuiltinRegistrar;
        RenderViewBuilder m_RenderViewBuilder;
        SimulationActiveFn m_IsSimulationActive;
        PreFixedStepFn m_PreFixedStepFn;

        float m_FixedTickRateHz = 60.0f;
        float m_FixedAccumulator = 0.0f;
        float m_SimulationAlpha = 1.0f;
        uint32_t m_MaxFixedStepsPerFrame = 8;

        EventBus m_EventBus;
        std::vector<Scope<Layer>> m_Layers;

        bool m_Initialized = false;
        bool m_Running = false;
        bool m_IsRenderingFrame = false;
        bool m_EditorMode = false;
        AddonSettingsRegistry m_AddonSettings;
    };

}
