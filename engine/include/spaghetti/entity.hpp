#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

#include <spaghetti/body_link.hpp>
#include <spaghetti/physics.hpp>
#include <spaghetti/assets.hpp>
#include <spaghetti/renderer.hpp>

namespace spaghetti::entity {

    // Handle: low 20 bits = slot index, high 12 bits = generation. 0 is never valid.
    using EntityId = uint32_t;
    constexpr EntityId INVALID_ENTITY = 0;
    // What on_collision receives as `other` when the player was touched (the player is not an entity).
    constexpr EntityId PLAYER_ENTITY = physics::PLAYER_USER;

    // Common header of every entity's data. Each type derives from it and adds its own fields.
    // Type data is zero-initialised raw memory: keep it trivially copyable (no std::vector etc.).
    struct EntityData {
        EntityId entityId;
        glm::vec3 pos;
        glm::quat rot;
    };

    struct EntityWorld;
    struct Entity;

    // All hooks are optional (nullptr = skip).
    struct EntityHooks {
        void (*on_spawn)(EntityWorld*, Entity*);
        void (*on_tick)(EntityWorld*, Entity*, float dt);   // fixed physics step
        void (*on_damage)(EntityWorld*, Entity*, int amount);
        void (*on_destroy)(EntityWorld*, Entity*);          // release bodies / renderables here
        void (*on_collision)(EntityWorld*, Entity*, EntityId other);   // other = INVALID_ENTITY for level geometry
    };

    // One static descriptor per entity type, defined in that type's own .cpp.
    struct EntityType {
        const char* name;
        size_t data_size;   // sizeof(MyTypeData)
        EntityHooks hooks;
    };

    struct Entity {
        EntityId id;
        const EntityType* type;
        const EntityHooks* hooks;
        EntityData* data;
        bool pending_destroy;
    };

    struct EntitySlot {
        Entity* e;      // nullptr = free
        uint16_t gen;
    };

    // Fixed-size blocks ([Entity][data]) for one entity type, carved out of chunks that never move,
    // so Entity* / data pointers stay valid (renderables and body links point into them).
    struct EntityPool {
        const EntityType* type;
        size_t stride;
        std::vector<uint8_t*> chunks;
        std::vector<uint8_t*> free_blocks;
    };

    struct EntityWorld {
        physics::World* physics;
        physics::BodyLinks* links;          // body -> renderable sync (owned by the engine)
        renderer::Renderer* renderer;
        renderer::Assets* assets;           // look models up by name: assets_find_model(w->assets, "cube")
        glm::vec3 player_pos{0.0f};         // updated by the game each tick
        // Optional: called from entity_world_dispatch_contacts for every contact the player begins.
        // other = the entity touched, or INVALID_ENTITY for level geometry.
        void (*on_player_collision)(void* user, EntityId other) = nullptr;
        void* player_user = nullptr;
        std::vector<EntitySlot> slots;
        std::vector<uint32_t> free_slots;
        std::vector<EntityPool> pools;
        std::vector<physics::Contact> contact_scratch;
        size_t live_count;
    };

    void entity_world_create(EntityWorld* w, physics::World* pw, renderer::Renderer* r,
                             physics::BodyLinks* links, renderer::Assets* assets);
    void entity_world_destroy(EntityWorld* w);   // call before physics::world_destroy
    void entity_world_tick(EntityWorld* w, float dt);

    // Call after the physics step: delivers contact events to on_collision hooks (needs entity_bind_body)
    // and, for contacts involving the player, to w->on_player_collision. Entities touched by the player
    // get on_collision(other = PLAYER_ENTITY).
    void entity_world_dispatch_contacts(EntityWorld* w);

    // Makes `body` report collisions to this entity.
    void entity_bind_body(EntityWorld* w, EntityId id, uint32_t body);

