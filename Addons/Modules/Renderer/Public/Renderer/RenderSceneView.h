#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>

namespace Rvelent {

    struct RenderCameraData {
        glm::vec3 position{0.0f, -6.2f, 2.8f};
        glm::vec3 rotationEuler{-16.0f, 0.0f, 90.0f};
        float fovDegrees = 45.0f;
        float nearClip = 0.1f;
        float farClip = 200.0f;
    };

    struct RenderLightData {
        uint8_t type = 0; // 0 = Directional, 1 = Point, 2 = Spot
        glm::vec3 rotationEuler{32.0f, 0.0f, 40.0f};
        glm::vec3 position{0.0f, 0.0f, 4.0f};
        glm::vec3 color{1.0f, 0.96f, 0.90f};
        float intensity = 1.2f;
        float range = 15.0f;
    };

    struct RenderMeshItem {
        std::string assetPath;
        glm::vec4 color{0.20f, 0.62f, 0.96f, 1.0f};
        float metallic = 0.05f;
        float roughness = 0.55f;
        glm::mat4 worldMatrix{1.0f};
    };

    /**
     * @brief Backend-agnostic frame snapshot consumed by IRenderer implementations.
     */
    struct RenderSceneView {
        glm::vec3 skyClearColor{0.085f, 0.095f, 0.125f};
        bool hasCamera = false;
        RenderCameraData camera;
        std::vector<RenderLightData> lights;
        std::vector<RenderMeshItem> meshes;
    };

}
