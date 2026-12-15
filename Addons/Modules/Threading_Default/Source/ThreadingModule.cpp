#include "Addons/Modules/Threading_Default/Source/ThreadPoolJobSystem.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

    class ThreadingModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Threading_Default",
                .displayName = "Default Thread Pool",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IJobSystem"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            auto jobs = CreateScope<ThreadPoolJobSystem>();
            if (auto res = jobs->Initialize(); !res) {
                RV_CORE_WARN("Threading_Default init warning: {}", res.error().message);
            }

            host.GetServices().Register<IJobSystem>(std::move(jobs));
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            if (auto* jobs = host.GetServices().TryGet<IJobSystem>()) {
                jobs->Shutdown();
            }
            host.GetServices().Unregister<IJobSystem>();
        }
    };

    Scope<IModule> CreateThreadingModule() {
        return CreateScope<ThreadingModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::ThreadingModule, "Threading_Default")
#endif
