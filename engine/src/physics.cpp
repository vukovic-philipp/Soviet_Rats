#include <spaghetti/physics.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <thread>

#include "renderer/model.hpp"

#include <Jolt/Jolt.h>
#include "Jolt/Physics/Character/CharacterVirtual.h"
#include "Jolt/Physics/Collision/Shape/CapsuleShape.h"
#include "Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h"
#include "Jolt/Core/Factory.h"
#include "Jolt/RegisterTypes.h"
#include "Jolt/Physics/Collision/ObjectLayer.h"
#include "Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h"
#include "Jolt/Core/JobSystemThreadPool.h"
#include "Jolt/Core/TempAllocator.h"
#include "Jolt/Physics/PhysicsSettings.h"
#include "Jolt/Physics/PhysicsSystem.h"
#include "Jolt/Physics/Body/BodyCreationSettings.h"
#include "Jolt/Physics/Collision/Shape/BoxShape.h"
#include "Jolt/Physics/Collision/Shape/MeshShape.h"
#include "Jolt/Physics/Collision/ContactListener.h"
#include "Jolt/Physics/Body/BodyFilter.h"
#include "Jolt/Physics/Collision/Shape/StaticCompoundShape.h"
#include "Jolt/Physics/Collision/RayCast.h"
#include "Jolt/Physics/Collision/CastResult.h"
#include "Jolt/Physics/Collision/NarrowPhaseQuery.h"
#include "Jolt/Physics/Body/BodyLock.h"
#include "Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h"
#include "Jolt/Physics/Collision/Shape/ScaledShape.h"
#include "Jolt/Physics/Vehicle/VehicleConstraint.h"
#include "Jolt/Physics/Vehicle/WheeledVehicleController.h"
#include "Jolt/Physics/Vehicle/TrackedVehicleController.h"

JPH_SUPPRESS_WARNINGS

namespace spaghetti::physics {

    namespace { namespace L { constexpr JPH::ObjectLayer STATIC = 0, MOVING = 1; } }

