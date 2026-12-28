#include "test.hpp"
#include <spaghetti/body_link.hpp>
#include <spaghetti/physics.hpp>

#include "renderer/mesh.hpp"   // private engine header: this test builds a mesh by hand

using namespace spaghetti;

namespace {
    void test_box_falls_and_rests_on_ground() {
        physics::World w{};
        CHECK(physics::world_create(&w, physics::WorldConfig{}));

        const uint32_t ground = physics::body_create_box(&w, glm::vec3(0, -1, 0), glm::vec3(10, 1, 10), physics::Static);
        const uint32_t box = physics::body_create_box(&w, glm::vec3(0, 5, 0), glm::vec3(0.5f), physics::Dynamic);
        (void)ground;

        for (int i = 0; i < 240; i++) physics::world_step(&w, physics::DPTS);   // 4 s

        glm::vec3 pos; glm::quat rot;
        physics::body_get_transform(&w, box, &pos, &rot);
        CHECK(pos.y > 0.4f && pos.y < 0.6f);          // resting on the ground top (y = 0) with half extent 0.5
        physics::world_destroy(&w);
    }

    void test_contact_events_carry_user_values() {
        physics::World w{};
        CHECK(physics::world_create(&w, physics::WorldConfig{}));

        const uint32_t a = physics::body_create_box(&w, glm::vec3(0, 0, 0), glm::vec3(0.5f), physics::Kinematic);
        const uint32_t b = physics::body_create_box(&w, glm::vec3(0, 3, 0), glm::vec3(0.5f), physics::Dynamic);
        physics::body_set_user(&w, a, 111);
        physics::body_set_user(&w, b, 222);

        std::vector<physics::Contact> all;
        for (int i = 0; i < 120; i++) {
            physics::world_step(&w, physics::DPTS);
            physics::world_take_contacts(&w, &all);
        }
        bool found = false;
        for (const physics::Contact& c : all)
            if ((c.a == 111 && c.b == 222) || (c.a == 222 && c.b == 111)) found = true;
        CHECK(found);

        std::vector<physics::Contact> again;
        physics::world_take_contacts(&w, &again);
        CHECK(again.empty());                          // drained
        physics::world_destroy(&w);
    }

    void test_mesh_body_catches_box() {
        physics::World w{};
        CHECK(physics::world_create(&w, physics::WorldConfig{}));

        // A 20x20 floor at y = 0 made of two triangles, counter-clockwise seen from above.
        const glm::vec3 verts[4] = { {-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}, {10, 0, -10} };
        const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
        const uint32_t floor = physics::body_create_from_mesh(&w, verts, sizeof(glm::vec3), 4, idx, 6,
                                                              glm::vec3(0.0f), glm::quat(1, 0, 0, 0), physics::Static);
        CHECK(floor != physics::INVALID_BODY);

        const uint32_t box = physics::body_create_box(&w, glm::vec3(0, 3, 0), glm::vec3(0.5f), physics::Dynamic);
        for (int i = 0; i < 240; i++) physics::world_step(&w, physics::DPTS);

        glm::vec3 pos; glm::quat rot;
        physics::body_get_transform(&w, box, &pos, &rot);
        CHECK(pos.y > 0.4f && pos.y < 0.6f);

        // interleaved vertices (stride) and the rejected cases
        struct V { glm::vec3 p; float pad; };
        const V ivs[4] = { {verts[0], 0}, {verts[1], 0}, {verts[2], 0}, {verts[3], 0} };
        CHECK(physics::body_create_from_mesh(&w, &ivs[0].p, sizeof(V), 4, idx, 6, glm::vec3(0, -5, 0),
                                             glm::quat(1, 0, 0, 0), physics::Static, 2.0f) != physics::INVALID_BODY);
        CHECK(physics::body_create_from_mesh(&w, verts, sizeof(glm::vec3), 4, idx, 6, glm::vec3(0.0f),
                                             glm::quat(1, 0, 0, 0), physics::Dynamic) == physics::INVALID_BODY);
        const uint32_t bad_idx[3] = { 0, 1, 9 };
        CHECK(physics::body_create_from_mesh(&w, verts, sizeof(glm::vec3), 4, bad_idx, 3, glm::vec3(0.0f),
                                             glm::quat(1, 0, 0, 0), physics::Static) == physics::INVALID_BODY);
        physics::world_destroy(&w);
    }

