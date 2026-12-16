#pragma once

#include <vector>
#include <glm/glm.hpp>

namespace Rvelent {

    /**
     * @brief Navmesh agent dimensions used when querying paths.
     */
    struct NavigationAgentSettings {
        float radius = 0.35f;
        float height = 1.8f;
        float maxSpeed = 4.0f;
        float maxClimbSlopeDegrees = 45.0f;
    };

    /**
     * @brief Start/end query for a navigation path request (Z-Up world space).
     */
    struct NavigationPathRequest {
        glm::vec3 start{0.0f};
        glm::vec3 end{0.0f};
    };

    /**
     * @brief Result of a pathfinding query.
     */
    struct NavigationPath {
        std::vector<glm::vec3> points;
        bool complete = false;
    };

}
