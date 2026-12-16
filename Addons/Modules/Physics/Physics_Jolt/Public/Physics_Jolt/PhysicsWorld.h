#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "Kernel/InterfaceId.h"

namespace Rvelent {

    using PhysicsBodyId = uint64_t;
    inline constexpr PhysicsBodyId kInvalidPhysicsBody = 0;

    enum class PhysicsMotionType : uint8_t { Static = 0, Kinematic, Dynamic };
    enum class PhysicsShapeType : uint8_t { Box = 0, Sphere, Capsule };

    struct PhysicsBodyDesc {
        PhysicsMotionType motionType = PhysicsMotionType::Dynamic;
        PhysicsShapeType shapeType = PhysicsShapeType::Box;
        glm::vec3 position{0.0f, 0.0f, 0.0f};
        glm::vec3 rotationEulerDeg{0.0f, 0.0f, 0.0f};
        glm::vec3 halfExtents{0.5f, 0.5f, 0.5f};
        float radius = 0.5f;
        float halfHeight = 0.5f;
        float mass = 1.0f;
        float friction = 0.6f;
        float restitution = 0.0f;
        float linearDamping = 0.0f;
        float angularDamping = 0.0f;
        glm::vec3 centerOfMassOffset{0.0f, 0.0f, 0.0f};
        bool isSensor = false;
        uint64_t userEntityId = 0;
    };

    struct PhysicsBodyState {
        bool valid = false;
        glm::vec3 position{0.0f};
        glm::vec3 rotationEulerDeg{0.0f};
        glm::vec3 linearVelocity{0.0f};
        glm::vec3 angularVelocity{0.0f};
        glm::vec3 centerOfMassWorld{0.0f};
        bool isSleeping = false;
    };

    struct PhysicsRaycastHit {
        bool hit = false;
        PhysicsBodyId bodyId = kInvalidPhysicsBody;
        uint64_t entityId = 0;
        float distance = 0.0f;
        float fraction = 0.0f;
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
    };

    struct PhysicsContactEvent {
        PhysicsBodyId bodyA = kInvalidPhysicsBody;
        PhysicsBodyId bodyB = kInvalidPhysicsBody;
        uint64_t entityA = 0;
        uint64_t entityB = 0;
        glm::vec3 point{0.0f};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
        bool isSensor = false;
    };

    class IPhysicsWorld {
    public:
        RV_INTERFACE_NAME(IPhysicsWorld)
        virtual ~IPhysicsWorld() = default;

        virtual PhysicsBodyId CreateBody(const PhysicsBodyDesc& desc) = 0;
        virtual void DestroyBody(PhysicsBodyId bodyId) = 0;
        virtual void ClearAllBodies() = 0;
        virtual PhysicsBodyState GetBodyState(PhysicsBodyId bodyId) const = 0;
        virtual void SetBodyTransform(PhysicsBodyId bodyId, const glm::vec3& position, const glm::vec3& rotationEulerDeg) = 0;
        virtual void SetBodyVelocity(PhysicsBodyId bodyId, const glm::vec3& linearVelocity, const glm::vec3& angularVelocity) = 0;
        virtual void AddForce(PhysicsBodyId bodyId, const glm::vec3& force) = 0;
        virtual void AddForceAtPosition(PhysicsBodyId bodyId, const glm::vec3& force, const glm::vec3& worldPoint) = 0;
        virtual void AddImpulse(PhysicsBodyId bodyId, const glm::vec3& impulse) = 0;
        virtual void AddTorque(PhysicsBodyId bodyId, const glm::vec3& torque) = 0;
        virtual glm::vec3 GetPointVelocity(PhysicsBodyId bodyId, const glm::vec3& worldPoint) const = 0;
        virtual PhysicsRaycastHit Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance,
                                          PhysicsBodyId ignoreBodyId = kInvalidPhysicsBody) const = 0;
        virtual void SetGravity(const glm::vec3& gravity) = 0;
        virtual glm::vec3 GetGravity() const = 0;
        virtual void Step(float fixedDeltaTime) = 0;
        virtual uint32_t GetBodyCount() const = 0;
        virtual void SetDebugDrawEnabled(bool enabled) = 0;
        virtual bool IsDebugDrawEnabled() const = 0;
    };

}
