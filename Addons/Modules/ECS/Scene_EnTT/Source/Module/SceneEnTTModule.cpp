#include "EnTTWorldService.h"
#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"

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
            host.GetServices().RegisterExternal<IWorldService>(m_World.get());
            RV_CORE_INFO("[Scene_EnTT] Registered IWorldService backend");
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetServices().Unregister<IWorldService>();
            m_World.reset();
            RV_CORE_INFO("[Scene_EnTT] Shut down IWorldService");
        }

    private:
        Scope<EnTTWorldService> m_World;
    };

    Scope<IModule> CreateSceneEnTTModule() {
        return CreateScope<SceneEnTTModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SceneEnTTModule, "Scene_EnTT")
#endif
