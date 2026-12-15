#include "Game/GameLayer.h"
#include "Game/DefaultSceneController.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/KernelHost/RvelentEngine.h"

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
