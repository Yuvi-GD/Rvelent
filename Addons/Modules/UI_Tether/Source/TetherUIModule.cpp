#include "Addons/Modules/UI_Tether/Source/TetherUISystem.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

#ifdef RVELENT_HAS_TETHER
    class TetherUIModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "UI_Tether",
                .displayName = "Tether Runtime UI",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IUISystem"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            auto ui = CreateScope<TetherUISystem>();
            ui->Initialize();
            host.GetServices().Register<IUISystem>(std::move(ui));
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            if (auto* ui = host.GetServices().TryGet<IUISystem>()) {
                ui->Shutdown();
            }
            host.GetServices().Unregister<IUISystem>();
        }
    };

    Scope<IModule> CreateTetherUIModule() {
        return CreateScope<TetherUIModule>();
    }
#endif

}

#ifdef RVELENT_HAS_TETHER
#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::TetherUIModule, "UI_Tether")
#endif
#endif
