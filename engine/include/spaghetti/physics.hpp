#pragma once

#include <vector>
#include <cstddef>
#include <cstdint>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

// Public physics API. Jolt is an implementation detail and never appears here.

namespace spaghetti::physics {

    // DEFAULT_PHYSICS_TICK_SPEED (60 TicksPerSecond)
    constexpr float DPTS = 1.0f / 60.0f;

    struct Impl;
    struct World {
        Impl* impl;
    };
    struct WorldConfig {
        glm::vec3 gravity{0.0f, -9.81f, 0.0f};
        uint32_t max_bodies = 65536;
    };

    struct CharImpl;
    struct Character {
        CharImpl* impl;
    };

    enum BodyType : uint8_t { Static, Dynamic, Kinematic };

    constexpr uint32_t INVALID_BODY = 0xFFFFFFFFu;   // what the body_create_* functions return on failure

    // One box of a compound shape, in the body's local space.
    struct BoxPart {
        glm::vec3 center{0.0f};
        glm::vec3 half{0.5f};
    };

    // Body made of one or more boxes. The origin is the body's local origin (and, for symmetric shapes,
    // its centre of mass). Returns INVALID_BODY on failure.
    struct BoxBodyDesc {
        const BoxPart* parts = nullptr;
        uint32_t part_count = 0;
        glm::vec3 pos{0.0f};
        glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
        BodyType type = Dynamic;
        float mass = 0.0f;          // kg, Dynamic only; 0 = from volume
        float friction = 0.6f;
        float restitution = 0.0f;
        uint32_t user = 0;
        glm::vec3 com_offset{0.0f}; // moves the centre of mass away from the shape's own
        bool continuous = false;    // see body_set_continuous
    };
    uint32_t body_create(World* w, const BoxBodyDesc& desc);

    void body_get_velocity(World* w, uint32_t handle, glm::vec3* linear, glm::vec3* angular);
    void body_set_angular_velocity(World* w, uint32_t handle, glm::vec3 v);
    glm::vec3 body_point_velocity(World* w, uint32_t handle, glm::vec3 world_point);
    // Force (N) applied at a world space point for the next step. Wakes the body.
    void body_add_force_at(World* w, uint32_t handle, glm::vec3 force, glm::vec3 world_point);
    void body_activate(World* w, uint32_t handle);
    // At rest: the solver leaves it alone until something touches or pushes it. Static bodies are never awake.
    bool body_awake(World* w, uint32_t handle);
    void body_put_to_rest(World* w, uint32_t handle);
    // Impulses change the velocity at once, so several pulls on one body can be solved one after another.
    void body_add_impulse_at(World* w, uint32_t handle, glm::vec3 impulse, glm::vec3 world_point);
    void body_add_angular_impulse(World* w, uint32_t handle, glm::vec3 impulse);
    // Velocity change of `world_point` per unit of impulse applied there (its inverse is the effective
    // mass). Zero for bodies that are not dynamic.
    glm::mat3 body_inverse_mass_at(World* w, uint32_t handle, glm::vec3 world_point);
    glm::mat3 body_inverse_inertia(World* w, uint32_t handle);   // world space

    struct RayHit {
        float distance;
        uint32_t body;
        uint32_t user;
    };
    // Closest hit along dir (need not be normalised) up to max_dist. ignore: a body to skip.
    bool world_raycast(World* w, glm::vec3 origin, glm::vec3 dir, float max_dist, RayHit* out,
                       uint32_t ignore = INVALID_BODY);

    bool world_create(World* w, const WorldConfig& conf);
    void world_destroy(World* w);
    void world_step(World* w, float dt);

    uint32_t body_create_box(World* w, glm::vec3 pos, glm::vec3 half_extents, BodyType type);

    // Triangle-mesh collision body (level geometry). Only Static or Kinematic: Jolt mesh shapes have no
    // volume, so a Dynamic one is refused. Returns INVALID_BODY on bad input or if the mesh cannot be built.
    //   positions / stride_bytes: first position and the distance between consecutive vertices, so an
    //   interleaved array works directly, e.g. &verts[0].pos with sizeof(Vertex).
    //   scale: uniform scale baked into the shape.
    // Triangles are single-sided: keep the winding of the render mesh (counter-clockwise front faces).
    uint32_t body_create_from_mesh(World* w, const glm::vec3* positions, size_t stride_bytes, uint32_t vertex_count,
                                   const uint32_t* indices, uint32_t index_count,
                                   glm::vec3 pos, glm::quat rot, BodyType type, float scale = 1.0f,
                                   float friction = 0.2f, uint32_t user = 0);

    // The geometry of a glTF file as a collision shape. No GPU involved, so headless code can use it.
    struct CollisionMesh {
        std::vector<glm::vec3> verts;
        std::vector<uint32_t> indices;
    };
    bool collision_mesh_load(CollisionMesh* out, const char* gltf_path);

