#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>

#include "Interfaces/Core/IModule.h"
#include "Interfaces/Platform/IInputSystem.h"
#include "Interfaces/Platform/IWindow.h"
#include "Interfaces/Profiling/IProfiler.h"
#include "Interfaces/Render/IRenderer.h"
#include "Interfaces/Threading/IJobSystem.h"
#include "Interfaces/UI/IUISystem.h"
#include "Kernel/Export.h"
#include "Kernel/KernelHost/Layer.h"
#include "Kernel/Services/AddonRegistry.h"
#include "Kernel/Services/AddonSettings.h"
#include "Kernel/Services/BootProfile.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"
#include "Kernel/Types.h"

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

        RV_KERNEL_API RvelentEngine();
        RV_KERNEL_API ~RvelentEngine() override;

        RV_KERNEL_API void SetExecutablePath(const std::filesystem::path& exePath);
        const std::filesystem::path& GetExecutablePath() const { return m_ExecutablePath; }
        RV_KERNEL_API void RegisterModule(Scope<IModule> module);
        RV_KERNEL_API void SetBuiltinAddonRegistrar(BuiltinAddonRegistrar fn);
        RV_KERNEL_API void SetRenderViewBuilder(RenderViewBuilder fn);
        RV_KERNEL_API void SetSimulationActivePredicate(SimulationActiveFn fn);
        RV_KERNEL_API void SetPreFixedStepCallback(PreFixedStepFn fn);
        RV_KERNEL_API void SetFixedTickRate(float hz);

        float GetFixedDeltaTime() const { return 1.0f / m_FixedTickRateHz; }
        float GetFixedTickRate() const { return m_FixedTickRateHz; }
        float GetSimulationAlpha() const { return m_SimulationAlpha; }

        RV_KERNEL_API Result<void> Initialize(const BootSpec& spec);
        RV_KERNEL_API Result<void> Initialize(const WindowProps& windowProps = {}, bool editorMode = false);
        RV_KERNEL_API void Run();
        RV_KERNEL_API void RequestExit();
        RV_KERNEL_API void Shutdown();

        RV_KERNEL_API void PushLayer(Scope<Layer> layer);

        // IModuleHost
        ServiceRegistry& GetServices() override { return m_Services; }
        const ServiceRegistry& GetServices() const { return m_Services; }
        UpdateScheduler& GetScheduler() override { return m_Scheduler; }
        EventBus& GetEventBus() override { return m_EventBus; }
        const WindowProps& GetBootWindowProps() const override { return m_BootWindowProps; }
        bool IsShippingBuild() const override;
        bool IsHeadlessBoot() const override { return !m_BootSpec.requireWindow && !m_BootSpec.requireRenderer; }

        AddonRegistry& GetAddons() { return m_Addons; }
        const BootSpec& GetBootSpec() const { return m_BootSpec; }
        BootStage GetBootStage() const { return m_BootStage; }
        bool IsEditorMode() const { return m_EditorMode; }

        // Optional service-backed getters
        IWindow& GetWindow() { return m_Services.Get<IWindow>(); }
        IInputSystem& GetInput() { return m_Services.Get<IInputSystem>(); }
        IRenderer& GetRenderer() { return m_Services.Get<IRenderer>(); }
        IUISystem& GetRuntimeUI() { return m_Services.Get<IUISystem>(); }
        IJobSystem& GetJobSystem() { return m_Services.Get<IJobSystem>(); }
        IProfiler* GetProfiler() const { return m_Services.TryGet<IProfiler>(); }

    private:
        void RenderFrame();

        BootSpec m_BootSpec;
        WindowProps m_BootWindowProps;
        std::filesystem::path m_ExecutablePath;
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
