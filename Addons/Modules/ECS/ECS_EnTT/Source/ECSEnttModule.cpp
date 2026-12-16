#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include <entt/entt.hpp>

namespace Rvelent {

    class ECSEnttModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "ECS_EnTT",
                .displayName = "EnTT Entity Registry",
                .version = "3.14.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {},
                .requiresModules = {},
                .requiresInterfaces = {}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& /*host*/) override {
            RV_CORE_INFO("[ECS_EnTT] Registry backend initialized");
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
            RV_CORE_INFO("[ECS_EnTT] Registry backend shut down");
        }
    };

}

RV_EXPORT_DYNAMIC_MODULE(Rvelent::ECSEnttModule, "ECS_EnTT")
