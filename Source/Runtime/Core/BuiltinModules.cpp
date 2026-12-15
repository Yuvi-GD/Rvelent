#include "Runtime/Core/BuiltinModules.h"

#include "Kernel/Services/AddonRegistry.h"
#include "Kernel/Types.h"

namespace Rvelent {

    Scope<IModule> CreateThreadingModule();
    Scope<IModule> CreateECSEnttModule();
    Scope<IModule> CreateSDLPlatformModule();
    Scope<IModule> CreateGltfImporterModule();
#ifdef RVELENT_RENDERER_DILIGENT
    Scope<IModule> CreateDiligentRenderModule();
#endif
#ifdef RVELENT_HAS_TETHER
    Scope<IModule> CreateTetherUIModule();
#endif
    Scope<IModule> CreateSceneEnTTModule();

    void RegisterBuiltinModules(AddonRegistry& registry) {
        if (!registry.HasProvider("IJobSystem")) {
            registry.RegisterFactory("Threading_Default", CreateThreadingModule);
        }
        if (!registry.HasAddonId("ECS_EnTT")) {
            registry.RegisterFactory("ECS_EnTT", CreateECSEnttModule);
        }
        if (!registry.HasProvider("IWindow") && !registry.HasProvider("IInputSystem")) {
            registry.RegisterFactory("Platform_SDL", CreateSDLPlatformModule);
        }
        if (!registry.HasProvider("IAssetImporter")) {
            registry.RegisterFactory("Assets_glTF", CreateGltfImporterModule);
        }
#ifdef RVELENT_RENDERER_DILIGENT
        if (!registry.HasProvider("IRenderer")) {
            registry.RegisterFactory("Render_Diligent", CreateDiligentRenderModule);
        }
#endif
#ifdef RVELENT_HAS_TETHER
        if (!registry.HasProvider("IUISystem")) {
            registry.RegisterFactory("UI_Tether", CreateTetherUIModule);
        }
#endif
        if (!registry.HasProvider("IWorldService")) {
            registry.RegisterFactory("Scene_EnTT", CreateSceneEnTTModule);
        }
    }

}
