#include "Diagnostics/ITelemetrySink.h"
#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"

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
                .requiresInterfaces = {}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            ITelemetrySink* sink = host.GetServices().TryGet<ITelemetrySink>();
            if (sink) {
                sink->RecordMetric(TelemetryMetricEvent{
                    .name = "sample.telemetry.startup",
                    .value = 1.0
                });
                RV_INFO("[Sample_Telemetry] Forwarded startup metric to ITelemetrySink provider");
            } else {
                RV_INFO("[Sample_Telemetry] No ITelemetrySink provider; logging metric locally (fallback)");
            }
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
            RV_INFO("[Sample_Telemetry] External dynamic plugin shut down");
        }
    };

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleTelemetryPlugin, "Sample_Telemetry")
#endif
