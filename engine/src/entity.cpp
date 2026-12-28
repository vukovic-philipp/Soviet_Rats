#include <spaghetti/entity.hpp>
#include <cstdlib>
#include <cstring>
#include <new>
#include <glm/geometric.hpp>

namespace spaghetti::entity {
    namespace {
        constexpr uint32_t INDEX_BITS = 20;
        constexpr uint32_t INDEX_MASK = (1u << INDEX_BITS) - 1;
        constexpr uint32_t GEN_MASK = 0xFFFu;
        constexpr size_t ALIGN = 16;
        constexpr size_t CHUNK_BLOCKS = 32;

        constexpr size_t align_up(size_t n) { return (n + ALIGN - 1) & ~(ALIGN - 1); }
        constexpr size_t HEADER = align_up(sizeof(Entity));

        EntityId make_id(uint32_t index, uint16_t gen) { return (uint32_t(gen) << INDEX_BITS) | index; }

        EntityPool* pool_for(EntityWorld* w, const EntityType* type) {
            for (EntityPool& p : w->pools) if (p.type == type) return &p;
            w->pools.push_back({type, HEADER + align_up(type->data_size), {}, {}});
            return &w->pools.back();
        }

        uint8_t* pool_alloc(EntityPool* p) {
            if (p->free_blocks.empty()) {
                auto* chunk = static_cast<uint8_t*>(::operator new(p->stride * CHUNK_BLOCKS, std::align_val_t(ALIGN)));
                p->chunks.push_back(chunk);
                for (size_t i = CHUNK_BLOCKS; i-- > 0;) p->free_blocks.push_back(chunk + i * p->stride);
            }
            uint8_t* b = p->free_blocks.back();
            p->free_blocks.pop_back();
            return b;
        }

        void release(EntityWorld* w, uint32_t index) {
            EntitySlot& s = w->slots[index];
            Entity* e = s.e;
            if (e->hooks->on_destroy) e->hooks->on_destroy(w, e);
            pool_for(w, e->type)->free_blocks.push_back(reinterpret_cast<uint8_t*>(e));
            s.e = nullptr;
            s.gen = uint16_t((s.gen + 1) & GEN_MASK);
            if (s.gen == 0) s.gen = 1;
            w->free_slots.push_back(index);
            w->live_count--;
        }

        void flush_destroyed(EntityWorld* w) {
            for (uint32_t i = 0; i < w->slots.size(); i++) {
                Entity* e = w->slots[i].e;
                if (e && e->pending_destroy) release(w, i);
            }
        }
    }

    void entity_world_create(EntityWorld* w, physics::World* pw, renderer::Renderer* r,
                             physics::BodyLinks* links, renderer::Assets* assets) {
        w->physics = pw;
        w->renderer = r;
        w->links = links;
        w->assets = assets;
    }

    void entity_world_destroy(EntityWorld* w) {
        for (uint32_t i = 0; i < w->slots.size(); i++)
            if (w->slots[i].e) release(w, i);
        for (EntityPool& p : w->pools)
            for (uint8_t* c : p.chunks) ::operator delete(c, std::align_val_t(ALIGN));
        w->pools.clear();
        w->slots.clear();
        w->free_slots.clear();
    }

    Entity* entity_spawn(EntityWorld* w, const EntityType* type, const EntityData* init) {
        uint32_t index;
        if (!w->free_slots.empty()) {
            index = w->free_slots.back();
            w->free_slots.pop_back();
        } else {
            index = uint32_t(w->slots.size());
            w->slots.push_back({nullptr, 1});
        }

        uint8_t* block = pool_alloc(pool_for(w, type));
        Entity* e = new (block) Entity{};
        e->type = type;
        e->hooks = &type->hooks;
        e->data = reinterpret_cast<EntityData*>(block + HEADER);
        std::memset(e->data, 0, type->data_size);
        if (init) std::memcpy(e->data, init, type->data_size);
        e->id = make_id(index, w->slots[index].gen);
        e->data->entityId = e->id;
        w->slots[index].e = e;
        w->live_count++;

        if (e->hooks->on_spawn) e->hooks->on_spawn(w, e);
        return e;
    }

    Entity* entity_get(EntityWorld* w, EntityId id) {
        uint32_t index = id & INDEX_MASK;
        if (id == INVALID_ENTITY || index >= w->slots.size()) return nullptr;
        const EntitySlot& s = w->slots[index];
        return (s.e && s.e->id == id) ? s.e : nullptr;
    }

    void entity_destroy(EntityWorld* w, EntityId id) {
        if (Entity* e = entity_get(w, id)) e->pending_destroy = true;
    }

    void entity_damage(EntityWorld* w, Entity* e, int amount) {
        if (e->hooks->on_damage) e->hooks->on_damage(w, e, amount);
    }

    void entity_world_tick(EntityWorld* w, float dt) {
        // Index loop: hooks may spawn entities (slots may grow / reallocate) during iteration.
        const size_t count = w->slots.size();
        for (size_t i = 0; i < count; i++) {
            Entity* e = w->slots[i].e;
            if (e && !e->pending_destroy && e->hooks->on_tick) e->hooks->on_tick(w, e, dt);
        }
        flush_destroyed(w);
    }

    void entity_bind_body(EntityWorld* w, EntityId id, uint32_t body) {
        physics::body_set_user(w->physics, body, id);
    }

    void entity_world_dispatch_contacts(EntityWorld* w) {
        w->contact_scratch.clear();
        physics::world_take_contacts(w->physics, &w->contact_scratch);
        // hooks may run physics calls but not another dispatch, so iterating the scratch list is safe
        for (const physics::Contact& c : w->contact_scratch) {
            const EntityId ids[2] = {c.a, c.b};
            if (w->on_player_collision) {
                if (c.a == physics::PLAYER_USER)      w->on_player_collision(w->player_user, entity_get(w, c.b) ? c.b : INVALID_ENTITY);
                else if (c.b == physics::PLAYER_USER) w->on_player_collision(w->player_user, entity_get(w, c.a) ? c.a : INVALID_ENTITY);
            }
            for (int side = 0; side < 2; side++) {
                Entity* e = entity_get(w, ids[side]);
                if (e && !e->pending_destroy && e->hooks->on_collision)
                    e->hooks->on_collision(w, e, ids[1 - side]);
            }
        }
        flush_destroyed(w);
    }

    size_t entity_count(const EntityWorld* w) { return w->live_count; }

    void entity_query_radius(EntityWorld* w, glm::vec3 center, float radius,
                             std::vector<EntityId>* out, const EntityType* type) {
        const float r2 = radius * radius;
        for (const EntitySlot& s : w->slots) {
            const Entity* e = s.e;
            if (!e || e->pending_destroy || (type && e->type != type)) continue;
            const glm::vec3 d = e->data->pos - center;
            if (glm::dot(d, d) <= r2) out->push_back(e->id);
        }
    }

    void entity_find_all(EntityWorld* w, const EntityType* type, std::vector<EntityId>* out) {
        for (const EntitySlot& s : w->slots)
            if (s.e && !s.e->pending_destroy && s.e->type == type) out->push_back(s.e->id);
    }
}
