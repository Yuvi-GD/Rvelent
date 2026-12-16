#include <cstdint>

#include <entt/entt.hpp>

#include "Diagnostics/ITelemetrySink.h"
#include "Interfaces/Core/IModule.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Scene_EnTT/Components.h"
#include "Scene_EnTT/Scene.h"
#include "Scene_EnTT/SceneEnTTParity.h"

namespace Rvelent {

    class ExternalSamplePlugin final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "ExternalSample",
                .displayName = "External Sample Plugin",
                .version = "0.1.0",
                .scope = ModuleScope::GameRuntime,
                .provides = {},
                .requiresModules = {},
                .requiresInterfaces = {"IWorldService"}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            const uint64_t localTag = static_cast<uint64_t>(entt::type_hash<TagComponent>::value());
            if (localTag != SceneEnTTTagComponentTypeHash()) {
                RV_CORE_ERROR("[ExternalSample] EnTT TagComponent type hash mismatch with Scene_EnTT.dll");
                return std::unexpected(Error{"Scene_EnTT type parity check failed"});
            }

            Scene probe;
            const entt::entity entity = probe.CreateEntity("External SDK Probe");
            const bool sceneOk = entity != entt::null && probe.GetRegistry().all_of<TagComponent>(entity);
            probe.DestroyEntity(entity);
            if (!sceneOk) {
                return std::unexpected(Error{"Scene_EnTT shared-object probe failed"});
            }

            ITelemetrySink* sink = host.GetServices().TryGet<ITelemetrySink>();
            if (sink) {
                sink->RecordMetric(TelemetryMetricEvent{
                    .name = "external.sample.startup",
                    .value = 1.0
                });
                RV_INFO("[ExternalSample] SDK plugin loaded; Scene_EnTT type parity verified; metric forwarded");
            } else {
                RV_INFO("[ExternalSample] SDK plugin loaded; Scene_EnTT type parity verified; local log fallback");
            }
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
            RV_INFO("[ExternalSample] External SDK plugin shut down");
        }
    };

}

RV_EXPORT_DYNAMIC_MODULE(Rvelent::ExternalSamplePlugin, "ExternalSample")
