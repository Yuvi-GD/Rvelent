#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Interfaces/Assets/MeshData.h"
#include "Interfaces/Render/RenderSceneView.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

namespace Rvelent {

    class EventBus;
    class IInputSystem;
    class IUISystem;
    class IWorldService;

    using EntityId = uint64_t;
    inline constexpr EntityId kNullEntity = 0;

    enum class LevelTemplateKind : uint8_t {
        Blank = 0,
        BasicLit,
        Showcase
    };

    enum class ComponentKind : uint8_t {
        Transform = 0,
        Mesh,
        Light,
        Camera,
        Rotator,
        SceneSettings,
        RigidBody,
        Collider
    };

    struct TransformData {
        glm::vec3 position{0.0f, 0.0f, 0.0f};
        glm::vec3 rotationEuler{0.0f, 0.0f, 0.0f}; // Degrees in Z-Up: X=Pitch, Y=Roll, Z=Yaw
        glm::vec3 scale{1.0f, 1.0f, 1.0f};
        glm::mat4 worldMatrix{1.0f};

        glm::mat4 GetLocalMatrix() const {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
            m = glm::rotate(m, glm::radians(rotationEuler.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::rotate(m, glm::radians(rotationEuler.x), glm::vec3(1.0f, 0.0f, 0.0f));
            m = glm::rotate(m, glm::radians(rotationEuler.y), glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::scale(m, scale);
            return m;
        }
    };

    struct MeshComponentData {
        std::string assetPath = "engine://Meshes/Cube.rmesh";
        MeshType type = MeshType::Static;
        glm::vec4 color{0.20f, 0.62f, 0.96f, 1.0f};
        float metallic = 0.05f;
        float roughness = 0.55f;
        bool visible = true;
    };

    struct LightComponentData {
        enum class Type : uint8_t { Directional = 0, Point, Spot };
        Type type = Type::Directional;
        glm::vec3 color{1.0f, 0.96f, 0.90f};
        float intensity = 1.2f;
        float range = 15.0f;
    };

    struct CameraComponentData {
        float fovDegrees = 45.0f;
        float nearClip = 0.1f;
        float farClip = 200.0f;
        bool primary = true;
    };

    struct RotatorComponentData {
        glm::vec3 angularVelocityDeg{0.0f, 0.0f, 45.0f};
        bool enabled = true;
    };

    struct SceneSettingsData {
        std::string controllerName = "DefaultSceneController";
        glm::vec3 skyClearColor{0.085f, 0.095f, 0.125f};
        glm::vec3 gravity{0.0f, 0.0f, -9.81f};
        std::string description;
    };

    struct RigidBodyComponentData {
        uint8_t motionType = 2; // 0=Static, 1=Kinematic, 2=Dynamic
        float mass = 1.0f;
        float friction = 0.6f;
        float restitution = 0.0f;
        float linearDamping = 0.0f;
        float angularDamping = 0.0f;
        glm::vec3 centerOfMassOffset{0.0f};
    };

    struct ColliderComponentData {
        uint8_t shapeType = 0; // 0=Box, 1=Sphere, 2=Capsule
        glm::vec3 halfExtents{0.5f, 0.5f, 0.5f};
        float radius = 0.5f;
        float halfHeight = 0.5f;
        bool isSensor = false;
    };

    struct HierarchyData {
        EntityId parent = kNullEntity;
        EntityId firstChild = kNullEntity;
        EntityId lastChild = kNullEntity;
        EntityId nextSibling = kNullEntity;
        EntityId prevSibling = kNullEntity;
        uint32_t childrenCount = 0;
    };

    struct WorldPlayContext {
        IWorldService* world = nullptr;
        EventBus* events = nullptr;
        IInputSystem* input = nullptr;
        IUISystem* ui = nullptr;
        bool isPIE = false;
        std::string projectStartupLevel;

        bool IsValid() const {
            return world != nullptr && events != nullptr;
        }
    };

    /**
     * @brief Abstract world/entity framework contract implemented by scene frameworks (e.g. Scene_EnTT).
     * Allows Kernel, Runtime, Editor, and Headless Tools/AI to drive worlds without concrete ECS linkage.
     */
    class IWorldService {
    public:
        RV_INTERFACE_NAME(IWorldService)
        virtual ~IWorldService() = default;

        virtual void Clear() = 0;
        virtual void Update(float deltaTime, bool isPlaying) = 0;
        virtual void UpdateWorldTransforms() = 0;
        virtual void SnapshotPreviousTransforms() = 0;

        virtual void BeginPlay(const WorldPlayContext& ctx) = 0;
        virtual void TickPlay(const WorldPlayContext& ctx, float deltaTime) = 0;
        virtual void EndPlay(const WorldPlayContext& ctx) = 0;
        virtual bool IsPlaying() const = 0;

        virtual EntityId CreateEntity(std::string_view name = "Entity") = 0;
        virtual void DestroyEntity(EntityId entity) = 0;
        virtual bool IsValid(EntityId entity) const = 0;
        virtual size_t GetEntityCount() const = 0;

        virtual EntityId FindSceneRoot() const = 0;
        virtual EntityId EnsureSceneRoot(std::string_view name = "Scene Root") = 0;

        virtual bool SetParent(EntityId child, EntityId newParent) = 0;
        virtual void DetachFromParent(EntityId child) = 0;
        virtual HierarchyData GetHierarchy(EntityId entity) const = 0;
        virtual std::vector<EntityId> GetRootEntities() const = 0;
        virtual std::vector<EntityId> GetChildren(EntityId parent) const = 0;

        virtual std::string GetTag(EntityId entity) const = 0;
        virtual void SetTag(EntityId entity, std::string_view tag) = 0;

        virtual bool HasComponent(EntityId entity, ComponentKind kind) const = 0;
        virtual bool AddComponent(EntityId entity, ComponentKind kind) = 0;
        virtual bool RemoveComponent(EntityId entity, ComponentKind kind) = 0;

        virtual bool GetTransform(EntityId entity, TransformData& out) const = 0;
        virtual void SetTransform(EntityId entity, const TransformData& data) = 0;
        virtual bool GetMesh(EntityId entity, MeshComponentData& out) const = 0;
        virtual void SetMesh(EntityId entity, const MeshComponentData& data) = 0;
        virtual bool GetLight(EntityId entity, LightComponentData& out) const = 0;
        virtual void SetLight(EntityId entity, const LightComponentData& data) = 0;
        virtual bool GetCamera(EntityId entity, CameraComponentData& out) const = 0;
        virtual void SetCamera(EntityId entity, const CameraComponentData& data) = 0;
        virtual bool GetRotator(EntityId entity, RotatorComponentData& out) const = 0;
        virtual void SetRotator(EntityId entity, const RotatorComponentData& data) = 0;
        virtual bool GetSceneSettings(EntityId entity, SceneSettingsData& out) const = 0;
        virtual void SetSceneSettings(EntityId entity, const SceneSettingsData& data) = 0;

        virtual bool GetRigidBody(EntityId entity, RigidBodyComponentData& out) const = 0;
        virtual void SetRigidBody(EntityId entity, const RigidBodyComponentData& data) = 0;
        virtual bool GetCollider(EntityId entity, ColliderComponentData& out) const = 0;
        virtual void SetCollider(EntityId entity, const ColliderComponentData& data) = 0;

        virtual EntityId GetPrimaryCameraEntity() const = 0;

        virtual void BuildFromTemplate(LevelTemplateKind kind, std::string_view rootName = "Scene Root") = 0;
        virtual std::string SerializeToString() const = 0;
        virtual bool DeserializeFromString(const std::string& jsonText) = 0;
        virtual Result<void> SaveToFile(const std::filesystem::path& path) const = 0;
        virtual Result<void> LoadFromFile(const std::filesystem::path& path) = 0;

        virtual void BuildRenderView(RenderSceneView& outView, float interpolationAlpha = 1.0f) const = 0;
    };

}
