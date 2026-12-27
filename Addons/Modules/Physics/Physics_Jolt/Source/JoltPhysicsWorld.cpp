#include "JoltPhysicsWorld.h"

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <nlohmann/json.hpp>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Render_Diligent/RenderDiligentService.h"

namespace Rvelent {

    namespace {
        static constexpr JPH::ObjectLayer kNonMoving = 0;
        static constexpr JPH::ObjectLayer kMoving = 1;

        namespace BroadLayers { static constexpr JPH::BroadPhaseLayer kNonMoving(0); static constexpr JPH::BroadPhaseLayer kMoving(1); }

        class BroadPhaseMap final : public JPH::BroadPhaseLayerInterface {
        public:
            uint32_t GetNumBroadPhaseLayers() const override { return 2; }
            JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override { return layer == kNonMoving ? BroadLayers::kNonMoving : BroadLayers::kMoving; }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
            const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override { return layer == BroadLayers::kNonMoving ? "NON_MOVING" : "MOVING"; }
#endif
        };

        class ObjectVsBroadPhaseFilter final : public JPH::ObjectVsBroadPhaseLayerFilter {
        public:
            bool ShouldCollide(JPH::ObjectLayer object, JPH::BroadPhaseLayer broad) const override {
                return object == kMoving || broad == BroadLayers::kMoving;
            }
        };

        class ObjectPairFilter final : public JPH::ObjectLayerPairFilter {
        public:
            bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override {
                return a == kMoving || b == kMoving;
            }
        };

        JPH::Vec3 ToJolt(const glm::vec3& v) { return JPH::Vec3(v.x, v.y, v.z); }
        glm::vec3 ToGlm(JPH::Vec3Arg v) { return glm::vec3(v.GetX(), v.GetY(), v.GetZ()); }

        PhysicsBodyId PublicBodyId(const JPH::BodyID& id) {
            return static_cast<PhysicsBodyId>(id.GetIndex() + 1);
        }

        class ContactListener final : public JPH::ContactListener {
        public:
            explicit ContactListener(std::vector<PhysicsContactEvent>* queue, std::mutex* mutex)
                : mQueue(queue), mMutex(mutex) {}

            JPH::ValidateResult OnContactValidate(const JPH::Body&, const JPH::Body&, JPH::RVec3Arg, const JPH::CollideShapeResult&) override {
                return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
            }

            void Record(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold) {
                JPH::Vec3 normal = manifold.mWorldSpaceNormal;
                JPH::RVec3 p = manifold.GetWorldSpaceContactPointOn1(0);
                PhysicsContactEvent ev;
                ev.bodyA = PublicBodyId(a.GetID());
                ev.bodyB = PublicBodyId(b.GetID());
                ev.entityA = static_cast<uint64_t>(a.GetUserData());
                ev.entityB = static_cast<uint64_t>(b.GetUserData());
                ev.point = glm::vec3(static_cast<float>(p.GetX()), static_cast<float>(p.GetY()), static_cast<float>(p.GetZ()));
                ev.normal = glm::vec3(normal.GetX(), normal.GetY(), normal.GetZ());
                ev.isSensor = a.IsSensor() || b.IsSensor();
                std::lock_guard lock(*mMutex);
                mQueue->push_back(ev);
            }

            void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings&) override {
                Record(a, b, manifold);
            }
            void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings&) override {
                Record(a, b, manifold);
            }

