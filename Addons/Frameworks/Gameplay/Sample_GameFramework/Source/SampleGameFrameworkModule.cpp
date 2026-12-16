#include <entt/entt.hpp>

#include "Interfaces/Core/IModule.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Scene_EnTT/Components.h"
#include "Scene_EnTT/Scene.h"
#include "Scene_EnTT/SceneEnTTParity.h"

namespace Rvelent {

    namespace {

        bool VerifyCrossDllEnTTTypeHashes() {
            const uint64_t localTag = static_cast<uint64_t>(entt::type_hash<TagComponent>::value());
            const uint64_t localTransform = static_cast<uint64_t>(entt::type_hash<TransformComponent>::value());
            const uint64_t localHierarchy = static_cast<uint64_t>(entt::type_hash<HierarchyComponent>::value());

            const bool match = localTag == SceneEnTTTagComponentTypeHash() &&
                               localTransform == SceneEnTTTransformComponentTypeHash() &&
                               localHierarchy == SceneEnTTHierarchyComponentTypeHash();
            if (!match) {
                RV_CORE_ERROR("[Sample_GameFramework] EnTT type hashes differ between Scene_EnTT.dll and Sample_GameFramework.dll");
            }
            return match;
        }

        bool VerifyCrossDllStorageParity() {
            Scene probeScene;
            const entt::entity root = probeScene.EnsureSceneRoot("Cross-DLL Probe Root");
            const entt::entity child = probeScene.CreateEntity("Cross-DLL Probe");
            if (root == entt::null || child == entt::null || !probeScene.SetParent(child, root)) {
                RV_CORE_ERROR("[Sample_GameFramework] Failed to build transient parity probe scene");
                return false;
            }

            auto& registry = probeScene.GetRegistry();
            registry.emplace<MeshComponent>(child); // Instantiated inside Sample_GameFramework.dll

            const auto* hierarchy = registry.try_get<HierarchyComponent>(child);
            const bool componentsVisible = registry.all_of<TagComponent, TransformComponent, HierarchyComponent, MeshComponent>(child);
            const bool hierarchyVisible = hierarchy != nullptr && hierarchy->parent == root;
            const bool tagVisible = registry.get<TagComponent>(child).tag == "Cross-DLL Probe";
            const bool expectedEntityCount = registry.view<TagComponent>().size() == 2;

            probeScene.DestroyEntity(root);
            const bool cleanedUp = registry.view<TagComponent>().size() == 0;

            if (!componentsVisible || !hierarchyVisible || !tagVisible || !expectedEntityCount || !cleanedUp) {
                RV_CORE_ERROR("[Sample_GameFramework] Transient cross-DLL storage parity probe failed");
                return false;
            }
            return true;
        }

    }

    class SampleGameFrameworkModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Sample_GameFramework",
                .displayName = "Sample Gameplay Framework",
                .version = "0.1.0",
                .scope = ModuleScope::GameRuntime,
                .provides = {},
                .requiresModules = {},
                .requiresInterfaces = {"IWorldService"}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            IWorldService* world = host.GetServices().TryGet<IWorldService>();
            if (!world) {
                return std::unexpected(Error{"Sample_GameFramework requires an active IWorldService"});
            }

            const bool serviceProbeValid = [&]() {
                const EntityId probe = world->CreateEntity("Framework Service Probe");
                const bool valid = probe != kNullEntity && world->IsValid(probe);
                world->DestroyEntity(probe);
                return valid;
            }();

            if (!VerifyCrossDllEnTTTypeHashes() || !VerifyCrossDllStorageParity() || !serviceProbeValid) {
                return std::unexpected(Error{"Cross-DLL EnTT parity check failed"});
            }

            RV_CORE_INFO("[Sample_GameFramework] Cross-DLL EnTT type parity verified");
            return {};
        }

        void Shutdown(IModuleHost& /*host*/) override {
            RV_CORE_INFO("[Sample_GameFramework] Shut down gameplay framework");
        }
    };

    Scope<IModule> CreateSampleGameFrameworkModule() {
        return CreateScope<SampleGameFrameworkModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleGameFrameworkModule, "Sample_GameFramework")
#endif
