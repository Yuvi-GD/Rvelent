#include "Addons/Frameworks/World/Scene_EnTT/Source/SceneSystem.h"
#include "Addons/Frameworks/World/Scene_EnTT/Source/Components.h"
#include "Addons/Frameworks/World/Scene_EnTT/Source/Scene.h"

namespace Rvelent {

    namespace {
        void PropagateTransformSubtree(entt::registry& reg, entt::entity entity, const glm::mat4& parentWorld) {
            if (!reg.valid(entity)) {
                return;
            }
            glm::mat4 currentWorld = parentWorld;
            if (auto* tr = reg.try_get<TransformComponent>(entity)) {
                tr->worldMatrix = parentWorld * tr->GetLocalMatrix();
                currentWorld = tr->worldMatrix;
            }
            if (const auto* hier = reg.try_get<HierarchyComponent>(entity)) {
                entt::entity child = hier->firstChild;
                while (child != entt::null && reg.valid(child)) {
                    const auto* childHier = reg.try_get<HierarchyComponent>(child);
                    const entt::entity next = childHier ? childHier->nextSibling : entt::null;
                    PropagateTransformSubtree(reg, child, currentWorld);
                    child = next;
                }
            }
        }
    }

    void SceneSystem::Update(Scene& scene, float deltaTime, bool isPlaying) {
        auto& registry = scene.GetRegistry();

        if (isPlaying) {
            auto rotatorView = registry.view<TransformComponent, RotatorComponent>();
            for (auto entity : rotatorView) {
                auto& transform = rotatorView.get<TransformComponent>(entity);
                const auto& rotator = rotatorView.get<RotatorComponent>(entity);
                if (rotator.enabled) {
                    transform.rotationEuler += rotator.angularVelocityDeg * deltaTime;
                }
            }
        }

        UpdateWorldTransforms(scene);
    }

    void SceneSystem::UpdateWorldTransforms(Scene& scene) {
        auto& registry = scene.GetRegistry();
        auto view = registry.view<TransformComponent>();
        for (auto entity : view) {
            const auto* hier = registry.try_get<HierarchyComponent>(entity);
            if (!hier || hier->parent == entt::null) {
                PropagateTransformSubtree(registry, entity, glm::mat4(1.0f));
            }
        }
    }

}
