#include "JoltPhysicsWorld.h"

#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"
#include "Render_Diligent/RenderDiligentService.h"

namespace Rvelent {

    class JoltPhysicsModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Physics_Jolt",
                .displayName = "Jolt Physics System",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IPhysicsWorld"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            m_Physics = CreateScope<JoltPhysicsWorld>();
            m_Host = &host;
            host.GetServices().RegisterExternal<IPhysicsWorld>(m_Physics.get());

            m_FixedHandle = host.GetScheduler().Schedule(
                UpdateStage::FixedSimulation, UpdatePriority::High, "Physics_Jolt.FixedStep",
                [this](float dt) {
                    if (!m_Physics) return;
                    m_Physics->Step(dt);
                    for (auto& event : m_Physics->DrainContactEvents()) {
                        m_Host->GetEventBus().Enqueue<PhysicsContactEvent>(event);
                    }
                });

            m_DebugHandle = host.GetScheduler().Schedule(
                UpdateStage::Update, UpdatePriority::Low, "Physics_Jolt.DebugDraw",
                [this](float) {
                    if (!m_Physics || !m_Physics->IsDebugDrawEnabled()) return;
                    auto* render = m_Host->GetServices().TryGet<IRenderDiligentService>();
                    if (!render) return;
                    // Debug wireframe rendering is activated when concrete body metadata is available.
                    m_Physics->DrawDebugBodies(render);
                });

            RV_CORE_INFO("[Physics_Jolt] Initialized Jolt fixed-step physics world (Z-Up gravity)");
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetScheduler().Unschedule(m_FixedHandle);
            host.GetScheduler().Unschedule(m_DebugHandle);
            m_FixedHandle = {};
            m_DebugHandle = {};
            host.GetServices().Unregister<IPhysicsWorld>();
            m_Physics.reset();
            m_Host = nullptr;
            RV_CORE_INFO("[Physics_Jolt] Shut down physics world");
        }

    private:
        Scope<JoltPhysicsWorld> m_Physics;
        IModuleHost* m_Host = nullptr;
        ScheduleHandle m_FixedHandle;
        ScheduleHandle m_DebugHandle;
    };

    Scope<IModule> CreateJoltPhysicsModule() {
        return CreateScope<JoltPhysicsModule>();
    }
}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::JoltPhysicsModule, "Physics_Jolt")
#endif
