#include "Runtime/Engine/Scene/SceneSystem.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

    void SceneSystem::Update(Scene& scene, float deltaTime, bool isPlaying) {
        if (!isPlaying) {
            return;
        }

        auto& registry = scene.GetRegistry();
        auto rotatorView = registry.view<TransformComponent, RotatorComponent>();
        for (auto entity : rotatorView) {
            auto& transform = rotatorView.get<TransformComponent>(entity);
            const auto& rotator = rotatorView.get<RotatorComponent>(entity);
            if (rotator.enabled) {
                transform.rotationEuler += rotator.angularVelocityDeg * deltaTime;
            }
        }
    }

}
