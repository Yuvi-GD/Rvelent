#pragma once

#include "Runtime/Engine/Framework/GameModeBase.h"

namespace Rvelent {

    class DefaultGameMode final : public GameModeBase {
    public:
        DefaultGameMode();
        ~DefaultGameMode() override = default;

        std::string_view GetName() const override { return "DefaultGameMode"; }

        void OnBeginPlay(WorldContext& world) override;
        void OnTick(WorldContext& world, float deltaTime) override;
    };

}
