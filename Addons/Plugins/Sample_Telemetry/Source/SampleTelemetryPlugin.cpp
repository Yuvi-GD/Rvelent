#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

    class SampleTelemetryPlugin final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Sample_Telemetry",
                .displayName = "Sample Telemetry Plugin",
                .version = "0.1.0",
                .scope = ModuleScope::GameRuntime,
                .provides = {},
                .requiresModules = {},
                .requiresInterfaces = {"IWindow"}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& /*host*/) override {
            RV_INFO("[Sample_Telemetry] External dynamic plugin started (C ABI v{})", kModuleAbiVersion);
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
            RV_INFO("[Sample_Telemetry] External dynamic plugin shut down");
        }
    };

}

RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleTelemetryPlugin, "Sample_Telemetry")
