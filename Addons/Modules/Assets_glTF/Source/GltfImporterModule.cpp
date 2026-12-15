#include "Addons/Modules/Assets_glTF/Source/GltfAssetImporter.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

    class GltfImporterModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Assets_glTF",
                .displayName = "glTF 2.0 & OBJ Asset Importer",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IAssetImporter"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            host.GetServices().Register<IAssetImporter>(CreateScope<GltfAssetImporter>());
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetServices().Unregister<IAssetImporter>();
        }
    };

    Scope<IModule> CreateGltfImporterModule() {
        return CreateScope<GltfImporterModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::GltfImporterModule, "Assets_glTF")
#endif
