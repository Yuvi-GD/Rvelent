#include "Addons/Frameworks/World/Scene_EnTT/Source/EnTTWorldService.h"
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
                .displayName = "Scene & Hierarchy Framework",
                .version = "0.1.0",
                .scope = ModuleScope::GameRuntime,
                .provides = {"IWorldService"},
                .requiresModules = {"ECS_EnTT"},
                .requiresInterfaces = {}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            m_World = CreateScope<EnTTWorldService>();
            host.GetServices().RegisterExternal<IWorldService>(m_World.get());
            RV_CORE_INFO("[Scene_EnTT] Registered IWorldService framework backend");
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

RV_EXPORT_DYNAMIC_MODULE(Rvelent::SceneEnTTModule, "Scene_EnTT")
