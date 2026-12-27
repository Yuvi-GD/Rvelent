#pragma once

#include <unordered_map>

#include "Scene_EnTT/GameManager.h"
#include "Scene_EnTT/Scene.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Physics_Jolt/PhysicsWorld.h"

namespace Rvelent {

    class ServiceRegistry;

    /**
     * @brief IWorldService implementation backed by EnTT Scene + GameManager.
     */
    class EnTTWorldService final : public IWorldService {
    public:
        EnTTWorldService();
        ~EnTTWorldService() override = default;

        void Clear() override;
        void Update(float deltaTime, bool isPlaying) override;
        void UpdateWorldTransforms() override;
        void SnapshotPreviousTransforms() override;

        void BeginPlay(const WorldPlayContext& ctx) override;
        void TickPlay(const WorldPlayContext& ctx, float deltaTime) override;
        void EndPlay(const WorldPlayContext& ctx) override;
        bool IsPlaying() const override { return m_GameManager.IsPlaying(); }

        EntityId CreateEntity(std::string_view name = "Entity") override;
        void DestroyEntity(EntityId entity) override;
        bool IsValid(EntityId entity) const override;
        size_t GetEntityCount() const override;

        EntityId FindSceneRoot() const override;
        EntityId EnsureSceneRoot(std::string_view name = "Scene Root") override;

        bool SetParent(EntityId child, EntityId newParent) override;
        void DetachFromParent(EntityId child) override;
        HierarchyData GetHierarchy(EntityId entity) const override;
        std::vector<EntityId> GetRootEntities() const override;
        std::vector<EntityId> GetChildren(EntityId parent) const override;

        std::string GetTag(EntityId entity) const override;
        void SetTag(EntityId entity, std::string_view tag) override;

        bool HasComponent(EntityId entity, ComponentKind kind) const override;
        bool AddComponent(EntityId entity, ComponentKind kind) override;
        bool RemoveComponent(EntityId entity, ComponentKind kind) override;

        bool GetTransform(EntityId entity, TransformData& out) const override;
        void SetTransform(EntityId entity, const TransformData& data) override;
        bool GetMesh(EntityId entity, MeshComponentData& out) const override;
        void SetMesh(EntityId entity, const MeshComponentData& data) override;
        bool GetLight(EntityId entity, LightComponentData& out) const override;
        void SetLight(EntityId entity, const LightComponentData& data) override;
        bool GetCamera(EntityId entity, CameraComponentData& out) const override;
        void SetCamera(EntityId entity, const CameraComponentData& data) override;
        bool GetRotator(EntityId entity, RotatorComponentData& out) const override;
        void SetRotator(EntityId entity, const RotatorComponentData& data) override;
        bool GetSceneSettings(EntityId entity, SceneSettingsData& out) const override;
        void SetSceneSettings(EntityId entity, const SceneSettingsData& data) override;

        bool GetRigidBody(EntityId entity, RigidBodyComponentData& out) const override;
        void SetRigidBody(EntityId entity, const RigidBodyComponentData& data) override;
        bool GetCollider(EntityId entity, ColliderComponentData& out) const override;
        void SetCollider(EntityId entity, const ColliderComponentData& data) override;

        EntityId GetPrimaryCameraEntity() const override;

        void BuildFromTemplate(LevelTemplateKind kind, std::string_view rootName = "Scene Root") override;
        std::string SerializeToString() const override;
        bool DeserializeFromString(const std::string& jsonText) override;
        Result<void> SaveToFile(const std::filesystem::path& path) const override;
        Result<void> LoadFromFile(const std::filesystem::path& path) override;

        void BuildRenderView(RenderSceneView& outView, float interpolationAlpha = 1.0f) const override;

        void SetServices(ServiceRegistry* services) { m_Services = services; }
        void PhysicsPreStep();
        void PhysicsPostStep(float fixedDt);

    private:
        static EntityId Encode(entt::entity e);
        static entt::entity Decode(EntityId id);

        Scene m_Scene;
        GameManager m_GameManager;
        ServiceRegistry* m_Services = nullptr;
        std::unordered_map<entt::entity, PhysicsBodyId> m_PhysicsBodies;

        void CreatePhysicsBodies();
        void DestroyPhysicsBodies();
    };

}
