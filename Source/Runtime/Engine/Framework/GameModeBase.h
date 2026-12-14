#pragma once

#include <string>
#include "Runtime/Interfaces/Framework/IGameMode.h"

namespace Rvelent {

    struct GameModeConfig {
        std::string defaultLevelPath = "content://Levels/Default.rlevel";
        bool ensurePrimaryCamera = true;
    };

    /**
     * @brief Opt-in default GameMode implementation for standalone & PIE play.
     *
     * Subclass to customize spawn rules, player setup, and match lifecycle,
     * or bypass completely with your own IGameMode / Layer implementation.
     */
    class GameModeBase : public IGameMode {
    public:
        explicit GameModeBase(GameModeConfig config = {});
        ~GameModeBase() override = default;

        std::string_view GetName() const override { return "GameModeBase"; }

        void OnBeginPlay(WorldContext& world) override;
        void OnTick(WorldContext& world, float deltaTime) override;
        void OnEndPlay(WorldContext& world) override;

        const GameModeConfig& GetConfig() const { return m_Config; }

    protected:
        bool LoadLevelVirtual(WorldContext& world, const std::string& virtualPath);
        void EnsureDefaultCamera(WorldContext& world);

        GameModeConfig m_Config;
    };

}
