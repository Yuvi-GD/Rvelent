#include "EnTTWorldService.h"

#include <algorithm>
#include <functional>
#include <unordered_map>

#include "Scene_EnTT/Components.h"
#include "Scene_EnTT/DefaultSceneController.h"
#include "Scene_EnTT/SceneSerializer.h"
#include "Scene_EnTT/SceneSystem.h"
#include "Physics_Jolt/PhysicsWorld.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"

namespace Rvelent {

    namespace {
        bool ShouldInterpolateTransform(const TransformComponent& tr, float alpha) {
            return alpha < 0.999f && tr.hasPreviousTransform;
        }

        void PropagateInterpolatedTransforms(const entt::registry& reg, float alpha,
                                             std::unordered_map<entt::entity, glm::mat4>& outWorldMatrices) {
            std::function<void(entt::entity, const glm::mat4&)> propagate =
                [&](entt::entity entity, const glm::mat4& parentWorld) {
                    if (!reg.valid(entity)) {
                        return;
                    }
                    glm::mat4 currentWorld = parentWorld;
                    if (const auto* tr = reg.try_get<TransformComponent>(entity)) {
                        const bool interpolate = ShouldInterpolateTransform(*tr, alpha);
                        const glm::mat4 local = interpolate
                            ? tr->GetInterpolatedLocalMatrix(alpha)
                            : tr->GetLocalMatrix();
                        currentWorld = parentWorld * local;
                        outWorldMatrices[entity] = currentWorld;
                    }
                    if (const auto* hier = reg.try_get<HierarchyComponent>(entity)) {
                        entt::entity child = hier->firstChild;
                        while (child != entt::null && reg.valid(child)) {
                            const auto* childHier = reg.try_get<HierarchyComponent>(child);
                            const entt::entity next = childHier ? childHier->nextSibling : entt::null;
                            propagate(child, currentWorld);
                            child = next;
                        }
                    }
                };

            auto view = reg.view<TransformComponent>();
            for (auto entity : view) {
                const auto* hier = reg.try_get<HierarchyComponent>(entity);
                if (!hier || hier->parent == entt::null) {
                    propagate(entity, glm::mat4(1.0f));
                }
            }
        }
    }

    // Offset by +1 so valid EnTT entity handle 0 never aliases kNullEntity (0).
    EntityId EnTTWorldService::Encode(entt::entity e) {
        return (e == entt::null) ? kNullEntity : (static_cast<EntityId>(entt::to_integral(e)) + 1ULL);
    }

    entt::entity EnTTWorldService::Decode(EntityId id) {
        return (id == kNullEntity) ? entt::null : static_cast<entt::entity>(static_cast<uint32_t>(id - 1ULL));
    }

    EnTTWorldService::EnTTWorldService() {
        m_GameManager.RegisterDefaultControllerFactory([]() {
            return CreateScope<DefaultSceneController>();
        });
    }

    void EnTTWorldService::Clear() {
        DestroyPhysicsBodies();
        m_Scene.GetRegistry().clear();
    }

    void EnTTWorldService::Update(float deltaTime, bool isPlaying) {
        SceneSystem::Update(m_Scene, deltaTime, isPlaying);
    }

    void EnTTWorldService::UpdateWorldTransforms() {
        SceneSystem::UpdateWorldTransforms(m_Scene);
    }

    void EnTTWorldService::SnapshotPreviousTransforms() {
        auto& reg = m_Scene.GetRegistry();
        auto view = reg.view<TransformComponent>();
        for (auto e : view) {
            auto& tr = view.get<TransformComponent>(e);
            tr.previousPosition = tr.position;
            tr.previousRotationEuler = tr.rotationEuler;
            tr.previousScale = tr.scale;
            tr.hasPreviousTransform = true;
        }
    }

    void EnTTWorldService::BeginPlay(const WorldPlayContext& ctx) {
        WorldPlayContext mutableCtx = ctx;
        mutableCtx.world = this;
        m_GameManager.BeginPlay(mutableCtx);
        CreatePhysicsBodies();
    }

    void EnTTWorldService::TickPlay(const WorldPlayContext& ctx, float deltaTime) {
        WorldPlayContext mutableCtx = ctx;
        mutableCtx.world = this;
        m_GameManager.Tick(mutableCtx, deltaTime);
    }

