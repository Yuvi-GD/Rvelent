#include "Game/GameLayer.h"
#include "Base/Core/Log.h"
#include "Engine/Core/RvelentEngine.h"
#include "Engine/Scene/Components.h"

namespace Rvelent {

    void GameLayer::OnAttach(RvelentEngine& engine) {
        m_Engine = &engine;

        // Populate standalone runtime scene (will load from .rlevel in Milestone 2)
        auto& scene = engine.GetActiveScene();
        auto& reg = scene.GetRegistry();

        auto cam = scene.CreateEntity("Main Camera");
        reg.get<TransformComponent>(cam).position = {0.0f, 2.8f, 6.2f};
        reg.get<TransformComponent>(cam).rotationEuler = {-16.0f, -90.0f, 0.0f};
        reg.emplace<CameraComponent>(cam);

        auto sun = scene.CreateEntity("Directional Light");
        reg.get<TransformComponent>(sun).rotationEuler = {25.0f, 35.0f, 0.0f};
        reg.emplace<LightComponent>(sun);

        auto torus = scene.CreateEntity("Hero Torus");
        reg.get<TransformComponent>(torus).position = {0.0f, 1.5f, 0.0f};
        reg.emplace<MeshComponent>(torus, MeshPreset::Torus, MeshType::Static, glm::vec4{0.20f, 0.65f, 0.98f, 1.0f});
        reg.emplace<RotatorComponent>(torus, glm::vec3{20.0f, 45.0f, 10.0f});

        RV_INFO("GameLayer attached (standalone runtime)");
    }

    void GameLayer::OnDetach() {
        m_Engine = nullptr;
    }

    void GameLayer::OnUpdate(float /*deltaTime*/) {
        // Standalone game logic entry point
    }

}
