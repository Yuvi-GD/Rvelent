#include "Runtime/Engine/Framework/GameInstance.h"
#include "Runtime/Engine/Framework/GameModeBase.h"

namespace Rvelent {

    void GameInstance::RegisterDefaultGameModeFactory(GameModeFactory factory) {
        m_DefaultFactory = std::move(factory);
    }

    void GameInstance::SetGameMode(Scope<IGameMode> gameMode) {
        m_ActiveGameMode = std::move(gameMode);
    }

    void GameInstance::BeginPlay(WorldContext& world) {
        if (m_IsPlaying) {
            return;
        }
        if (!m_ActiveGameMode && m_DefaultFactory) {
            m_ActiveGameMode = m_DefaultFactory();
        }
        if (!m_ActiveGameMode) {
            m_ActiveGameMode = CreateScope<GameModeBase>();
        }
        m_IsPlaying = true;
        if (m_ActiveGameMode) {
            m_ActiveGameMode->OnBeginPlay(world);
        }
    }

    void GameInstance::Tick(WorldContext& world, float deltaTime) {
        if (!m_IsPlaying || !m_ActiveGameMode) {
            return;
        }
        m_ActiveGameMode->OnTick(world, deltaTime);
    }

    void GameInstance::EndPlay(WorldContext& world) {
        if (!m_IsPlaying) {
            return;
        }
        if (m_ActiveGameMode) {
            m_ActiveGameMode->OnEndPlay(world);
        }
        m_IsPlaying = false;
    }

}
