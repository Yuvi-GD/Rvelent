#include "Game/GameLayer.h"
#include "Game/DefaultSceneController.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"

namespace Rvelent {

    void GameLayer::OnAttach(RvelentEngine& engine) {
        m_Engine = &engine;

        auto& gm = engine.GetGameManager();
        gm.RegisterDefaultControllerFactory([]() {
            return CreateScope<DefaultSceneController>();
        });
        engine.BeginPlay(false);

        RV_INFO("GameLayer attached (standalone runtime)");
    }

    void GameLayer::OnDetach() {
        if (m_Engine) {
            m_Engine->EndPlay();
        }
        m_Engine = nullptr;
    }

    void GameLayer::OnUpdate(float /*deltaTime*/) {
    }

}