    void EnTTWorldService::EndPlay(const WorldPlayContext& ctx) {
        WorldPlayContext mutableCtx = ctx;
        mutableCtx.world = this;
        m_GameManager.EndPlay(mutableCtx);
        DestroyPhysicsBodies();
    }

    EntityId EnTTWorldService::CreateEntity(std::string_view name) {
        return Encode(m_Scene.CreateEntity(name));
    }

    void EnTTWorldService::DestroyEntity(EntityId entity) {
        const entt::entity e = Decode(entity);
        if (e != entt::null) {
            m_Scene.DestroyEntity(e);
        }
    }

    bool EnTTWorldService::IsValid(EntityId entity) const {
        const entt::entity e = Decode(entity);
        return e != entt::null && m_Scene.GetRegistry().valid(e);
    }

    size_t EnTTWorldService::GetEntityCount() const {
        const auto* storage = m_Scene.GetRegistry().storage<entt::entity>();
        return storage ? storage->size() : 0;
    }

    EntityId EnTTWorldService::FindSceneRoot() const {
        return Encode(m_Scene.FindSceneRoot());
    }

    EntityId EnTTWorldService::EnsureSceneRoot(std::string_view name) {
        return Encode(m_Scene.EnsureSceneRoot(name));
    }

    bool EnTTWorldService::SetParent(EntityId child, EntityId newParent) {
        return m_Scene.SetParent(Decode(child), Decode(newParent));
    }

    void EnTTWorldService::DetachFromParent(EntityId child) {
        m_Scene.DetachFromParent(Decode(child));
    }

