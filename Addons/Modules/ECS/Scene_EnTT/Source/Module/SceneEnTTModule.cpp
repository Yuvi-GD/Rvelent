#include "EnTTWorldService.h"
#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"

namespace Rvelent {

    class SceneEnTTModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Scene_EnTT",
                .displayName = "EnTT ECS & Scene Module",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IWorldService"},
                .requiresModules = {},
                .requiresInterfaces = {}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            m_World = CreateScope<EnTTWorldService>();
            m_World->SetServices(&host.GetServices());
            host.GetServices().RegisterExternal<IWorldService>(m_World.get());
            RV_CORE_INFO("[Scene_EnTT] Registered IWorldService backend");

            // Schedule fixed-step physics sync hooks
            auto& scheduler = host.GetScheduler();
            m_PrePhysicsHandle = scheduler.Schedule(UpdateStage::FixedSimulation, UpdatePriority::Highest,
                "Scene_EnTT.PhysicsPreStep",
                [this](float) { if (m_World) m_World->PhysicsPreStep(); });
            m_PostPhysicsHandle = scheduler.Schedule(UpdateStage::FixedSimulation, UpdatePriority::Medium,
                "Scene_EnTT.PhysicsPostStep",
                [this](float dt) { if (m_World) m_World->PhysicsPostStep(dt); });

            return {};
        }

        void Shutdown(IModuleHost& host) override {
            // Unschedule physics hooks
            auto& scheduler = host.GetScheduler();
            scheduler.Unschedule(m_PrePhysicsHandle);
            scheduler.Unschedule(m_PostPhysicsHandle);

            host.GetServices().Unregister<IWorldService>();
            m_World.reset();
            RV_CORE_INFO("[Scene_EnTT] Shut down IWorldService");
        }

    private:
        Scope<EnTTWorldService> m_World;
        ScheduleHandle m_PrePhysicsHandle;
        ScheduleHandle m_PostPhysicsHandle;
    };

    Scope<IModule> CreateSceneEnTTModule() {
        return CreateScope<SceneEnTTModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SceneEnTTModule, "Scene_EnTT")
#endif
