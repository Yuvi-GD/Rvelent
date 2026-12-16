#include "Addons/Modules/Platform/Platform_SDL/Source/SDLInput.h"
#include "Addons/Modules/Platform/Platform_SDL/Source/Window.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Interfaces/Core/IModule.h"

namespace Rvelent {

    class SDLPlatformModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Platform_SDL",
                .displayName = "SDL3 Platform Window & Input",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IWindow", "IInputSystem"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            auto window = CreateScope<SDLWindow>(host.GetBootWindowProps());
            if (!window || !window->GetNativeHandle()) {
                return std::unexpected(Error{"SDLWindow creation failed"});
            }

            host.GetServices().Register<IWindow>(std::move(window));
            host.GetServices().Register<IInputSystem>(CreateScope<SDLInput>());
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetServices().Unregister<IInputSystem>();
            host.GetServices().Unregister<IWindow>();
        }
    };

    Scope<IModule> CreateSDLPlatformModule() {
        return CreateScope<SDLPlatformModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SDLPlatformModule, "Platform_SDL")
#endif
