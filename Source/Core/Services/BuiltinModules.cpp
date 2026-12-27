#include "Core/Services/BuiltinModules.h"

#include "Core/Services/AddonRegistry.h"
#include "Core/Types.h"

namespace Rvelent {

    Scope<IModule> CreateThreadingModule();
    Scope<IModule> CreateGltfImporterModule();
#ifdef RVELENT_RENDERER_DILIGENT
    Scope<IModule> CreateDiligentRenderModule();
#endif
#ifdef RVELENT_HAS_TETHER
    Scope<IModule> CreateTetherUIModule();
#endif
    Scope<IModule> CreateSceneEnTTModule();
    Scope<IModule> CreateSDLAudioModule();
    Scope<IModule> CreateJoltPhysicsModule();

    void RegisterBuiltinModules(AddonRegistry& registry) {
        if (!registry.HasProvider("IJobSystem")) {
            registry.RegisterFactory("Threading", CreateThreadingModule);
        }
        if (!registry.HasProvider("IAssetImporter")) {
            registry.RegisterFactory("Assets", CreateGltfImporterModule);
        }
#ifdef RVELENT_RENDERER_DILIGENT
        if (!registry.HasProvider("IRenderer")) {
            registry.RegisterFactory("Renderer", CreateDiligentRenderModule);
        }
#endif
#ifdef RVELENT_HAS_TETHER
        if (!registry.HasProvider("IUISystem")) {
            registry.RegisterFactory("GameUI", CreateTetherUIModule);
        }
#endif
        if (!registry.HasProvider("IWorldService")) {
            registry.RegisterFactory("Scene", CreateSceneEnTTModule);
        }
        if (!registry.HasProvider("IAudioService")) {
            registry.RegisterFactory("Audio", CreateSDLAudioModule);
        }
        if (!registry.HasProvider("IPhysicsWorld")) {
            registry.RegisterFactory("Physics", CreateJoltPhysicsModule);
        }
    }

}
