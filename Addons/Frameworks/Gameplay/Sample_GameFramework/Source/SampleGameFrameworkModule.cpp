#include <entt/entt.hpp>
#include <vector>

#include "Interfaces/Core/IModule.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"
#include "Kernel/Services/AddonSettings.h"
#include "Render_Diligent/RenderDiligentService.h"
#include "Audio_SDL/AudioService.h"
#include "Physics_Jolt/PhysicsWorld.h"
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

            m_Services = &host.GetServices();
            if (auto* audio = m_Services->TryGet<IAudioService>()) {
                RV_CORE_INFO("[Sample_GameFramework] IAudioService resolved (deviceReady={})", audio->IsDeviceReady());
            }

            if (auto* phys = m_Services->TryGet<IPhysicsWorld>()) {
                PhysicsBodyDesc ground;
                ground.motionType = PhysicsMotionType::Static;
                ground.position = glm::vec3(0.0f, 0.0f, -0.5f);
                ground.halfExtents = glm::vec3(10.0f, 10.0f, 0.5f);
                const PhysicsBodyId groundId = phys->CreateBody(ground);

                PhysicsBodyDesc dynamic;
                dynamic.motionType = PhysicsMotionType::Dynamic;
                dynamic.position = glm::vec3(0.0f, 0.0f, 2.0f);
                dynamic.halfExtents = glm::vec3(0.5f, 0.5f, 0.5f);
                const PhysicsBodyId dynId = phys->CreateBody(dynamic);

                for (int i = 0; i < 12; ++i) {
                    phys->Step(1.0f / 60.0f);
                }
                const PhysicsBodyState state = phys->GetBodyState(dynId);
                const PhysicsRaycastHit ray = phys->Raycast(glm::vec3(0.0f, 0.0f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), 20.0f, dynId);
                if (groundId != kInvalidPhysicsBody && dynId != kInvalidPhysicsBody && state.valid && state.position.z < 2.0f && ray.hit && ray.bodyId == groundId) {
                    RV_CORE_INFO("[Sample_GameFramework] IPhysicsWorld resolved & stepped (Z-drop verified, raycast hit)");
                } else {
                    RV_CORE_ERROR("[Sample_GameFramework] IPhysicsWorld transient probe failed (groundId={}, dynId={}, z={}, rayHit={}, rayBody={}, rayDistance={})",
                                  groundId, dynId, state.position.z, ray.hit, ray.bodyId, ray.distance);
                }
                phys->DestroyBody(dynId);
                phys->DestroyBody(groundId);
            }

            if (auto* settings = host.GetServices().TryGet<AddonSettingsRegistry>()) {
                AddonSettingsSection section;
                section.addonId = "Sample_GameFramework";
                section.displayName = "Sample Gameplay Framework";
                section.kind = AddonKind::Framework;
                section.category = "Gameplay";
                section.fields = {
                    {.key="showDebugMarkers", .label="Show Debug Markers", .type=AddonSettingType::Bool, .defaultBool=true, .boolValue=true}
                };
                section.onChanged = [this](const AddonSettingsSection& s) {
                    for (const auto& f : s.fields) {
                        if (f.key == "showDebugMarkers") m_ShowDebugMarkers = f.boolValue;
                    }
                };
                settings->RegisterSection(std::move(section));
            }

            m_Scheduler = &host.GetScheduler();
            m_DebugDrawHandle = m_Scheduler->Schedule(
                UpdateStage::Update, UpdatePriority::Low, "Sample_GameFramework.DebugMarkers",
                [this](float /*deltaTime*/) {
                    if (!m_ShowDebugMarkers) return;
                    auto* renderService = m_Services->TryGet<IRenderDiligentService>();
                    auto* world = m_Services->TryGet<IWorldService>();
                    if (!renderService || !world) {
                        return;
                    }
                    if (!m_DebugMarkersLogged) {
                        m_DebugMarkersLogged = true;
                        RV_CORE_INFO("[Sample_GameFramework] IRenderDiligentService resolved; debug markers active");
                    }

                    constexpr glm::vec4 kMarkerColor{0.15f, 0.85f, 1.0f, 0.85f};
                    constexpr glm::vec3 kMarkerHalfExtents{0.28f, 0.28f, 0.28f};
                    bool drewMarker = false;

                    std::vector<EntityId> pending;
                    pending.push_back(world->FindSceneRoot());
                    while (!pending.empty()) {
                        const EntityId current = pending.back();
                        pending.pop_back();
                        for (const EntityId child : world->GetChildren(current)) {
                            pending.push_back(child);
                            TransformData transform;
                            if (world->HasComponent(child, ComponentKind::Mesh) && world->GetTransform(child, transform)) {
                                renderService->DrawBox(transform.position, kMarkerHalfExtents, kMarkerColor);
                                drewMarker = true;
                            }
                        }
                    }

                    if (!drewMarker) {
                        const EntityId camera = world->GetPrimaryCameraEntity();
                        TransformData transform;
                        if (camera != kNullEntity && world->GetTransform(camera, transform)) {
                            renderService->DrawBox(transform.position, glm::vec3(0.18f), kMarkerColor);
                        }
                    }
                });

            RV_CORE_INFO("[Sample_GameFramework] Cross-DLL EnTT type parity verified");
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            if (m_Scheduler && m_DebugDrawHandle.IsValid()) {
                m_Scheduler->Unschedule(m_DebugDrawHandle);
            }
            m_DebugDrawHandle = {};
            m_Scheduler = nullptr;
            if (auto* settings = host.GetServices().TryGet<AddonSettingsRegistry>()) {
                settings->UnregisterSection("Sample_GameFramework");
            }
            m_Services = nullptr;
            RV_CORE_INFO("[Sample_GameFramework] Shut down gameplay framework");
        }

    private:
        ServiceRegistry* m_Services = nullptr;
        UpdateScheduler* m_Scheduler = nullptr;
        ScheduleHandle m_DebugDrawHandle;
        bool m_DebugMarkersLogged = false;
        bool m_ShowDebugMarkers = true;
    };

    Scope<IModule> CreateSampleGameFrameworkModule() {
        return CreateScope<SampleGameFrameworkModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleGameFrameworkModule, "Sample_GameFramework")
#endif
