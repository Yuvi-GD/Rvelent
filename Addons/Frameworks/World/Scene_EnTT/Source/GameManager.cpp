#include "Addons/Frameworks/World/Scene_EnTT/Source/GameManager.h"
#include "Addons/Frameworks/World/Scene_EnTT/Source/SceneControllerBase.h"

namespace Rvelent {

    void GameManager::RegisterDefaultControllerFactory(ControllerFactory factory) {
        m_DefaultFactory = std::move(factory);
    }

    void GameManager::SetSceneController(Scope<ISceneController> controller) {
        m_ActiveController = std::move(controller);
    }

    void GameManager::BeginPlay(SceneContext& ctx) {
        if (m_IsPlaying) {
            return;
        }
        if (!m_ActiveController && m_DefaultFactory) {
            m_ActiveController = m_DefaultFactory();
        }
        if (!m_ActiveController) {
            m_ActiveController = CreateScope<SceneControllerBase>();
        }
        m_IsPlaying = true;
        if (m_ActiveController) {
            m_ActiveController->OnSceneStart(ctx);
        }
    }

    void GameManager::Tick(SceneContext& ctx, float deltaTime) {
        if (!m_IsPlaying || !m_ActiveController) {
            return;
        }
        m_ActiveController->OnSceneTick(ctx, deltaTime);
    }

    void GameManager::EndPlay(SceneContext& ctx) {
        if (!m_IsPlaying) {
            return;
        }
        if (m_ActiveController) {
            m_ActiveController->OnSceneStop(ctx);
        }
        m_IsPlaying = false;
    }

}
