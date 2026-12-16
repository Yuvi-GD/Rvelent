#pragma once

#include <cstdint>
#include <glm/glm.hpp>

namespace Rvelent {

    /**
     * @brief Rigid body simulation mode shared across physics backends and world frameworks.
     */
    enum class PhysicsBodyType : uint8_t {
        Static = 0,
        Kinematic,
        Dynamic
    };

    /**
     * @brief Fixed-step simulation settings for a physics solver.
     */
    struct PhysicsStepSettings {
        glm::vec3 gravity{0.0f, 0.0f, -9.81f}; // Z-Up world space
        float fixedTimeStep = 1.0f / 60.0f;
        uint32_t maxSubSteps = 4;
    };

    /**
     * @brief Result of a single physics raycast query.
     */
    struct PhysicsRaycastHit {
        bool hit = false;
        float distance = 0.0f;
        glm::vec3 point{0.0f};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
    };

}