    HierarchyData EnTTWorldService::GetHierarchy(EntityId entity) const {
        HierarchyData out;
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) {
            return out;
        }
        if (const auto* hier = reg.try_get<HierarchyComponent>(e)) {
            out.parent = Encode(hier->parent);
            out.firstChild = Encode(hier->firstChild);
            out.lastChild = Encode(hier->lastChild);
            out.nextSibling = Encode(hier->nextSibling);
            out.prevSibling = Encode(hier->prevSibling);
            out.childrenCount = hier->childrenCount;
        }
        return out;
    }

    std::vector<EntityId> EnTTWorldService::GetRootEntities() const {
        std::vector<EntityId> out;
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity root = m_Scene.FindSceneRoot();
        auto view = reg.view<TagComponent>();
        for (auto it = view.rbegin(); it != view.rend(); ++it) {
            const entt::entity e = *it;
            if (e == root) {
                continue;
            }
            const auto* hier = reg.try_get<HierarchyComponent>(e);
            if (!hier || hier->parent == entt::null) {
                out.push_back(Encode(e));
            }
        }
        return out;
    }

    std::vector<EntityId> EnTTWorldService::GetChildren(EntityId parent) const {
        std::vector<EntityId> out;
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity p = Decode(parent);
        if (p == entt::null || !reg.valid(p)) {
            return out;
        }
        const auto* hier = reg.try_get<HierarchyComponent>(p);
        if (!hier) {
            return out;
        }
        entt::entity child = hier->firstChild;
        while (child != entt::null && reg.valid(child)) {
            out.push_back(Encode(child));
            const auto* childHier = reg.try_get<HierarchyComponent>(child);
            child = childHier ? childHier->nextSibling : entt::null;
        }
        return out;
    }

    std::string EnTTWorldService::GetTag(EntityId entity) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) {
            return {};
        }
        if (const auto* tag = reg.try_get<TagComponent>(e)) {
            return tag->tag;
        }
        return "Entity";
    }

    void EnTTWorldService::SetTag(EntityId entity, std::string_view tag) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) {
            return;
        }
        reg.get_or_emplace<TagComponent>(e).tag = std::string(tag);
    }

    bool EnTTWorldService::HasComponent(EntityId entity, ComponentKind kind) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) {
            return false;
        }
        switch (kind) {
            case ComponentKind::Transform:     return reg.all_of<TransformComponent>(e);
            case ComponentKind::Mesh:          return reg.all_of<MeshComponent>(e);
            case ComponentKind::Light:         return reg.all_of<LightComponent>(e);
            case ComponentKind::Camera:        return reg.all_of<CameraComponent>(e);
            case ComponentKind::Rotator:       return reg.all_of<RotatorComponent>(e);
            case ComponentKind::SceneSettings: return reg.all_of<SceneSettingsComponent>(e);
            case ComponentKind::RigidBody:     return reg.all_of<RigidBodyComponent>(e);
            case ComponentKind::Collider:      return reg.all_of<ColliderComponent>(e);
        }
        return false;
    }

    bool EnTTWorldService::AddComponent(EntityId entity, ComponentKind kind) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) {
            return false;
        }
        switch (kind) {
            case ComponentKind::Transform:     reg.get_or_emplace<TransformComponent>(e); return true;
            case ComponentKind::Mesh:          reg.get_or_emplace<MeshComponent>(e); return true;
            case ComponentKind::Light:         reg.get_or_emplace<LightComponent>(e); return true;
            case ComponentKind::Camera:        reg.get_or_emplace<CameraComponent>(e); return true;
            case ComponentKind::Rotator:       reg.get_or_emplace<RotatorComponent>(e); return true;
            case ComponentKind::SceneSettings: reg.get_or_emplace<SceneSettingsComponent>(e); return true;
            case ComponentKind::RigidBody:     reg.get_or_emplace<RigidBodyComponent>(e); return true;
            case ComponentKind::Collider:      reg.get_or_emplace<ColliderComponent>(e); return true;
        }
        return false;
    }

    bool EnTTWorldService::RemoveComponent(EntityId entity, ComponentKind kind) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e) || kind == ComponentKind::Transform) {
            return false;
        }
        switch (kind) {
            case ComponentKind::Mesh:          return reg.remove<MeshComponent>(e) > 0;
            case ComponentKind::Light:         return reg.remove<LightComponent>(e) > 0;
            case ComponentKind::Camera:        return reg.remove<CameraComponent>(e) > 0;
            case ComponentKind::Rotator:       return reg.remove<RotatorComponent>(e) > 0;
            case ComponentKind::SceneSettings: return reg.remove<SceneSettingsComponent>(e) > 0;
            case ComponentKind::RigidBody:     return reg.remove<RigidBodyComponent>(e) > 0;
            case ComponentKind::Collider:      return reg.remove<ColliderComponent>(e) > 0;
            default: return false;
        }
    }

    bool EnTTWorldService::GetTransform(EntityId entity, TransformData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* tr = (e != entt::null && reg.valid(e)) ? reg.try_get<TransformComponent>(e) : nullptr;
        if (!tr) return false;
        out.position = tr->position;
        out.rotationEuler = tr->rotationEuler;
        out.scale = tr->scale;
        out.worldMatrix = tr->worldMatrix;
        return true;
    }

    void EnTTWorldService::SetTransform(EntityId entity, const TransformData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& tr = reg.get_or_emplace<TransformComponent>(e);
        tr.position = data.position;
        tr.rotationEuler = data.rotationEuler;
        tr.scale = data.scale;
    }

    bool EnTTWorldService::GetMesh(EntityId entity, MeshComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* m = (e != entt::null && reg.valid(e)) ? reg.try_get<MeshComponent>(e) : nullptr;
        if (!m) return false;
        out.assetPath = m->assetPath;
        out.type = m->type;
        out.color = m->color;
        out.metallic = m->metallic;
        out.roughness = m->roughness;
        out.visible = m->visible;
        return true;
    }

    void EnTTWorldService::SetMesh(EntityId entity, const MeshComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& m = reg.get_or_emplace<MeshComponent>(e);
        m.assetPath = data.assetPath;
        m.type = data.type;
        m.color = data.color;
        m.metallic = data.metallic;
        m.roughness = data.roughness;
        m.visible = data.visible;
    }

    bool EnTTWorldService::GetLight(EntityId entity, LightComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* l = (e != entt::null && reg.valid(e)) ? reg.try_get<LightComponent>(e) : nullptr;
        if (!l) return false;
        out.type = static_cast<LightComponentData::Type>(l->type);
        out.color = l->color;
        out.intensity = l->intensity;
        out.range = l->range;
        return true;
    }

    void EnTTWorldService::SetLight(EntityId entity, const LightComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& l = reg.get_or_emplace<LightComponent>(e);
        l.type = static_cast<LightComponent::Type>(data.type);
        l.color = data.color;
        l.intensity = data.intensity;
        l.range = data.range;
    }

    bool EnTTWorldService::GetCamera(EntityId entity, CameraComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* c = (e != entt::null && reg.valid(e)) ? reg.try_get<CameraComponent>(e) : nullptr;
        if (!c) return false;
        out.fovDegrees = c->fovDegrees;
        out.nearClip = c->nearClip;
        out.farClip = c->farClip;
        out.primary = c->primary;
        return true;
    }

    void EnTTWorldService::SetCamera(EntityId entity, const CameraComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& c = reg.get_or_emplace<CameraComponent>(e);
        c.fovDegrees = data.fovDegrees;
        c.nearClip = data.nearClip;
        c.farClip = data.farClip;
        c.primary = data.primary;
    }

    bool EnTTWorldService::GetRotator(EntityId entity, RotatorComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* r = (e != entt::null && reg.valid(e)) ? reg.try_get<RotatorComponent>(e) : nullptr;
        if (!r) return false;
        out.angularVelocityDeg = r->angularVelocityDeg;
        out.enabled = r->enabled;
        return true;
    }

    void EnTTWorldService::SetRotator(EntityId entity, const RotatorComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& r = reg.get_or_emplace<RotatorComponent>(e);
        r.angularVelocityDeg = data.angularVelocityDeg;
        r.enabled = data.enabled;
    }

    bool EnTTWorldService::GetSceneSettings(EntityId entity, SceneSettingsData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        const auto* s = (e != entt::null && reg.valid(e)) ? reg.try_get<SceneSettingsComponent>(e) : nullptr;
        if (!s) return false;
        out.controllerName = s->controllerName;
        out.skyClearColor = s->skyClearColor;
        out.gravity = s->gravity;
        out.description = s->description;
        return true;
    }

    void EnTTWorldService::SetSceneSettings(EntityId entity, const SceneSettingsData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& s = reg.get_or_emplace<SceneSettingsComponent>(e);
        s.controllerName = data.controllerName;
        s.skyClearColor = data.skyClearColor;
        s.gravity = data.gravity;
        s.description = data.description;
    }

    bool EnTTWorldService::GetRigidBody(EntityId entity, RigidBodyComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return false;
        const auto* rb = reg.try_get<RigidBodyComponent>(e);
        if (!rb) return false;
        out.motionType = rb->motionType;
        out.mass = rb->mass;
        out.friction = rb->friction;
        out.restitution = rb->restitution;
        out.linearDamping = rb->linearDamping;
        out.angularDamping = rb->angularDamping;
        out.centerOfMassOffset = rb->centerOfMassOffset;
        return true;
    }

    void EnTTWorldService::SetRigidBody(EntityId entity, const RigidBodyComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& rb = reg.get_or_emplace<RigidBodyComponent>(e);
        rb.motionType = data.motionType;
        rb.mass = data.mass;
        rb.friction = data.friction;
        rb.restitution = data.restitution;
        rb.linearDamping = data.linearDamping;
        rb.angularDamping = data.angularDamping;
        rb.centerOfMassOffset = data.centerOfMassOffset;
    }

    bool EnTTWorldService::GetCollider(EntityId entity, ColliderComponentData& out) const {
        const auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return false;
        const auto* col = reg.try_get<ColliderComponent>(e);
        if (!col) return false;
        out.shapeType = col->shapeType;
        out.halfExtents = col->halfExtents;
        out.radius = col->radius;
        out.halfHeight = col->halfHeight;
        out.isSensor = col->isSensor;
        return true;
    }

    void EnTTWorldService::SetCollider(EntityId entity, const ColliderComponentData& data) {
        auto& reg = m_Scene.GetRegistry();
        const entt::entity e = Decode(entity);
        if (e == entt::null || !reg.valid(e)) return;
        auto& col = reg.get_or_emplace<ColliderComponent>(e);
        col.shapeType = data.shapeType;
        col.halfExtents = data.halfExtents;
        col.radius = data.radius;
        col.halfHeight = data.halfHeight;
        col.isSensor = data.isSensor;
    }

    EntityId EnTTWorldService::GetPrimaryCameraEntity() const {
        const auto& reg = m_Scene.GetRegistry();
        auto camView = reg.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            if (camView.get<CameraComponent>(e).primary) {
                return Encode(e);
            }
        }
        return kNullEntity;
    }

    void EnTTWorldService::BuildFromTemplate(LevelTemplateKind kind, std::string_view rootName) {
        SceneSerializer::BuildFromTemplate(m_Scene, kind, rootName);
    }

    std::string EnTTWorldService::SerializeToString() const {
        return SceneSerializer::SerializeToString(m_Scene);
    }

    bool EnTTWorldService::DeserializeFromString(const std::string& jsonText) {
        return SceneSerializer::DeserializeFromString(m_Scene, jsonText);
    }

    Result<void> EnTTWorldService::SaveToFile(const std::filesystem::path& path) const {
        return SceneSerializer::SaveToFile(m_Scene, path);
    }

    Result<void> EnTTWorldService::LoadFromFile(const std::filesystem::path& path) {
        DestroyPhysicsBodies();
        return SceneSerializer::LoadFromFile(m_Scene, path);
    }

    void EnTTWorldService::BuildRenderView(RenderSceneView& outView, float interpolationAlpha) const {
        outView = RenderSceneView{};
        const auto& reg = m_Scene.GetRegistry();
        const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);

        std::unordered_map<entt::entity, glm::mat4> interpolatedWorldMatrices;
        PropagateInterpolatedTransforms(reg, alpha, interpolatedWorldMatrices);

        auto settingsView = reg.view<SceneSettingsComponent>();
        if (settingsView.begin() != settingsView.end()) {
            outView.skyClearColor = settingsView.get<SceneSettingsComponent>(*settingsView.begin()).skyClearColor;
        }

        auto camView = reg.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            const auto& cam = camView.get<CameraComponent>(e);
            if (cam.primary) {
                const auto& tr = camView.get<TransformComponent>(e);
                glm::vec3 camPos = tr.position;
                glm::vec3 camRot = tr.rotationEuler;
                if (ShouldInterpolateTransform(tr, alpha)) {
                    camPos = glm::mix(tr.previousPosition, tr.position, alpha);
                    camRot = glm::mix(tr.previousRotationEuler, tr.rotationEuler, alpha);
                }
                outView.hasCamera = true;
                outView.camera = RenderCameraData{
                    .position = camPos,
                    .rotationEuler = camRot,
                    .fovDegrees = cam.fovDegrees,
                    .nearClip = cam.nearClip,
                    .farClip = cam.farClip
                };
                break;
            }
        }

        auto lightView = reg.view<TransformComponent, LightComponent>();
        for (auto e : lightView) {
            const auto& lt = lightView.get<LightComponent>(e);
            const auto& tr = lightView.get<TransformComponent>(e);
            glm::vec3 lightPos = tr.position;
            glm::vec3 lightRot = tr.rotationEuler;
            if (ShouldInterpolateTransform(tr, alpha)) {
                lightPos = glm::mix(tr.previousPosition, tr.position, alpha);
                lightRot = glm::mix(tr.previousRotationEuler, tr.rotationEuler, alpha);
            }
            outView.lights.push_back(RenderLightData{
                .type = static_cast<uint8_t>(lt.type),
                .rotationEuler = lightRot,
                .position = lightPos,
                .color = lt.color,
                .intensity = lt.intensity,
                .range = lt.range
            });
        }

        auto meshView = reg.view<TransformComponent, MeshComponent>();
        for (auto e : meshView) {
            const auto& mesh = meshView.get<MeshComponent>(e);
            if (!mesh.visible) {
                continue;
            }
            const auto* tr = &meshView.get<TransformComponent>(e);
            glm::mat4 worldMatrix = tr->GetWorldMatrix();
            if (const auto it = interpolatedWorldMatrices.find(e); it != interpolatedWorldMatrices.end()) {
                worldMatrix = it->second;
            }
            outView.meshes.push_back(RenderMeshItem{
                .assetPath = mesh.assetPath,
                .color = mesh.color,
                .metallic = mesh.metallic,
                .roughness = mesh.roughness,
                .worldMatrix = worldMatrix
            });
        }
    }

    void EnTTWorldService::CreatePhysicsBodies() {
        m_PhysicsBodies.clear();
        if (!m_Services) return;
        if (auto* phys = m_Services->TryGet<IPhysicsWorld>()) {
            auto& reg = m_Scene.GetRegistry();
            auto view = reg.view<TransformComponent, RigidBodyComponent>();
            for (auto e : view) {
                const auto& tr = view.get<TransformComponent>(e);
                const auto& rb = view.get<RigidBodyComponent>(e);

                PhysicsBodyDesc desc{};
                desc.motionType = static_cast<PhysicsMotionType>(rb.motionType);
                desc.position = tr.position;
                desc.rotationEulerDeg = tr.rotationEuler;
                desc.mass = rb.mass;
                desc.friction = rb.friction;
                desc.restitution = rb.restitution;
                desc.linearDamping = rb.linearDamping;
                desc.angularDamping = rb.angularDamping;
                desc.centerOfMassOffset = rb.centerOfMassOffset;
                desc.userEntityId = Encode(e);

                // Check for collider component
                if (const auto* col = reg.try_get<ColliderComponent>(e)) {
                    desc.shapeType = static_cast<PhysicsShapeType>(col->shapeType);
                    desc.halfExtents = col->halfExtents;
                    desc.radius = col->radius;
                    desc.halfHeight = col->halfHeight;
                    desc.isSensor = col->isSensor;
                } else {
                    // Default to box scaled by transform scale
                    desc.shapeType = PhysicsShapeType::Box;
                    desc.halfExtents = {glm::abs(tr.scale.x) * 0.5f, glm::abs(tr.scale.y) * 0.5f, glm::abs(tr.scale.z) * 0.5f};
                }

                PhysicsBodyId bodyId = phys->CreateBody(desc);
                if (bodyId != kInvalidPhysicsBody) {
                    m_PhysicsBodies[e] = bodyId;
                }
            }
        }
    }

    void EnTTWorldService::DestroyPhysicsBodies() {
        if (!m_Services) return;
        if (auto* phys = m_Services->TryGet<IPhysicsWorld>()) {
            for (const auto& [entity, bodyId] : m_PhysicsBodies) {
                phys->DestroyBody(bodyId);
            }
        }
        m_PhysicsBodies.clear();
    }

    void EnTTWorldService::PhysicsPreStep() {
        if (!m_Services || !m_GameManager.IsPlaying()) return;
        if (auto* phys = m_Services->TryGet<IPhysicsWorld>()) {
            auto& reg = m_Scene.GetRegistry();
            for (const auto& [entity, bodyId] : m_PhysicsBodies) {
                if (!reg.valid(entity)) continue;
                const auto* rb = reg.try_get<RigidBodyComponent>(entity);
                if (!rb || rb->motionType != 1) continue; // Only Kinematic
                const auto* tr = reg.try_get<TransformComponent>(entity);
                if (!tr) continue;
                phys->SetBodyTransform(bodyId, tr->position, tr->rotationEuler);
            }
        }
    }

    void EnTTWorldService::PhysicsPostStep(float fixedDt) {
        if (!m_Services || !m_GameManager.IsPlaying()) return;
        if (auto* phys = m_Services->TryGet<IPhysicsWorld>()) {
            auto& reg = m_Scene.GetRegistry();
            for (const auto& [entity, bodyId] : m_PhysicsBodies) {
                if (!reg.valid(entity)) continue;
                const auto* rb = reg.try_get<RigidBodyComponent>(entity);
                if (!rb || rb->motionType != 2) continue; // Only Dynamic
                const auto state = phys->GetBodyState(bodyId);
                if (!state.valid) continue;
                auto* tr = reg.try_get<TransformComponent>(entity);
                if (!tr) continue;
                tr->position = state.position;
                tr->rotationEuler = state.rotationEulerDeg;
            }
        }
    }

}
