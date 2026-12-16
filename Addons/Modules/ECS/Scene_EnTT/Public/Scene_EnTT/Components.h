#pragma once

#include <cstdint>
#include <string>
#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "Interfaces/Assets/MeshData.h"

namespace Rvelent {

    struct TagComponent {
        std::string tag = "Entity";
    };

    /**
     * @brief Zero-allocation intrusive linked-list hierarchy for EnTT entities.
     * Tracks both firstChild and lastChild for O(1) ordered append/remove.
     */
    struct HierarchyComponent {
        entt::entity parent = entt::null;
        entt::entity firstChild = entt::null;
        entt::entity lastChild = entt::null;
        entt::entity nextSibling = entt::null;
        entt::entity prevSibling = entt::null;
        uint32_t childrenCount = 0;
    };

    struct TransformComponent {
        glm::vec3 position{0.0f, 0.0f, 0.0f};
        glm::vec3 rotationEuler{0.0f, 0.0f, 0.0f}; // Degrees in Z-Up: X=Pitch, Y=Roll, Z=Yaw
        glm::vec3 scale{1.0f, 1.0f, 1.0f};

        glm::mat4 worldMatrix{1.0f};

        // Runtime-only render interpolation state (never serialized to .rlevel).
        glm::vec3 previousPosition{0.0f, 0.0f, 0.0f};
        glm::vec3 previousRotationEuler{0.0f, 0.0f, 0.0f};
        glm::vec3 previousScale{1.0f, 1.0f, 1.0f};
        bool hasPreviousTransform = false;

        glm::mat4 GetLocalMatrix() const {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
            m = glm::rotate(m, glm::radians(rotationEuler.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::rotate(m, glm::radians(rotationEuler.x), glm::vec3(1.0f, 0.0f, 0.0f));
            m = glm::rotate(m, glm::radians(rotationEuler.y), glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::scale(m, scale);
            return m;
        }

        static glm::quat ZUpEulerToQuat(const glm::vec3& eulerDeg) {
            const glm::vec3 r = glm::radians(eulerDeg);
            const glm::quat qz = glm::angleAxis(r.z, glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::quat qx = glm::angleAxis(r.x, glm::vec3(1.0f, 0.0f, 0.0f));
            const glm::quat qy = glm::angleAxis(r.y, glm::vec3(0.0f, 1.0f, 0.0f));
            return qz * qx * qy;
        }

        glm::mat4 GetInterpolatedLocalMatrix(float alpha) const {
            if (!hasPreviousTransform) {
                return GetLocalMatrix();
            }
            const glm::vec3 pos = glm::mix(previousPosition, position, alpha);
            const glm::vec3 scl = glm::mix(previousScale, scale, alpha);
            const glm::quat qPrev = ZUpEulerToQuat(previousRotationEuler);
            const glm::quat qCurr = ZUpEulerToQuat(rotationEuler);
            const glm::quat q = glm::slerp(qPrev, qCurr, alpha);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
            m *= glm::mat4_cast(q);
            return glm::scale(m, scl);
        }

        const glm::mat4& GetWorldMatrix() const { return worldMatrix; }
    };

    struct SceneSettingsComponent {
        std::string controllerName = "DefaultSceneController";
        glm::vec3 skyClearColor{0.085f, 0.095f, 0.125f};
        glm::vec3 gravity{0.0f, 0.0f, -9.81f};
        std::string description;
    };

    struct CameraComponent {
        float fovDegrees = 45.0f;
        float nearClip = 0.1f;
        float farClip = 200.0f;
        bool primary = true;
    };

    struct MeshComponent {
        std::string assetPath = "engine://Meshes/Cube.rmesh";
        MeshType type = MeshType::Static;
        glm::vec4 color{0.20f, 0.62f, 0.96f, 1.0f};
        float metallic = 0.05f;
        float roughness = 0.55f;
        bool visible = true;
    };

    struct LightComponent {
        enum class Type { Directional, Point, Spot };
        Type type = Type::Directional;
        glm::vec3 color{1.0f, 0.96f, 0.90f};
        float intensity = 1.2f;
        float range = 15.0f;
    };

    struct RotatorComponent {
        glm::vec3 angularVelocityDeg{0.0f, 0.0f, 45.0f};
        bool enabled = true;
    };

    struct RigidBodyComponent {
        uint8_t motionType = 2; // 0=Static, 1=Kinematic, 2=Dynamic
        float mass = 1.0f;
        float friction = 0.6f;
        float restitution = 0.0f;
        float linearDamping = 0.0f;
        float angularDamping = 0.0f;
        glm::vec3 centerOfMassOffset{0.0f};
    };

    struct ColliderComponent {
        uint8_t shapeType = 0; // 0=Box, 1=Sphere, 2=Capsule
        glm::vec3 halfExtents{0.5f, 0.5f, 0.5f};
        float radius = 0.5f;
        float halfHeight = 0.5f;
        bool isSensor = false;
    };

}
