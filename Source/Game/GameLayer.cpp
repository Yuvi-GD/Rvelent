#include "Game/GameLayer.h"
#include "Game/DefaultGameMode.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"

namespace Rvelent {

    void GameLayer::OnAttach(RvelentEngine& engine) {
        m_Engine = &engine;

        auto& gi = engine.GetGameInstance();
        gi.RegisterDefaultGameModeFactory([]() {
            return CreateScope<DefaultGameMode>();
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
