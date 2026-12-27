#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>

#include <mutex>
#include <unordered_map>
#include <vector>

#include "Physics_Jolt/PhysicsWorld.h"

namespace Rvelent {

    class JoltPhysicsWorld final : public IPhysicsWorld {
    public:
        JoltPhysicsWorld();
        ~JoltPhysicsWorld() override;

        PhysicsBodyId CreateBody(const PhysicsBodyDesc& desc) override;
        void DestroyBody(PhysicsBodyId bodyId) override;
        void ClearAllBodies() override;
        PhysicsBodyState GetBodyState(PhysicsBodyId bodyId) const override;
        void SetBodyTransform(PhysicsBodyId bodyId, const glm::vec3& position, const glm::vec3& rotationEulerDeg) override;
        void SetBodyVelocity(PhysicsBodyId bodyId, const glm::vec3& linearVelocity, const glm::vec3& angularVelocity) override;
        void AddForce(PhysicsBodyId bodyId, const glm::vec3& force) override;
        void AddForceAtPosition(PhysicsBodyId bodyId, const glm::vec3& force, const glm::vec3& worldPoint) override;
        void AddImpulse(PhysicsBodyId bodyId, const glm::vec3& impulse) override;
        void AddTorque(PhysicsBodyId bodyId, const glm::vec3& torque) override;
        glm::vec3 GetPointVelocity(PhysicsBodyId bodyId, const glm::vec3& worldPoint) const override;
        PhysicsRaycastHit Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance,
                                  PhysicsBodyId ignoreBodyId = kInvalidPhysicsBody) const override;
        void SetGravity(const glm::vec3& gravity) override;
        glm::vec3 GetGravity() const override;
        void Step(float fixedDeltaTime) override;
        uint32_t GetBodyCount() const override;
        void SetDebugDrawEnabled(bool enabled) override;
        bool IsDebugDrawEnabled() const override;
        void SetCollisionSteps(uint32_t steps);

        void DrawDebugBodies(void* renderService);
        std::vector<PhysicsContactEvent> DrainContactEvents();

    private:
        struct DebugMetadata {
            PhysicsShapeType shapeType = PhysicsShapeType::Box;
            glm::vec3 halfExtents{0.5f};
            float radius = 0.5f;
            float halfHeight = 0.5f;
            bool isSensor = false;
            uint64_t entityId = 0;
        };

        JPH::PhysicsSystem m_System;
        JPH::TempAllocatorImpl* m_TempAllocator = nullptr;
        JPH::JobSystemThreadPool* m_Jobs = nullptr;
        bool m_InitializedGlobals = false;
        bool m_BroadPhaseOptimized = false;
        bool m_DebugDraw = false;
        uint32_t m_CollisionSteps = 1;
        glm::vec3 m_Gravity{0.0f, 0.0f, -9.81f};
        PhysicsBodyId m_NextBodyId = 1;
        std::unordered_map<PhysicsBodyId, JPH::BodyID> m_Bodies;
        struct BodyIdHasher {
            size_t operator()(const JPH::BodyID& id) const { return id.GetIndexAndSequenceNumber(); }
        };
        std::unordered_map<JPH::BodyID, PhysicsBodyId, BodyIdHasher> m_PublicIds;
        std::unordered_map<PhysicsBodyId, DebugMetadata> m_DebugMetadata;
        std::mutex m_ContactMutex;
        std::vector<PhysicsContactEvent> m_ContactEvents;
        JPH::ContactListener* m_ContactListener = nullptr;

        JPH::Quat JoltRotation(const glm::vec3& eulerDeg) const;
        glm::vec3 GlmEuler(const JPH::Quat& q) const;
    };

}