        private:
            std::vector<PhysicsContactEvent>* mQueue;
            std::mutex* mMutex;
        };

        static BroadPhaseMap sBroadPhaseMap;
        static ObjectVsBroadPhaseFilter sObjectVsBroadPhase;
        static ObjectPairFilter sObjectPairFilter;
    }

    JoltPhysicsWorld::JoltPhysicsWorld() {
        JPH::RegisterDefaultAllocator();
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();
        m_InitializedGlobals = true;

        const auto cfgPath = VFS::GetEngineRoot() / "Config" / "Addons" / "Physics_Jolt.json";
        std::ifstream in(cfgPath, std::ios::binary);
        if (in) {
            try {
                std::ostringstream ss; ss << in.rdbuf();
                const auto root = nlohmann::json::parse(ss.str());
                if (root.contains("gravity") && root["gravity"].is_array() && root["gravity"].size() >= 3) {
                    m_Gravity = glm::vec3(root["gravity"][0].get<float>(), root["gravity"][1].get<float>(), root["gravity"][2].get<float>());
                }
                if (root.contains("collisionSteps") && root["collisionSteps"].is_number_unsigned()) m_CollisionSteps = root["collisionSteps"].get<uint32_t>();
                if (root.contains("debugDraw") && root["debugDraw"].is_boolean()) m_DebugDraw = root["debugDraw"].get<bool>();
            } catch (...) {}
        }

        m_TempAllocator = new JPH::TempAllocatorImpl(10 * 1024 * 1024);
        m_Jobs = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
                                               std::max(1u, std::thread::hardware_concurrency() > 1 ? std::thread::hardware_concurrency() - 1 : 1u));
        m_System.Init(65536, 0, 65536, 10240, sBroadPhaseMap, sObjectVsBroadPhase, sObjectPairFilter);
        m_System.SetGravity(ToJolt(m_Gravity));

        m_ContactListener = new ContactListener(&m_ContactEvents, &m_ContactMutex);
        m_System.SetContactListener(m_ContactListener);
    }

    JoltPhysicsWorld::~JoltPhysicsWorld() {
        ClearAllBodies();
        m_System.SetContactListener(nullptr);
        delete m_ContactListener;
        m_ContactListener = nullptr;
        delete m_Jobs;
        delete m_TempAllocator;
        if (m_InitializedGlobals) {
            JPH::UnregisterTypes();
            delete JPH::Factory::sInstance;
            JPH::Factory::sInstance = nullptr;
        }
    }

    JPH::Quat JoltPhysicsWorld::JoltRotation(const glm::vec3& eulerDeg) const {
        const glm::vec3 r = glm::radians(eulerDeg);
        JPH::Quat qz = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), r.z);
        JPH::Quat qx = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), r.x);
        JPH::Quat qy = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), r.y);
        return qz * qx * qy;
    }

    glm::vec3 JoltPhysicsWorld::GlmEuler(const JPH::Quat&) const {
        return glm::vec3(0.0f);
    }

    PhysicsBodyId JoltPhysicsWorld::CreateBody(const PhysicsBodyDesc& desc) {
        JPH::RefConst<JPH::Shape> shape;
        if (desc.shapeType == PhysicsShapeType::Sphere) {
            JPH::SphereShapeSettings settings(desc.radius);
            auto result = settings.Create();
            if (result.HasError()) return kInvalidPhysicsBody;
            shape = result.Get();
        } else if (desc.shapeType == PhysicsShapeType::Capsule) {
            JPH::CapsuleShapeSettings settings(desc.halfHeight, desc.radius);
            auto result = settings.Create();
            if (result.HasError()) return kInvalidPhysicsBody;
            shape = result.Get();
        } else {
            JPH::BoxShapeSettings settings(ToJolt(desc.halfExtents));
            auto result = settings.Create();
            if (result.HasError()) return kInvalidPhysicsBody;
            shape = result.Get();
        }

        JPH::EMotionType motion = desc.motionType == PhysicsMotionType::Static ? JPH::EMotionType::Static
                               : desc.motionType == PhysicsMotionType::Kinematic ? JPH::EMotionType::Kinematic
                               : JPH::EMotionType::Dynamic;

        JPH::RefConst<JPH::Shape> finalShape = shape;
        if (glm::length(desc.centerOfMassOffset) > 1e-5f) {
            JPH::OffsetCenterOfMassShapeSettings settings(ToJolt(desc.centerOfMassOffset), shape);
            auto result = settings.Create();
            if (result.HasError()) return kInvalidPhysicsBody;
            finalShape = result.Get();
        }

        JPH::BodyCreationSettings settings(finalShape, JPH::RVec3(desc.position.x, desc.position.y, desc.position.z), JoltRotation(desc.rotationEulerDeg), motion,
                                            desc.isSensor ? kMoving : (motion == JPH::EMotionType::Static ? kNonMoving : kMoving));
        settings.mFriction = desc.friction;
        settings.mRestitution = desc.restitution;
        settings.mLinearDamping = desc.linearDamping;
        settings.mAngularDamping = desc.angularDamping;
        settings.mIsSensor = desc.isSensor;
        settings.mUserData = desc.userEntityId;

        JPH::BodyInterface& bi = m_System.GetBodyInterface();
        JPH::BodyID id = bi.CreateAndAddBody(settings, motion == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
        if (id.IsInvalid()) return kInvalidPhysicsBody;

        const PhysicsBodyId publicId = m_NextBodyId++;
        m_Bodies[publicId] = id;
        m_PublicIds[id] = publicId;
        m_DebugMetadata[publicId] = {desc.shapeType, desc.halfExtents, desc.radius, desc.halfHeight, desc.isSensor, desc.userEntityId};
        m_BroadPhaseOptimized = false;

        if (motion == JPH::EMotionType::Dynamic && desc.mass > 0.0f) {
            JPH::BodyLockWrite lock(m_System.GetBodyLockInterface(), id);
            if (lock.Succeeded()) {
                JPH::Body& body = lock.GetBody();
                JPH::MassProperties mp = finalShape->GetMassProperties();
                mp.ScaleToMass(desc.mass);
                body.GetMotionProperties()->SetInverseMass(mp.mMass > 0.0f ? 1.0f / mp.mMass : 0.0f);
            }
        }
        return publicId;
    }

    void JoltPhysicsWorld::DestroyBody(PhysicsBodyId bodyId) {
        auto it = m_Bodies.find(bodyId);
        if (it == m_Bodies.end()) return;
        JPH::BodyInterface& bi = m_System.GetBodyInterface();
        bi.RemoveBody(it->second);
        bi.DestroyBody(it->second);
        m_PublicIds.erase(it->second);
        m_Bodies.erase(it);
        m_DebugMetadata.erase(bodyId);
        m_BroadPhaseOptimized = false;
    }

    void JoltPhysicsWorld::ClearAllBodies() {
        for (auto& [publicId, bodyId] : m_Bodies) {
            JPH::BodyInterface& bi = m_System.GetBodyInterface();
            bi.RemoveBody(bodyId);
            bi.DestroyBody(bodyId);
        }
        m_Bodies.clear();
        m_PublicIds.clear();
        m_DebugMetadata.clear();
    }

    PhysicsBodyState JoltPhysicsWorld::GetBodyState(PhysicsBodyId bodyId) const {
        PhysicsBodyState out;
        auto it = m_Bodies.find(bodyId);
        if (it == m_Bodies.end()) return out;
        JPH::BodyInterface& bi = const_cast<JPH::PhysicsSystem&>(m_System).GetBodyInterface();
        JPH::RVec3 pos = bi.GetCenterOfMassPosition(it->second);
        JPH::Quat rot = bi.GetRotation(it->second);
        JPH::Vec3 linear = bi.GetLinearVelocity(it->second);
        JPH::Vec3 angular = bi.GetAngularVelocity(it->second);
        JPH::Vec3 euler = rot.GetEulerAngles();
        out.valid = true;
        out.position = glm::vec3(static_cast<float>(pos.GetX()), static_cast<float>(pos.GetY()), static_cast<float>(pos.GetZ()));
        out.rotationEulerDeg = glm::degrees(glm::vec3(euler.GetX(), euler.GetY(), euler.GetZ()));
        out.linearVelocity = ToGlm(linear);
        out.angularVelocity = ToGlm(angular);
        out.centerOfMassWorld = out.position;
        out.isSleeping = !bi.IsActive(it->second);
        return out;
    }

    void JoltPhysicsWorld::SetBodyTransform(PhysicsBodyId bodyId, const glm::vec3& position, const glm::vec3& rotationEulerDeg) {
        auto it = m_Bodies.find(bodyId); if (it == m_Bodies.end()) return;
        m_System.GetBodyInterface().SetPositionAndRotation(it->second, JPH::RVec3(position.x, position.y, position.z), JoltRotation(rotationEulerDeg), JPH::EActivation::Activate);
    }

    void JoltPhysicsWorld::SetBodyVelocity(PhysicsBodyId bodyId, const glm::vec3& linearVelocity, const glm::vec3& angularVelocity) {
        auto it = m_Bodies.find(bodyId); if (it == m_Bodies.end()) return;
        m_System.GetBodyInterface().SetLinearAndAngularVelocity(it->second, ToJolt(linearVelocity), ToJolt(angularVelocity));
    }

    void JoltPhysicsWorld::AddForce(PhysicsBodyId bodyId, const glm::vec3& force) { auto it=m_Bodies.find(bodyId); if(it!=m_Bodies.end()) m_System.GetBodyInterface().AddForce(it->second, ToJolt(force)); }
    void JoltPhysicsWorld::AddForceAtPosition(PhysicsBodyId bodyId, const glm::vec3& force, const glm::vec3& worldPoint) { auto it=m_Bodies.find(bodyId); if(it!=m_Bodies.end()) m_System.GetBodyInterface().AddForce(it->second, ToJolt(force), JPH::RVec3(worldPoint.x,worldPoint.y,worldPoint.z)); }
    void JoltPhysicsWorld::AddImpulse(PhysicsBodyId bodyId, const glm::vec3& impulse) { auto it=m_Bodies.find(bodyId); if(it!=m_Bodies.end()) m_System.GetBodyInterface().AddImpulse(it->second, ToJolt(impulse)); }
    void JoltPhysicsWorld::AddTorque(PhysicsBodyId bodyId, const glm::vec3& torque) { auto it=m_Bodies.find(bodyId); if(it!=m_Bodies.end()) m_System.GetBodyInterface().AddTorque(it->second, ToJolt(torque)); }
    glm::vec3 JoltPhysicsWorld::GetPointVelocity(PhysicsBodyId bodyId, const glm::vec3& worldPoint) const { auto it=m_Bodies.find(bodyId); if(it==m_Bodies.end()) return {}; JPH::BodyInterface& bi = const_cast<JPH::PhysicsSystem&>(m_System).GetBodyInterface(); return ToGlm(bi.GetPointVelocity(it->second,JPH::RVec3(worldPoint.x,worldPoint.y,worldPoint.z))); }

    void JoltPhysicsWorld::SetGravity(const glm::vec3& gravity) { m_Gravity=gravity; m_System.SetGravity(ToJolt(gravity)); }
    glm::vec3 JoltPhysicsWorld::GetGravity() const { return m_Gravity; }
    void JoltPhysicsWorld::SetCollisionSteps(uint32_t steps) { m_CollisionSteps = std::max(1u, steps); }

    void JoltPhysicsWorld::Step(float fixedDeltaTime) {
        if (!m_BroadPhaseOptimized) {
            m_System.OptimizeBroadPhase();
            m_BroadPhaseOptimized = true;
        }
        m_System.Update(fixedDeltaTime, std::max(1u, m_CollisionSteps), m_TempAllocator, m_Jobs);
    }

    std::vector<PhysicsContactEvent> JoltPhysicsWorld::DrainContactEvents() {
        std::lock_guard lock(m_ContactMutex);
        std::vector<PhysicsContactEvent> out;
        out.swap(m_ContactEvents);
        return out;
    }

    PhysicsRaycastHit JoltPhysicsWorld::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, PhysicsBodyId ignoreBodyId) const {
        PhysicsRaycastHit out;
        JPH::RayCastResult hit;
        JPH::RRayCast ray(JPH::RVec3(origin.x, origin.y, origin.z), ToJolt(glm::normalize(direction) * maxDistance));
        bool collided = false;
        if (ignoreBodyId == kInvalidPhysicsBody) {
            collided = m_System.GetNarrowPhaseQuery().CastRay(ray, hit);
        } else {
            const auto ignoreIt = m_Bodies.find(ignoreBodyId);
            if (ignoreIt == m_Bodies.end()) {
                collided = m_System.GetNarrowPhaseQuery().CastRay(ray, hit);
            } else {
                JPH::IgnoreSingleBodyFilter filter(ignoreIt->second);
                collided = m_System.GetNarrowPhaseQuery().CastRay(ray, hit,
                    JPH::BroadPhaseLayerFilter(), JPH::ObjectLayerFilter(), filter);
            }
        }
        if (!collided) return out;
        const JPH::BodyID bodyId = hit.mBodyID;
        const auto publicIt = m_PublicIds.find(bodyId);
        if (publicIt == m_PublicIds.end()) return out;
        out.hit = true;
        out.bodyId = publicIt->second;
        auto meta = m_DebugMetadata.find(out.bodyId);
        if (meta != m_DebugMetadata.end()) out.entityId = meta->second.entityId;
        out.fraction = hit.mFraction;
        out.distance = hit.mFraction * maxDistance;
        glm::vec3 dir = glm::normalize(direction);
        out.position = origin + dir * out.distance;
        out.normal = -dir;
        return out;
    }

    uint32_t JoltPhysicsWorld::GetBodyCount() const { return static_cast<uint32_t>(m_Bodies.size()); }
    void JoltPhysicsWorld::SetDebugDrawEnabled(bool enabled) { m_DebugDraw=enabled; }
    bool JoltPhysicsWorld::IsDebugDrawEnabled() const { return m_DebugDraw; }
    void JoltPhysicsWorld::DrawDebugBodies(void* renderService) {
        auto* render = static_cast<IRenderDiligentService*>(renderService);
        constexpr glm::vec4 kColliderColor{0.15f, 1.0f, 0.35f, 0.75f};
        for (const auto& [publicId, meta] : m_DebugMetadata) {
            const PhysicsBodyState state = GetBodyState(publicId);
            if (!state.valid) continue;
            if (meta.shapeType == PhysicsShapeType::Sphere) {
                render->DrawWireSphere(state.position, meta.radius, kColliderColor, 12);
            } else if (meta.shapeType == PhysicsShapeType::Capsule) {
                render->DrawWireSphere(state.position, meta.radius, kColliderColor, 12);
                render->DrawLine(state.position + glm::vec3(0,0,-meta.halfHeight), state.position + glm::vec3(0,0,meta.halfHeight), kColliderColor);
            } else {
                render->DrawBox(state.position, meta.halfExtents, kColliderColor);
            }
        }
    }

}