    void test_body_from_renderable() {
        physics::World w{};
        CHECK(physics::world_create(&w, physics::WorldConfig{}));

        // Hand-built mesh (no GPU): a 2x2 floor at y = 0, scaled by 5 and lifted to y = 1 by the renderable.
        mesh::Mesh m{};
        m.collision_positions = { {-1, 0, -1}, {-1, 0, 1}, {1, 0, 1}, {1, 0, -1} };
        m.collision_indices = { 0, 1, 2, 0, 2, 3 };
        renderer::RegisteredModel model{};
        model.mesh = &m;
        renderer::Renderable floor{};
        floor.model = &model;
        floor.position = glm::vec3(0, 1, 0);
        floor.scale = 5.0f;

        CHECK(physics::body_create_from_renderable(&w, &floor, physics::Static) != physics::INVALID_BODY);
        const uint32_t box = physics::body_create_box(&w, glm::vec3(3, 4, 0), glm::vec3(0.5f), physics::Dynamic);  // x = 3 only lands thanks to the scale
        for (int i = 0; i < 240; i++) physics::world_step(&w, physics::DPTS);
        glm::vec3 pos; glm::quat rot;
        physics::body_get_transform(&w, box, &pos, &rot);
        CHECK(pos.y > 1.4f && pos.y < 1.6f);

        renderer::Renderable empty{};
        CHECK(physics::body_create_from_renderable(&w, &empty, physics::Static) == physics::INVALID_BODY);
        physics::world_destroy(&w);
    }

    // Fast small box shot at a mesh floor from many heights and angles; returns how many ended up below it.
    int shots_through_mesh_floor(bool continuous) {
        int fell = 0;
        for (int a = 0; a < 40; a++) {
            physics::World w{};
            physics::world_create(&w, physics::WorldConfig{});
            const glm::vec3 v[4] = { {-50, 0, -50}, {-50, 0, 50}, {50, 0, 50}, {50, 0, -50} };
            const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
            physics::body_create_from_mesh(&w, v, sizeof(glm::vec3), 4, idx, 6, glm::vec3(0.0f),
                                           glm::quat(1, 0, 0, 0), physics::Static);
            const uint32_t b = physics::body_create_box(&w, glm::vec3(0, 3.0f + a * 0.013f, 0), glm::vec3(0.1f), physics::Dynamic);
            physics::body_set_velocity(&w, b, glm::vec3(8.0f, -30.0f, 0.0f));
            physics::body_set_continuous(&w, b, continuous);
            for (int i = 0; i < 60; i++) physics::world_step(&w, physics::DPTS);
            glm::vec3 p; glm::quat q;
            physics::body_get_transform(&w, b, &p, &q);
            if (p.y < -0.5f) fell++;
            physics::world_destroy(&w);
        }
        return fell;
    }

    void test_fast_bodies_do_not_tunnel() {
        const int discrete = shots_through_mesh_floor(false);
        const int continuous = shots_through_mesh_floor(true);
        std::printf("tunnelled through the mesh floor: discrete %d/40, continuous %d/40\n", discrete, continuous);
        CHECK(continuous == 0);
    }

    void test_character_lands() {
        physics::World w{};
        CHECK(physics::world_create(&w, physics::WorldConfig{}));
        physics::body_create_box(&w, glm::vec3(0, -1, 0), glm::vec3(10, 1, 10), physics::Static);
        physics::Character c{};
        physics::character_create(&w, &c, glm::vec3(0, 0.5f, 0), 0.3f, 1.8f);
        float vy = 0.0f;
        for (int i = 0; i < 120; i++) {
            vy = physics::character_grounded(&c) ? 0.0f : vy - 9.81f * physics::DPTS;
            physics::character_update(&w, &c, glm::vec3(0, vy, 0), physics::DPTS);
            physics::world_step(&w, physics::DPTS);
        }
        CHECK(physics::character_grounded(&c));
        physics::world_destroy(&w);
    }
}

int main() {
    test_box_falls_and_rests_on_ground();
    test_contact_events_carry_user_values();
    test_mesh_body_catches_box();
    test_body_from_renderable();
    test_fast_bodies_do_not_tunnel();
    test_character_lands();
    return TEST_RESULT();
}