    // A Static or Kinematic body with the exact shape of a mesh. The world keeps one shape per
    // CollisionMesh, however many bodies use it, so `mesh` must stay where it is while the world lives.
    struct MeshBodyDesc {
        const CollisionMesh* mesh = nullptr;
        glm::vec3 pos{0.0f};
        glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
        BodyType type = Static;
        float scale = 1.0f;
        float friction = 0.8f;
        uint32_t user = 0;
    };
    uint32_t body_create_mesh(World* w, const MeshBodyDesc& d);

    void body_destroy(World* w, uint32_t handle);
    void body_set_friction(World* w, uint32_t handle, float friction);
    void body_set_transform(World* w, uint32_t handle, glm::vec3 pos, glm::quat rot);
    void body_get_transform(World* w, uint32_t handle, glm::vec3* pos, glm::quat* rot);
    void body_set_velocity(World* w, uint32_t, glm::vec3 v);

    // Drive a Kinematic body to a new transform over dt: Jolt derives the velocity, so dynamic bodies that
    // touch it (bullets) react correctly. Prefer this over body_set_transform for anything that moves.
    void body_move_kinematic(World* w, uint32_t handle, glm::vec3 pos, glm::quat rot, float dt);

    // Continuous collision detection for a fast dynamic body (bullets): the body is swept along its
    // motion each step instead of only being tested at its end position, so it cannot skip through thin
    // geometry such as mesh bodies. Costs more per step; keep it for small, fast things.
    void body_set_continuous(World* w, uint32_t handle, bool enabled);

    // Opaque per-body value (0 = none). The entity system stores the owning EntityId here.
    void body_set_user(World* w, uint32_t handle, uint32_t user);

    // Contact begin events from the last world_step, as the two bodies' user values (0 = no owner,
    // e.g. static level geometry). Drained by this call.
    struct Contact { uint32_t a, b; };
    void world_take_contacts(World* w, std::vector<Contact>* out);

    // A dynamic body that ran into a static one during the last world_step, as it was before the solver
    // stopped it. Only touches that begin with at least the speed set below. Drained by this call.
    struct Impact {
        uint32_t body, other;       // handles: the moving one and the static one
        glm::vec3 at, velocity;     // where, and how fast that point of `body` moved
        glm::vec3 normal;           // from body to other; dot(velocity, normal) is the closing speed
    };
    void world_take_impacts(World* w, std::vector<Impact>* out);
    void world_set_impact_speed(World* w, float min_closing_speed);   // default: none are reported

    // User value reported in Contact events for contacts a character takes part in (0 = none, like a body
    // without an owner). The player uses PLAYER_USER; it is not a valid entity handle.
    constexpr uint32_t PLAYER_USER = 0xFFFFFFFEu;
    void character_set_user(Character* c, uint32_t user);

    void character_create(World* w, Character* c, glm::vec3 pos, float radius, float height);
    void character_destroy(World* w, Character* c);   // frees the character; safe on a never-created one
    // ignore_body: a body the character must not collide with, e.g. its own kinematic hitbox proxy.
    void character_update(World* w, Character* c, glm::vec3 velocity, float dt, uint32_t ignore_body = INVALID_BODY);
    glm::vec3 character_position(World* w, Character* c);
    bool character_grounded(Character*);
    void character_set_position(World* w, Character* c, glm::vec3 pos);
    // Force (N) the character can push dynamic bodies with.
    void character_set_strength(Character* c, float newtons);
    // Velocity of whatever the character stands on (0 on static ground or in the air).
    glm::vec3 character_ground_velocity(Character* c);

    // --- vehicles: a dynamic box body on sprung wheels or tracks. Forward is local -Z ---------------
    struct WheelDesc {
        glm::vec3 pos{0.0f};        // where the suspension is attached, local
        float radius = 0.4f, width = 0.25f;
        bool steer = false, drive = false;
    };
    struct VehicleDesc {
        BoxBodyDesc chassis;
        const WheelDesc* wheels = nullptr;   // in left/right pairs (left first) for tracked vehicles
        uint32_t wheel_count = 0;
        float suspension_min = 0.05f, suspension_max = 0.35f;
        float torque = 500.0f;
        float brake = 3000.0f;      // Nm, per wheel (not tracked)
        float max_steer = 0.6f;     // radians
        bool tracked = false;       // steers by driving the tracks at different speeds
    };
    struct VehicleImpl;
    struct Vehicle { VehicleImpl* impl = nullptr; uint32_t body = INVALID_BODY; };
    bool vehicle_create(World* w, Vehicle* v, const VehicleDesc& d);
    void vehicle_destroy(World* w, Vehicle* v);          // also destroys the body
    void vehicle_drive(World* w, Vehicle* v, float forward, float right, float brake);   // -1..1, -1..1, 0..1
    float vehicle_wheel_drop(const Vehicle* v, uint32_t wheel);   // current suspension length (m)
}