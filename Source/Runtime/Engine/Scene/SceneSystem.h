#pragma once

namespace Rvelent {

    class Scene;

    /**
     * @brief Core ECS Systems that drive component behaviors and hierarchy transforms.
     */
    class SceneSystem {
    public:
        static void Update(Scene& scene, float deltaTime, bool isPlaying = true);
        static void UpdateWorldTransforms(Scene& scene);
    };

}