    // --- Queries (linear scans over the live entities) ---
    size_t entity_count(const EntityWorld* w);
    // Entities whose pos is within `radius` of `center`; `type` filters to one type (nullptr = all).
    void entity_query_radius(EntityWorld* w, glm::vec3 center, float radius,
                             std::vector<EntityId>* out, const EntityType* type = nullptr);
    void entity_find_all(EntityWorld* w, const EntityType* type, std::vector<EntityId>* out);

    // --- Typed layer: how game code defines and spawns entity types -------------------------
    // A type is a struct "Def" with:
    //     using Data = MyData;                       // derives from EntityData, zero/default-initialised
    //     static constexpr const char* name = "x";
    //     static void on_spawn  (EntityWorld*, Data*);        // all hooks optional
    //     static void on_tick   (EntityWorld*, Data*, float dt);
    //     static void on_damage (EntityWorld*, Data*, int amount);
    //     static void on_destroy(EntityWorld*, Data*);
    //     static void on_collision(EntityWorld*, Data*, EntityId other);
    // Spawn with:  spawn<Def>(world, pos, [](Def::Data& d){ d.hp = 50; });

    template <class Def>
    EntityType make_entity_type() {
        EntityType t{};
        t.name = Def::name;
        t.data_size = sizeof(typename Def::Data);
        if constexpr (requires { Def::on_spawn; })
            t.hooks.on_spawn = [](EntityWorld* w, Entity* e) { Def::on_spawn(w, static_cast<typename Def::Data*>(e->data)); };
        if constexpr (requires { Def::on_tick; })
            t.hooks.on_tick = [](EntityWorld* w, Entity* e, float dt) { Def::on_tick(w, static_cast<typename Def::Data*>(e->data), dt); };
        if constexpr (requires { Def::on_damage; })
            t.hooks.on_damage = [](EntityWorld* w, Entity* e, int n) { Def::on_damage(w, static_cast<typename Def::Data*>(e->data), n); };
        if constexpr (requires { Def::on_destroy; })
            t.hooks.on_destroy = [](EntityWorld* w, Entity* e) { Def::on_destroy(w, static_cast<typename Def::Data*>(e->data)); };
        if constexpr (requires { Def::on_collision; })
            t.hooks.on_collision = [](EntityWorld* w, Entity* e, EntityId other) { Def::on_collision(w, static_cast<typename Def::Data*>(e->data), other); };
        return t;
    }

    template <class Def>
    const EntityType* entity_type() {
        static const EntityType t = make_entity_type<Def>();
        return &t;
    }

    template <class Def, class Init = void (*)(typename Def::Data&)>
    typename Def::Data* spawn(EntityWorld* w, glm::vec3 pos, Init init = [](typename Def::Data&) {}) {
        typename Def::Data d{};
        d.pos = pos;
        d.rot = glm::quat(1, 0, 0, 0);
        init(d);
        return static_cast<typename Def::Data*>(entity_spawn(w, entity_type<Def>(), &d)->data);
    }

    // Calls fn(Def::Data&) for every live entity of that type. fn may spawn or destroy entities.
    template <class Def, class F>
    void for_each(EntityWorld* w, F&& fn) {
        const EntityType* t = entity_type<Def>();
        for (size_t i = 0; i < w->slots.size(); i++) {
            Entity* e = w->slots[i].e;
            if (e && e->type == t && !e->pending_destroy) fn(*static_cast<typename Def::Data*>(e->data));
        }
    }

    // `init` is a full copy of the type's data struct (sizeof == type->data_size); may be nullptr.
    // pos/rot/etc. are taken from it; entityId is assigned.
    Entity* entity_spawn(EntityWorld* w, const EntityType* type, const EntityData* init);
    Entity* entity_get(EntityWorld* w, EntityId id);       // nullptr if stale
    void entity_destroy(EntityWorld* w, EntityId id);      // deferred to end of tick, safe inside hooks
    void entity_damage(EntityWorld* w, Entity* e, int amount);
}
