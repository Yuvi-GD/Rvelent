#include "Interfaces/Core/IModule.h"
#include "Interfaces/Editor/IEditorExtension.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/AddonSettings.h"
#include "Kernel/Services/ServiceRegistry.h"

namespace Rvelent {

    class SampleSceneStatsModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Sample_SceneStats",
                .displayName = "Sample Scene Stats Extension",
                .version = "0.1.0",
                .scope = ModuleScope::EditorOnly,
                .provides = {},
                .requiresModules = {},
                .requiresInterfaces = {"IRenderer"}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            if (auto* settings = host.GetServices().TryGet<AddonSettingsRegistry>()) {
                AddonSettingsSection section;
                section.addonId = "Sample_SceneStats";
                section.displayName = "Scene Stats Overlay";
                section.kind = AddonKind::Extension;
                section.category = "Scene";
                section.fields = {
                    {.key="showOverlayStats", .label="Show Overlay Stats", .type=AddonSettingType::Bool, .defaultBool=true, .boolValue=true}
                };
                settings->RegisterSection(std::move(section));
            }
            RV_INFO("[Sample_SceneStats] Editor extension module initialized");
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            if (auto* settings = host.GetServices().TryGet<AddonSettingsRegistry>()) {
                settings->UnregisterSection("Sample_SceneStats");
            }
            RV_INFO("[Sample_SceneStats] Editor extension module shut down");
        }
    };

    class SampleSceneStatsExtension final : public IEditorExtension {
    public:
        std::string_view GetName() const override {
            return "Sample Scene Stats";
        }

        void OnRegister(IEditorHost& host) override {
            host.RegisterMenuAction("Extensions", "Log Scene Entity Summary", [&host]() {
                IWorldService* world = host.GetActiveWorld();
                if (!world) {
                    RV_WARN("[Sample_SceneStats] No active world framework");
                    return;
                }
                RV_INFO("[Sample_SceneStats] Scene Summary -> Total Entities: {}", world->GetEntityCount());
            });

            host.RegisterSpawnItem(EditorSpawnItem{
                .category = "Extensions",
                .label = "Sample Beacon",
                .spawnFn = [](IWorldService& world) {
                    const EntityId e = world.CreateEntity("Sample Beacon");
                    TransformData tr;
                    tr.position = {0.0f, 0.0f, 1.25f};
                    tr.scale = {0.65f, 0.65f, 1.4f};
                    world.SetTransform(e, tr);

                    world.AddComponent(e, ComponentKind::Mesh);
                    MeshComponentData mesh;
                    mesh.assetPath = "engine://Meshes/Cone.rmesh";
                    mesh.color = {0.20f, 0.85f, 0.95f, 1.0f};
                    world.SetMesh(e, mesh);

                    world.AddComponent(e, ComponentKind::Rotator);
                    RotatorComponentData rot;
                    rot.angularVelocityDeg = {0.0f, 0.0f, 90.0f};
                    world.SetRotator(e, rot);

                    RV_INFO("[Sample_SceneStats] Spawned 'Sample Beacon' entity");
                }
            });
        }

        void OnUnregister() override {
            RV_INFO("[Sample_SceneStats] Extension unregistered from IEditorHost");
        }
    };

}

RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleSceneStatsModule, "Sample_SceneStats")
RV_EXPORT_EDITOR_EXTENSION(Rvelent::SampleSceneStatsExtension)
