#pragma once

#include <functional>
#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Framework/IGameMode.h"

namespace Rvelent {

    /**
     * @brief Persistent runtime session manager owning the active IGameMode.
     *
     * Developers may register a factory to instantiate their custom IGameMode
     * automatically on BeginPlay, swap GameModes directly, or bypass it entirely.
     */
    class GameInstance {
    public:
        using GameModeFactory = std::function<Scope<IGameMode>()>;

        void RegisterDefaultGameModeFactory(GameModeFactory factory);
        void SetGameMode(Scope<IGameMode> gameMode);
        IGameMode* GetGameMode() const { return m_ActiveGameMode.get(); }

        void BeginPlay(WorldContext& world);
        void Tick(WorldContext& world, float deltaTime);
        void EndPlay(WorldContext& world);

        bool IsPlaying() const { return m_IsPlaying; }

    private:
        GameModeFactory m_DefaultFactory;
        Scope<IGameMode> m_ActiveGameMode;
        bool m_IsPlaying = false;
    };

}