    struct BPMap final : JPH::BroadPhaseLayerInterface {
        JPH::uint GetNumBroadPhaseLayers() const override { return 2;}
        JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer l) const override {
            return JPH::BroadPhaseLayer(1);
        }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
        const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override {
            switch ((JPH::BroadPhaseLayer::Type)layer) {
                case (JPH::BroadPhaseLayer::Type)L::STATIC: return "STATIC";
                case (JPH::BroadPhaseLayer::Type)L::MOVING: return "MOVING";
                default: return "INVALID";
            }
        }
#endif
    };

    struct ObjVsBP final : JPH::ObjectVsBroadPhaseLayerFilter {
        bool ShouldCollide(JPH::ObjectLayer o, JPH::BroadPhaseLayer bp) const override {
            return o == L::MOVING || bp == JPH::BroadPhaseLayer(L::MOVING);
        }
    };

    struct ObjPair final : JPH::ObjectLayerPairFilter {
        bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override {
            return a == L::MOVING || b == L::MOVING;
        }   // static never hits static
    };


    // Jolt calls this from worker threads while stepping, hence the mutex.
    struct Contacts final : JPH::ContactListener {
        std::mutex mtx;
        std::vector<Contact> events;
        std::vector<Impact> impacts;
        float impact_speed = 1e9f;
        void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& m,
                            JPH::ContactSettings&) override {
            std::lock_guard<std::mutex> lock(mtx);
            events.push_back({uint32_t(a.GetUserData()), uint32_t(b.GetUserData())});
            if (!(a.IsDynamic() && b.IsStatic()) && !(b.IsDynamic() && a.IsStatic())) return;
            const JPH::Body& mover = a.IsDynamic() ? a : b;
            const JPH::Vec3 n = a.IsDynamic() ? m.mWorldSpaceNormal : -m.mWorldSpaceNormal;   // points from a to b
            // the point of the manifold that comes in fastest
            JPH::RVec3 at = m.GetWorldSpaceContactPointOn1(0);
            for (JPH::uint i = 1; i < m.mRelativeContactPointsOn1.size(); i++) {
                const JPH::RVec3 p = m.GetWorldSpaceContactPointOn1(i);
                if (mover.GetPointVelocity(p).Dot(n) > mover.GetPointVelocity(at).Dot(n)) at = p;
            }
            const JPH::Vec3 v = mover.GetPointVelocity(at);
            if (v.Dot(n) < impact_speed) return;
            impacts.push_back({mover.GetID().GetIndexAndSequenceNumber(), (a.IsDynamic() ? b : a).GetID().GetIndexAndSequenceNumber(),
                               {float(at.GetX()), float(at.GetY()), float(at.GetZ())}, {v.GetX(), v.GetY(), v.GetZ()}, {n.GetX(), n.GetY(), n.GetZ()}});
        }
    };

    struct Impl {
        JPH::TempAllocatorImplWithMallocFallback temp{16 * 1024 * 1024};
        JPH::JobSystemThreadPool jobs{
            JPH::cMaxPhysicsJobs,
            JPH::cMaxPhysicsBarriers,
            std::max(1, std::min(4, int(std::thread::hardware_concurrency()) - 1))};
        BPMap bp;
        ObjVsBP ovb;
        ObjPair opf;
        Contacts contacts;
        std::unordered_map<const CollisionMesh*, JPH::ShapeRefC> mesh_shapes;
        JPH::PhysicsSystem sys;
    };

    // Reports the first touch between a character and a body into the shared contact queue, as
    // {character user value, body user value}. CharacterVirtual only calls OnContactAdded when a contact
    // begins (it tracks them across updates), so no extra de-duplication is needed here.
    struct CharContacts final : JPH::CharacterContactListener {
        Contacts* queue = nullptr;
        JPH::PhysicsSystem* sys = nullptr;
        uint32_t user = 0;
        void OnContactAdded(const JPH::CharacterVirtual*, const JPH::CharacterContact& c,
                            JPH::CharacterContactSettings&) override {
            const uint32_t other = uint32_t(sys->GetBodyInterfaceNoLock().GetUserData(c.mBodyB));
            std::lock_guard<std::mutex> lock(queue->mtx);
            queue->events.push_back({user, other});
        }
    };

    struct CharImpl {
        CharContacts listener;   // the character keeps a raw pointer to it, so it must outlive `ch`
        JPH::Ref<JPH::CharacterVirtual> ch;
    };

    namespace { int g_worlds = 0; }

    bool world_create(World* w, const WorldConfig& conf) {
        if (g_worlds++ == 0) {
            JPH::RegisterDefaultAllocator();
            JPH::Factory::sInstance = new JPH::Factory();
            JPH::RegisterTypes();
        }

        w->impl = new Impl();
        w->impl->sys.Init(conf.max_bodies, 0, conf.max_bodies, conf.max_bodies, w->impl->bp,
            w->impl->ovb, w->impl->opf);
        w->impl->sys.SetGravity(JPH::Vec3(conf.gravity.x, conf.gravity.y, conf.gravity.z));
        w->impl->sys.SetContactListener(&w->impl->contacts);

        return true;
    }

    void world_step(World* w, float dt) {
        w->impl->sys.Update(dt, 1, &w->impl->temp, &w->impl->jobs);
    }

    void world_destroy(World* w) {
        delete w->impl;
        w->impl = nullptr;
        if (--g_worlds == 0) {
            JPH::UnregisterTypes();
            delete JPH::Factory::sInstance;
            JPH::Factory::sInstance = nullptr;
        }
    }

    uint32_t body_create_box(World* w, glm::vec3 pos, glm::vec3 half_extents, BodyType type) {
        JPH::BoxShapeSettings ShapeS(JPH::Vec3(half_extents.x, half_extents.y, half_extents.z));
        ShapeS.SetEmbedded();
        JPH::ShapeRefC shape = ShapeS.Create().Get();
        JPH::BodyCreationSettings bcs(shape, JPH::RVec3(pos.x, pos.y, pos.z), JPH::Quat::sIdentity(),
            type == BodyType::Static ? JPH::EMotionType::Static
          : type == BodyType::Kinematic ? JPH::EMotionType::Kinematic
                                        : JPH::EMotionType::Dynamic,
            type == BodyType::Static ? L::STATIC : L::MOVING);
        JPH::BodyID id = w->impl->sys.GetBodyInterface().CreateAndAddBody(bcs, JPH::EActivation::Activate);
        return id.GetIndexAndSequenceNumber();
    }

    uint32_t body_create_from_mesh(World* w, const glm::vec3* positions, size_t stride_bytes, uint32_t vertex_count,
                                   const uint32_t* indices, uint32_t index_count,
                                   glm::vec3 pos, glm::quat rot, BodyType type, float scale,
                                   float friction, uint32_t user) {
        if (type == BodyType::Dynamic) {
            SDL_Log("body_create_from_mesh: mesh bodies must be Static or Kinematic");
            return INVALID_BODY;
        }
        if (!positions || !indices || vertex_count == 0 || index_count < 3 || index_count % 3 != 0 || stride_bytes < sizeof(glm::vec3)) {
            SDL_Log("body_create_from_mesh: invalid mesh data");
            return INVALID_BODY;
        }

        JPH::VertexList verts;
        verts.reserve(vertex_count);
        const auto* base = reinterpret_cast<const uint8_t*>(positions);
        for (uint32_t i = 0; i < vertex_count; i++) {
            const glm::vec3 p = *reinterpret_cast<const glm::vec3*>(base + i * stride_bytes) * scale;
            verts.push_back(JPH::Float3(p.x, p.y, p.z));
        }
        JPH::IndexedTriangleList tris;
        tris.reserve(index_count / 3);
        for (uint32_t i = 0; i < index_count; i += 3) {
            if (indices[i] >= vertex_count || indices[i + 1] >= vertex_count || indices[i + 2] >= vertex_count) {
                SDL_Log("body_create_from_mesh: index out of range");
                return INVALID_BODY;
            }
            tris.push_back(JPH::IndexedTriangle(indices[i], indices[i + 1], indices[i + 2]));
        }

        JPH::MeshShapeSettings shape_settings(std::move(verts), std::move(tris));
        shape_settings.SetEmbedded();
        JPH::ShapeSettings::ShapeResult result = shape_settings.Create();
        if (result.HasError()) {
            SDL_Log("body_create_from_mesh: %s", result.GetError().c_str());
            return INVALID_BODY;
        }

        JPH::BodyCreationSettings bcs(result.Get(), JPH::RVec3(pos.x, pos.y, pos.z),
            JPH::Quat(rot.x, rot.y, rot.z, rot.w),
            type == BodyType::Static ? JPH::EMotionType::Static : JPH::EMotionType::Kinematic,
            type == BodyType::Static ? L::STATIC : L::MOVING);
        bcs.mFriction = friction;
        bcs.mUserData = user;
        JPH::BodyID id = w->impl->sys.GetBodyInterface().CreateAndAddBody(bcs, JPH::EActivation::Activate);
        if (id.IsInvalid()) {
            SDL_Log("body_create_from_mesh: body creation failed (out of bodies?)");
            return INVALID_BODY;
        }
        return id.GetIndexAndSequenceNumber();
    }

    bool collision_mesh_load(CollisionMesh* out, const char* path) {
        model::MeshData md{};
        if (!model::model_load(&md, path)) return false;
        out->verts.resize(md.vcount);
        for (uint32_t i = 0; i < md.vcount; i++) out->verts[i] = md.verts[i].pos;
        out->indices.assign(md.idx, md.idx + md.icount);
        model::model_free(&md);
        return true;
    }

    uint32_t body_create_mesh(World* w, const MeshBodyDesc& d) {
        if (d.type == Dynamic || !d.mesh || d.mesh->indices.empty()) {
            SDL_Log("body_create_mesh: needs a mesh and a Static or Kinematic body");
            return INVALID_BODY;
        }
        JPH::ShapeRefC& shape = w->impl->mesh_shapes[d.mesh];
        if (!shape) {
            JPH::VertexList verts;
            verts.reserve(d.mesh->verts.size());
            for (const glm::vec3& v : d.mesh->verts) verts.push_back(JPH::Float3(v.x, v.y, v.z));
            JPH::IndexedTriangleList tris;
            tris.reserve(d.mesh->indices.size() / 3);
            for (size_t i = 0; i + 2 < d.mesh->indices.size(); i += 3)
                tris.push_back(JPH::IndexedTriangle(d.mesh->indices[i], d.mesh->indices[i + 1], d.mesh->indices[i + 2]));
            JPH::MeshShapeSettings settings(std::move(verts), std::move(tris));
            settings.SetEmbedded();
            const JPH::ShapeSettings::ShapeResult result = settings.Create();
            if (result.HasError()) { SDL_Log("body_create_mesh: %s", result.GetError().c_str()); return INVALID_BODY; }
            shape = result.Get();
        }
        JPH::ShapeRefC used = shape;
        if (std::fabs(d.scale - 1.0f) > 1e-4f) used = new JPH::ScaledShape(shape, JPH::Vec3::sReplicate(d.scale));
        JPH::BodyCreationSettings bcs(used, JPH::RVec3(d.pos.x, d.pos.y, d.pos.z),
            JPH::Quat(d.rot.x, d.rot.y, d.rot.z, d.rot.w).Normalized(),
            d.type == Static ? JPH::EMotionType::Static : JPH::EMotionType::Kinematic,
            d.type == Static ? L::STATIC : L::MOVING);
        bcs.mFriction = d.friction;
        bcs.mUserData = d.user;
        const JPH::BodyID id = w->impl->sys.GetBodyInterface().CreateAndAddBody(bcs, JPH::EActivation::Activate);
        if (id.IsInvalid()) { SDL_Log("body_create_mesh: out of bodies"); return INVALID_BODY; }
        return id.GetIndexAndSequenceNumber();
    }

    void body_set_friction(World* w, uint32_t handle, float friction) {
        w->impl->sys.GetBodyInterface().SetFriction(JPH::BodyID(handle), friction);
    }

    void body_destroy(World* w, uint32_t handle) {
        JPH::BodyID id(handle);
        auto& bi = w->impl->sys.GetBodyInterface();
        bi.RemoveBody(id);
        bi.DestroyBody(id);
    }

    void body_set_transform(World* w, uint32_t handle, glm::vec3 pos, glm::quat rot) {
        JPH::BodyID id(handle);
        w->impl->sys.GetBodyInterface().SetPositionAndRotation(
            id, JPH::RVec3(pos.x, pos.y, pos.z), JPH::Quat(rot.x, rot.y, rot.z, rot.w),
            JPH::EActivation::Activate);
    }

    void body_get_transform(World* w, uint32_t handle, glm::vec3* pos, glm::quat* rot) {
        JPH::BodyID id(handle);
        auto& bi = w->impl->sys.GetBodyInterface();
        JPH::RVec3 p = bi.GetPosition(id);
        JPH::Quat  q = bi.GetRotation(id);
        *pos = { p.GetX(), p.GetY(), p.GetZ() };
        *rot = glm::quat(q.GetW(), q.GetX(), q.GetY(), q.GetZ());
    }

    void body_set_continuous(World* w, uint32_t handle, bool enabled) {
        w->impl->sys.GetBodyInterface().SetMotionQuality(
            JPH::BodyID(handle), enabled ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
    }

    void body_set_user(World* w, uint32_t handle, uint32_t user) {
        w->impl->sys.GetBodyInterface().SetUserData(JPH::BodyID(handle), user);
    }

    void world_take_contacts(World* w, std::vector<Contact>* out) {
        std::lock_guard<std::mutex> lock(w->impl->contacts.mtx);
        out->insert(out->end(), w->impl->contacts.events.begin(), w->impl->contacts.events.end());
        w->impl->contacts.events.clear();
    }

    void world_take_impacts(World* w, std::vector<Impact>* out) {
        std::lock_guard<std::mutex> lock(w->impl->contacts.mtx);
        out->insert(out->end(), w->impl->contacts.impacts.begin(), w->impl->contacts.impacts.end());
        w->impl->contacts.impacts.clear();
    }

    void world_set_impact_speed(World* w, float min_closing_speed) { w->impl->contacts.impact_speed = min_closing_speed; }

    void body_set_velocity(World* w, uint32_t handle, glm::vec3 v) {
        JPH::BodyID id(handle);
        w->impl->sys.GetBodyInterface().SetLinearVelocity(id, JPH::Vec3(v.x, v.y, v.z));
    }

    void character_create(World* w, Character* c, glm::vec3 pos, float radius, float height) {
        JPH::CharacterVirtualSettings s;
        s.mShape = JPH::RotatedTranslatedShapeSettings(
            JPH::Vec3(0, height * 0.05f, 0),
            JPH::Quat::sIdentity(),
            new JPH::CapsuleShape(height * 0.5f - radius, radius)).Create().Get();
        s.mUp = JPH::Vec3::sAxisY();
        s.mMaxSlopeAngle = JPH::DegreesToRadians(45.0f);
        s.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -radius);
        c->impl = new CharImpl();
        c->impl->listener.queue = &w->impl->contacts;
        c->impl->listener.sys = &w->impl->sys;
        c->impl->ch = new JPH::CharacterVirtual(&s, JPH::RVec3(pos.x, pos.y, pos.z),
                                                JPH::Quat::sIdentity(), 0, &w->impl->sys);
        c->impl->ch->SetListener(&c->impl->listener);
    }

    void body_move_kinematic(World* w, uint32_t handle, glm::vec3 pos, glm::quat rot, float dt) {
        w->impl->sys.GetBodyInterface().MoveKinematic(
            JPH::BodyID(handle), JPH::RVec3(pos.x, pos.y, pos.z), JPH::Quat(rot.x, rot.y, rot.z, rot.w), dt);
    }

    void character_update(World* w, Character* c, glm::vec3 velocity, float dt, uint32_t ignore_body) {
        c->impl->ch->SetLinearVelocity(JPH::Vec3(velocity.x, velocity.y, velocity.z));
        JPH::CharacterVirtual::ExtendedUpdateSettings eus;
        JPH::IgnoreSingleBodyFilter body_filter{JPH::BodyID(ignore_body)};   // invalid ID ignores nothing
        c->impl->ch->ExtendedUpdate(dt, w->impl->sys.GetGravity(), eus,
            w->impl->sys.GetDefaultBroadPhaseLayerFilter(L::MOVING),
            w->impl->sys.GetDefaultLayerFilter(L::MOVING),
            body_filter, {}, w->impl->temp);
    }

    void character_set_user(Character* c, uint32_t user) {
        c->impl->listener.user = user;
    }

    void character_destroy(World*, Character* c) {
        if (!c->impl) return;
        delete c->impl;   // releases the JPH::Ref, which frees the CharacterVirtual
        c->impl = nullptr;
    }

    glm::vec3 character_position(World* w, Character* c) {
        JPH::RVec3 p = c->impl->ch->GetPosition();
        return { p.GetX(), p.GetY(), p.GetZ() };
    }

    bool character_grounded(Character* c) {
        return c->impl->ch->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
    }

    uint32_t body_create(World* w, const BoxBodyDesc& d) {
        if (!d.parts || d.part_count == 0) return INVALID_BODY;
        const auto make_box = [](glm::vec3 half) {
            const float radius = std::min(0.02f, 0.5f * std::min({half.x, half.y, half.z}));
            return new JPH::BoxShape(JPH::Vec3(half.x, half.y, half.z), radius);
        };
        JPH::ShapeRefC shape;
        if (d.part_count == 1 && d.parts[0].center == glm::vec3(0.0f)) {
            shape = make_box(d.parts[0].half);
        } else {
            JPH::StaticCompoundShapeSettings cs;
            for (uint32_t i = 0; i < d.part_count; i++) {
                const BoxPart& p = d.parts[i];
                cs.AddShape(JPH::Vec3(p.center.x, p.center.y, p.center.z), JPH::Quat::sIdentity(), make_box(p.half));
            }
            cs.SetEmbedded();
            JPH::ShapeSettings::ShapeResult r = cs.Create();
            if (r.HasError()) { SDL_Log("body_create: %s", r.GetError().c_str()); return INVALID_BODY; }
            shape = r.Get();
        }
        if (d.com_offset != glm::vec3(0.0f))
            shape = new JPH::OffsetCenterOfMassShape(shape, JPH::Vec3(d.com_offset.x, d.com_offset.y, d.com_offset.z));

        JPH::BodyCreationSettings bcs(shape, JPH::RVec3(d.pos.x, d.pos.y, d.pos.z),
            JPH::Quat(d.rot.x, d.rot.y, d.rot.z, d.rot.w).Normalized(),
            d.type == Static ? JPH::EMotionType::Static
          : d.type == Kinematic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic,
            d.type == Static ? L::STATIC : L::MOVING);
        bcs.mFriction = d.friction;
        bcs.mRestitution = d.restitution;
        bcs.mUserData = d.user;
        if (d.continuous) bcs.mMotionQuality = JPH::EMotionQuality::LinearCast;
        // sliding over the seams of the terrain mesh must not trip things up
        bcs.mEnhancedInternalEdgeRemoval = d.type == Dynamic;
        if (d.type == Dynamic && d.mass > 0.0f) {
            bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            bcs.mMassPropertiesOverride.mMass = d.mass;
        }
        const JPH::BodyID id = w->impl->sys.GetBodyInterface().CreateAndAddBody(bcs, JPH::EActivation::Activate);
        if (id.IsInvalid()) { SDL_Log("body_create: out of bodies"); return INVALID_BODY; }
        return id.GetIndexAndSequenceNumber();
    }

    void body_get_velocity(World* w, uint32_t handle, glm::vec3* linear, glm::vec3* angular) {
        auto& bi = w->impl->sys.GetBodyInterface();
        JPH::Vec3 l, a;
        bi.GetLinearAndAngularVelocity(JPH::BodyID(handle), l, a);
        if (linear) *linear = {l.GetX(), l.GetY(), l.GetZ()};
        if (angular) *angular = {a.GetX(), a.GetY(), a.GetZ()};
    }

    void body_set_angular_velocity(World* w, uint32_t handle, glm::vec3 v) {
        auto& bi = w->impl->sys.GetBodyInterface();
        bi.ActivateBody(JPH::BodyID(handle));
        bi.SetAngularVelocity(JPH::BodyID(handle), JPH::Vec3(v.x, v.y, v.z));
    }

    glm::vec3 body_point_velocity(World* w, uint32_t handle, glm::vec3 p) {
        const JPH::Vec3 v = w->impl->sys.GetBodyInterface().GetPointVelocity(JPH::BodyID(handle), JPH::RVec3(p.x, p.y, p.z));
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    void body_add_force_at(World* w, uint32_t handle, glm::vec3 f, glm::vec3 p) {
        w->impl->sys.GetBodyInterface().AddForce(JPH::BodyID(handle), JPH::Vec3(f.x, f.y, f.z), JPH::RVec3(p.x, p.y, p.z));
    }

    bool body_awake(World* w, uint32_t handle) {
        return w->impl->sys.GetBodyInterface().IsActive(JPH::BodyID(handle));
    }

    void body_put_to_rest(World* w, uint32_t handle) {
        w->impl->sys.GetBodyInterface().DeactivateBody(JPH::BodyID(handle));
    }

    void body_activate(World* w, uint32_t handle) {
        w->impl->sys.GetBodyInterface().ActivateBody(JPH::BodyID(handle));
    }

    bool world_raycast(World* w, glm::vec3 origin, glm::vec3 dir, float max_dist, RayHit* out, uint32_t ignore) {
        const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
        if (len < 1e-6f || max_dist <= 0.0f) return false;
        const float k = max_dist / len;
        const JPH::RRayCast ray{JPH::RVec3(origin.x, origin.y, origin.z), JPH::Vec3(dir.x * k, dir.y * k, dir.z * k)};
        JPH::RayCastResult hit;
        const JPH::IgnoreSingleBodyFilter filter{JPH::BodyID(ignore)};
        if (!w->impl->sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, filter)) return false;
        out->distance = hit.mFraction * max_dist;
        out->body = hit.mBodyID.GetIndexAndSequenceNumber();
        out->user = uint32_t(w->impl->sys.GetBodyInterface().GetUserData(hit.mBodyID));
        return true;
    }

    void character_set_position(World* w, Character* c, glm::vec3 p) {
        c->impl->ch->SetPosition(JPH::RVec3(p.x, p.y, p.z));
        c->impl->ch->SetLinearVelocity(JPH::Vec3::sZero());
        c->impl->ch->RefreshContacts(w->impl->sys.GetDefaultBroadPhaseLayerFilter(L::MOVING),
                                     w->impl->sys.GetDefaultLayerFilter(L::MOVING), {}, {}, w->impl->temp);
    }

    void character_set_strength(Character* c, float newtons) { c->impl->ch->SetMaxStrength(newtons); }

    glm::vec3 character_ground_velocity(Character* c) {
        const JPH::Vec3 v = c->impl->ch->GetGroundVelocity();
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    void body_add_impulse_at(World* w, uint32_t handle, glm::vec3 j, glm::vec3 p) {
        w->impl->sys.GetBodyInterface().AddImpulse(JPH::BodyID(handle), JPH::Vec3(j.x, j.y, j.z), JPH::RVec3(p.x, p.y, p.z));
    }

    void body_add_angular_impulse(World* w, uint32_t handle, glm::vec3 j) {
        w->impl->sys.GetBodyInterface().AddAngularImpulse(JPH::BodyID(handle), JPH::Vec3(j.x, j.y, j.z));
    }

    glm::mat3 body_inverse_inertia(World* w, uint32_t handle) {
        const JPH::BodyLockRead lock(w->impl->sys.GetBodyLockInterface(), JPH::BodyID(handle));
        if (!lock.Succeeded() || !lock.GetBody().IsDynamic()) return glm::mat3(0.0f);
        const JPH::Mat44 m = lock.GetBody().GetInverseInertia();
        glm::mat3 out;
        for (int c = 0; c < 3; c++) {
            const JPH::Vec3 col = m.GetColumn3(JPH::uint(c));
            out[c] = {col.GetX(), col.GetY(), col.GetZ()};
        }
        return out;
    }

    glm::mat3 body_inverse_mass_at(World* w, uint32_t handle, glm::vec3 p) {
        glm::vec3 com;
        float inv_mass;
        {
            const JPH::BodyLockRead lock(w->impl->sys.GetBodyLockInterface(), JPH::BodyID(handle));
            if (!lock.Succeeded() || !lock.GetBody().IsDynamic()) return glm::mat3(0.0f);
            const JPH::RVec3 c = lock.GetBody().GetCenterOfMassPosition();
            com = {c.GetX(), c.GetY(), c.GetZ()};
            inv_mass = lock.GetBody().GetMotionProperties()->GetInverseMass();
        }
        const glm::vec3 r = p - com;
        const glm::mat3 cross(0.0f, r.z, -r.y, -r.z, 0.0f, r.x, r.y, -r.x, 0.0f);   // cross * v = r x v
        return glm::mat3(inv_mass) - cross * body_inverse_inertia(w, handle) * cross;
    }

    // --- vehicles ---------------------------------------------------------------------------------
    struct VehicleImpl {
        JPH::Ref<JPH::VehicleConstraint> constraint;
        bool tracked = false;
    };

    bool vehicle_create(World* w, Vehicle* v, const VehicleDesc& d) {
        v->body = body_create(w, d.chassis);
        if (v->body == INVALID_BODY) return false;

        JPH::VehicleConstraintSettings vs;
        vs.mForward = JPH::Vec3(0, 0, -1);
        const auto common = [&](JPH::WheelSettings* ws, const WheelDesc& wd) {
            ws->mPosition = JPH::Vec3(wd.pos.x, wd.pos.y, wd.pos.z);
            ws->mWheelForward = JPH::Vec3(0, 0, -1);
            ws->mSuspensionMinLength = d.suspension_min;
            ws->mSuspensionMaxLength = d.suspension_max;
            ws->mSuspensionSpring = JPH::SpringSettings(JPH::ESpringMode::FrequencyAndDamping, 2.2f, 0.7f);
            ws->mRadius = wd.radius;
            ws->mWidth = wd.width;
            vs.mWheels.push_back(ws);
        };
        if (d.tracked) {
            auto* c = new JPH::TrackedVehicleControllerSettings;
            c->mEngine.mMaxTorque = d.torque;
            for (int side = 0; side < 2; side++) c->mTracks[side].mDrivenWheel = JPH::uint(side);
            for (uint32_t i = 0; i < d.wheel_count; i++) {
                c->mTracks[i % 2].mWheels.push_back(i);
                common(new JPH::WheelSettingsTV, d.wheels[i]);
            }
            vs.mController = c;
        } else {
            auto* c = new JPH::WheeledVehicleControllerSettings;
            c->mEngine.mMaxTorque = d.torque;
            int driven = 0;
            for (uint32_t i = 0; i < d.wheel_count; i++) {
                auto* ws = new JPH::WheelSettingsWV;
                ws->mMaxSteerAngle = d.wheels[i].steer ? d.max_steer : 0.0f;
                ws->mMaxBrakeTorque = 3000.0f;
                common(ws, d.wheels[i]);
                if (i % 2 == 0 && i + 1 < d.wheel_count && d.wheels[i].drive) {
                    JPH::VehicleDifferentialSettings diff;
                    diff.mLeftWheel = int(i);
                    diff.mRightWheel = int(i) + 1;
                    c->mDifferentials.push_back(diff);
                    driven++;
                }
            }
            for (JPH::VehicleDifferentialSettings& diff : c->mDifferentials) diff.mEngineTorqueRatio = 1.0f / float(driven);
            vs.mController = c;
        }

        {
            const JPH::BodyLockWrite lock(w->impl->sys.GetBodyLockInterface(), JPH::BodyID(v->body));
            if (!lock.Succeeded()) return false;
            v->impl = new VehicleImpl{new JPH::VehicleConstraint(lock.GetBody(), vs), d.tracked};
        }
        v->impl->constraint->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterCastCylinder(L::MOVING));
        w->impl->sys.AddConstraint(v->impl->constraint);
        w->impl->sys.AddStepListener(v->impl->constraint);
        return true;
    }

    void vehicle_destroy(World* w, Vehicle* v) {
        if (v->impl) {
            w->impl->sys.RemoveStepListener(v->impl->constraint);
            w->impl->sys.RemoveConstraint(v->impl->constraint);
            delete v->impl;
            v->impl = nullptr;
        }
        if (v->body != INVALID_BODY) body_destroy(w, v->body);
        v->body = INVALID_BODY;
    }

    void vehicle_drive(World* w, Vehicle* v, float forward, float right, float brake) {
        if (!v->impl) return;
        if (forward != 0.0f || right != 0.0f) body_activate(w, v->body);
        if (v->impl->tracked) {
            auto* c = static_cast<JPH::TrackedVehicleController*>(v->impl->constraint->GetController());
            float left_ratio = 1.0f, right_ratio = 1.0f;
            if (std::fabs(forward) < 0.05f && std::fabs(right) > 0.05f) {
                // spin on the spot
                forward = std::fabs(right);
                (right > 0.0f ? right_ratio : left_ratio) = -1.0f;
            } else if (std::fabs(right) > 0.05f) {
                (right > 0.0f ? right_ratio : left_ratio) = 1.0f - 0.6f * std::fabs(right);
            }
            c->SetDriverInput(forward, left_ratio, right_ratio, brake);
        } else {
            static_cast<JPH::WheeledVehicleController*>(v->impl->constraint->GetController())
                ->SetDriverInput(forward, right, brake, 0.0f);
        }
    }

    float vehicle_wheel_drop(const Vehicle* v, uint32_t wheel) {
        if (!v->impl || wheel >= v->impl->constraint->GetWheels().size()) return 0.0f;
        return v->impl->constraint->GetWheel(wheel)->GetSuspensionLength();
    }
}
