#pragma once

#include <string>
#include <string_view>

namespace Rvelent {

    struct SceneContext;

    /**
     * @brief Abstract per-scene gameplay flow contract.
     *
     * Developers may subclass SceneControllerBase for standard startup defaults,
     * implement ISceneController directly for custom game loops, or leave it
     * unset on GameManager and drive systems directly via Layers.
     */
    class ISceneController {
    public:
        virtual ~ISceneController() = default;

        virtual std::string_view GetName() const = 0;

        virtual void OnSceneStart(SceneContext& /*ctx*/) {}
        virtual void OnSceneTick(SceneContext& /*ctx*/, float /*deltaTime*/) {}
        virtual void OnSceneStop(SceneContext& /*ctx*/) {}
        virtual void OnLevelLoaded(SceneContext& /*ctx*/, const std::string& /*virtualLevelPath*/) {}
    };

}
