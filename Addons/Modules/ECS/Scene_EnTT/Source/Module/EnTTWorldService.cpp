#include "EnTTWorldService.h"

#include "Scene_EnTT/Components.h"
#include "Scene_EnTT/DefaultSceneController.h"
#include "Scene_EnTT/SceneSerializer.h"
#include "Scene_EnTT/SceneSystem.h"

namespace Rvelent {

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
        m_Scene.GetRegistry().clear();
    }

    void EnTTWorldService::Update(float deltaTime, bool isPlaying) {
        SceneSystem::Update(m_Scene, deltaTime, isPlaying);
    }

    void EnTTWorldService::UpdateWorldTransforms() {
        SceneSystem::UpdateWorldTransforms(m_Scene);
    }

    void EnTTWorldService::BeginPlay(const WorldPlayContext& ctx) {
        WorldPlayContext mutableCtx = ctx;
        mutableCtx.world = this;
        m_GameManager.BeginPlay(mutableCtx);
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
        return SceneSerializer::LoadFromFile(m_Scene, path);
    }

    void EnTTWorldService::BuildRenderView(RenderSceneView& outView) const {
        outView = RenderSceneView{};
        const auto& reg = m_Scene.GetRegistry();

        auto settingsView = reg.view<SceneSettingsComponent>();
        if (settingsView.begin() != settingsView.end()) {
            outView.skyClearColor = settingsView.get<SceneSettingsComponent>(*settingsView.begin()).skyClearColor;
        }

        auto camView = reg.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            const auto& cam = camView.get<CameraComponent>(e);
            if (cam.primary) {
                const auto& tr = camView.get<TransformComponent>(e);
                outView.hasCamera = true;
                outView.camera = RenderCameraData{
                    .position = tr.position,
                    .rotationEuler = tr.rotationEuler,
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
            outView.lights.push_back(RenderLightData{
                .type = static_cast<uint8_t>(lt.type),
                .rotationEuler = tr.rotationEuler,
                .position = tr.position,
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
            outView.meshes.push_back(RenderMeshItem{
                .assetPath = mesh.assetPath,
                .color = mesh.color,
                .metallic = mesh.metallic,
                .roughness = mesh.roughness,
                .worldMatrix = meshView.get<TransformComponent>(e).GetWorldMatrix()
            });
        }
    }

}
