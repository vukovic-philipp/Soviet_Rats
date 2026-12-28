#include "test.hpp"
#include <spaghetti/entity.hpp>

using namespace spaghetti;

namespace {
    struct CounterData : entity::EntityData {
        int ticks = 0;
        int spawned = 0, destroyed = 0, hits = 0;
        entity::EntityId last_other = 0;
    };

    int g_destroyed = 0;
    int g_collisions = 0;
    entity::EntityId g_last_other = 0;

    struct Counter {
        using Data = CounterData;
        static constexpr const char* name = "counter";
        static void on_tick(entity::EntityWorld*, Data* d, float) { d->ticks++; }
        static void on_destroy(entity::EntityWorld*, Data*) { g_destroyed++; }
        static void on_collision(entity::EntityWorld*, Data*, entity::EntityId other) { g_collisions++; g_last_other = other; }
    };

    struct Other {
        using Data = entity::EntityData;
        static constexpr const char* name = "other";
    };

    // Entity world without physics / renderer: the hooks above never touch them.
    entity::EntityWorld* make_world() {
        auto* w = new entity::EntityWorld{};
        entity::entity_world_create(w, nullptr, nullptr, nullptr, nullptr);
        return w;
    }

    void test_handles_and_generations() {
        auto* w = make_world();
        auto* a = entity::spawn<Counter>(w, glm::vec3(1, 2, 3));
        const entity::EntityId id = a->entityId;
        CHECK(id != entity::INVALID_ENTITY);
        CHECK(entity::entity_get(w, id) != nullptr);
        CHECK(a->pos.y == 2.0f);

        entity::entity_destroy(w, id);
        CHECK(entity::entity_get(w, id) != nullptr);     // deferred until the end of the tick
        entity::entity_world_tick(w, 0.016f);
        CHECK(entity::entity_get(w, id) == nullptr);     // stale handle
        CHECK(g_destroyed == 1);

        auto* b = entity::spawn<Counter>(w, glm::vec3(0.0f));   // reuses the slot
        CHECK(b->entityId != id);                                // ...with a new generation
        CHECK(entity::entity_get(w, id) == nullptr);
        CHECK(entity::entity_get(w, b->entityId) != nullptr);
        entity::entity_world_destroy(w);
        delete w;
    }

    void test_ticks_and_counts() {
        auto* w = make_world();
        auto* a = entity::spawn<Counter>(w, glm::vec3(0.0f));
        entity::spawn<Counter>(w, glm::vec3(0.0f));
        CHECK(entity::entity_count(w) == 2);
        entity::entity_world_tick(w, 0.016f);
        entity::entity_world_tick(w, 0.016f);
        CHECK(a->ticks == 2);
        entity::entity_world_destroy(w);
        delete w;
    }

    void test_pool_addresses_are_stable() {
        auto* w = make_world();
        auto* first = entity::spawn<Counter>(w, glm::vec3(0.0f));
        for (int i = 0; i < 500; i++) entity::spawn<Counter>(w, glm::vec3(0.0f));   // several chunks
        CHECK(first == static_cast<Counter::Data*>(entity::entity_get(w, first->entityId)->data));
        CHECK(entity::entity_count(w) == 501);
        entity::entity_world_destroy(w);
        delete w;
    }

    void test_queries() {
        auto* w = make_world();
        entity::spawn<Counter>(w, glm::vec3(0, 0, 0));
        entity::spawn<Counter>(w, glm::vec3(5, 0, 0));
        entity::spawn<Other>(w, glm::vec3(1, 0, 0));

        std::vector<entity::EntityId> ids;
        entity::entity_query_radius(w, glm::vec3(0.0f), 2.0f, &ids);
        CHECK(ids.size() == 2);                                // counter at 0 and other at 1

        ids.clear();
        entity::entity_query_radius(w, glm::vec3(0.0f), 2.0f, &ids, entity::entity_type<Counter>());
        CHECK(ids.size() == 1);

        ids.clear();
        entity::entity_find_all(w, entity::entity_type<Counter>(), &ids);
        CHECK(ids.size() == 2);

        int visited = 0;
        entity::for_each<Counter>(w, [&](Counter::Data&) { visited++; });
        CHECK(visited == 2);
        entity::entity_world_destroy(w);
        delete w;
    }

    void test_collision_hook_is_typed() {
        auto* w = make_world();
        auto* a = entity::spawn<Counter>(w, glm::vec3(0.0f));
        entity::Entity* e = entity::entity_get(w, a->entityId);
        CHECK(e->hooks->on_collision != nullptr);
        e->hooks->on_collision(w, e, 1234);
        CHECK(g_collisions == 1 && g_last_other == 1234);
        entity::entity_world_destroy(w);
        delete w;
    }
}

int main() {
    test_handles_and_generations();
    test_ticks_and_counts();
    test_pool_addresses_are_stable();
    test_queries();
    test_collision_hook_is_typed();
    return TEST_RESULT();
}
