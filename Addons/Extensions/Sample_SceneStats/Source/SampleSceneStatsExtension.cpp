#include "Editor/Interfaces/IEditorExtension.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Interfaces/Core/IModule.h"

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

        Result<void> Startup(IModuleHost& /*host*/) override {
            RV_INFO("[Sample_SceneStats] Editor extension module initialized");
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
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
                Scene* scene = host.GetActiveScene();
                if (!scene) {
                    RV_WARN("[Sample_SceneStats] No active scene");
                    return;
                }
                const auto& reg = scene->GetRegistry();
                const auto* entities = reg.storage<entt::entity>();
                const size_t total = entities ? entities->size() : 0;
                const auto meshes = reg.view<MeshComponent>().size();
                const auto lights = reg.view<LightComponent>().size();
                RV_INFO("[Sample_SceneStats] Scene Summary -> Entities: {}, Meshes: {}, Lights: {}",
                        total, meshes, lights);
            });

            host.RegisterSpawnItem(EditorSpawnItem{
                .category = "Extensions",
                .label = "Sample Beacon",
                .spawnFn = [](Scene& scene) {
                    const entt::entity e = scene.CreateEntity("Sample Beacon");
                    auto& reg = scene.GetRegistry();
                    auto& tr = reg.emplace<TransformComponent>(e);
                    tr.position = {0.0f, 0.0f, 1.25f};
                    tr.scale = {0.65f, 0.65f, 1.4f};
                    auto& mesh = reg.emplace<MeshComponent>(e);
                    mesh.assetPath = "engine://Meshes/Cone.rmesh";
                    mesh.color = {0.20f, 0.85f, 0.95f, 1.0f};
                    auto& rot = reg.emplace<RotatorComponent>(e);
                    rot.angularVelocityDeg = {0.0f, 0.0f, 90.0f};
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
