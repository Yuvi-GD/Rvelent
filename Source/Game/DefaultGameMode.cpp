#include "Game/DefaultGameMode.h"
#include "Runtime/Core/Diagnostics/Log.h"

namespace Rvelent {

    DefaultGameMode::DefaultGameMode()
        : GameModeBase(GameModeConfig{
              .defaultLevelPath = "content://Levels/Default.rlevel",
              .ensurePrimaryCamera = true,
          }) {}

    void DefaultGameMode::OnBeginPlay(WorldContext& world) {
        GameModeBase::OnBeginPlay(world);
        RV_INFO("DefaultGameMode active");
    }

    void DefaultGameMode::OnTick(WorldContext& world, float deltaTime) {
        GameModeBase::OnTick(world, deltaTime);
    }

}
