#pragma once

#include <string>
#include <string_view>

namespace Rvelent {

    struct WorldContext;

    /**
     * @brief Abstract gameplay rules & session flow contract.
     *
     * Developers can either inherit from GameModeBase for standard level-boot
     * defaults, implement IGameMode directly for custom architectures, or leave
     * it unset on GameInstance and drive systems via custom Layers.
     */
    class IGameMode {
    public:
        virtual ~IGameMode() = default;

        virtual std::string_view GetName() const = 0;

        virtual void OnBeginPlay(WorldContext& /*world*/) {}
        virtual void OnTick(WorldContext& /*world*/, float /*deltaTime*/) {}
        virtual void OnEndPlay(WorldContext& /*world*/) {}
        virtual void OnLevelLoaded(WorldContext& /*world*/, const std::string& /*virtualLevelPath*/) {}
    };

}
