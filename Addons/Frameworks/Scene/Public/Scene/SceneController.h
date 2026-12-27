#pragma once

#include <string>
#include <string_view>

namespace Rvelent {

    struct WorldPlayContext;
    using SceneContext = WorldPlayContext;

    /**
     * @brief Abstract per-scene gameplay flow contract.
     */
    class ISceneController {
    public:
        virtual ~ISceneController() = default;

        virtual std::string_view GetName() const = 0;

        virtual void OnSceneStart(WorldPlayContext& /*ctx*/) {}
        virtual void OnSceneTick(WorldPlayContext& /*ctx*/, float /*deltaTime*/) {}
        virtual void OnSceneStop(WorldPlayContext& /*ctx*/) {}
        virtual void OnLevelLoaded(WorldPlayContext& /*ctx*/, const std::string& /*virtualLevelPath*/) {}
    };

}
