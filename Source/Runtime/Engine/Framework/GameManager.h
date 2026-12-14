#pragma once

#include <functional>
#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Framework/ISceneController.h"

namespace Rvelent {

    /**
     * @brief Persistent runtime manager surviving scene loads, owning project/session
     * state and the active ISceneController.
     */
    class GameManager {
    public:
        using ControllerFactory = std::function<Scope<ISceneController>()>;

        void RegisterDefaultControllerFactory(ControllerFactory factory);
        void SetSceneController(Scope<ISceneController> controller);
        ISceneController* GetSceneController() const { return m_ActiveController.get(); }

        void BeginPlay(SceneContext& ctx);
        void Tick(SceneContext& ctx, float deltaTime);
        void EndPlay(SceneContext& ctx);

        bool IsPlaying() const { return m_IsPlaying; }

    private:
        ControllerFactory m_DefaultFactory;
        Scope<ISceneController> m_ActiveController;
        bool m_IsPlaying = false;
    };

}
