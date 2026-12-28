// Headless checks for the H requirements of docs/GDD.md. Each test names the IDs it covers.
#include <cmath>
#include <cstring>

#include <glm/gtc/constants.hpp>

#include "test.hpp"
#include "sim.hpp"

using namespace rats;

namespace {
    constexpr float WEST = -glm::half_pi<float>();   // yaw facing -X
    constexpr float EAST = glm::half_pi<float>();

    struct Yard {
        Sim sim;
        PlayerInput in[tune::MAX_PLAYERS];

        explicit Yard(int contract = 0, int players = 1) {
            sim_create(&sim, contract);
            for (int i = 0; i < players; i++) sim_add_player(&sim, "tester");
            run(0.5f);
        }
        ~Yard() { sim_destroy(&sim); }

        GameState& s() { return sim.state; }
        void run(float seconds) {
            for (int i = 0; i < int(seconds * 60.0f + 0.5f); i++) {
                for (int p = 0; p < tune::MAX_PLAYERS; p++) sim_set_input(&sim, p, in[p]);
                sim_step(&sim);
            }
        }
        void press(Press what, int player = 0) {
            in[player].presses[what]++;
            run(2.0f / 60.0f);
        }
        void stand(glm::vec3 at, float yaw, int player = 0) {
            in[player].yaw = yaw;
            sim_teleport_player(&sim, player, at + glm::vec3(0, 0.5f, 0), yaw);
            run(0.3f);
        }
        // Puts a thing somewhere and lets the stations notice it.
        void drop(uint16_t id, glm::vec3 at) {
            sim_move_prop(&sim, id, at);
            run(0.1f);
        }
        uint16_t first(Kind k) {
            for (const Prop& p : s().props) if (p.kind == k) return p.id;
            return 0;
        }
        uint16_t bucket_with(Content c) {
            for (const Prop& p : s().props) if (p.kind == Kind::Bucket && p.content == c) return p.id;
            return 0;
        }
        void load_mixer(int cement, int sand, int gravel, int water) {
            const glm::vec3 drum = yard::MIXER + glm::vec3(0, 1.8f, 0);
            for (int i = 0; i < cement; i++) drop(sim_spawn_prop(&sim, Kind::Cement, drum), drum);
            for (int i = 0; i < sand; i++) drop(sim_spawn_prop(&sim, Kind::Sand, drum), drum);
            for (int i = 0; i < gravel; i++) drop(sim_spawn_prop(&sim, Kind::Gravel, drum), drum);
            for (int i = 0; i < water; i++) {
                const uint16_t b = bucket_with(Content::Empty);
                stand(yard::TAP + glm::vec3(0, 0, -1.3f), glm::pi<float>());
                drop(b, s().players[0].pos + forward_of(glm::pi<float>()) * 0.7f);
                press(PressGrab);
                press(PressUse);       // fill at the tap
                CHECK(find_prop(s(), b)->content == Content::Water);
                press(PressGrab);
                drop(b, drum);
            }
        }
        void mix_batch() {
            load_mixer(1, 2, 2, 1);
            stand(yard::LEVER + glm::vec3(1.0f, 0, 0), WEST);
            press(PressUse);
            run(tune::MIX_SECONDS + 0.5f);
        }
    };

    void test_walk_and_jump() {   // MOV-02
        Yard y;
        y.stand({0, 0, 9}, 0.0f);
        const float z = y.s().players[0].pos.z;
        y.in[0].move_y = 1.0f;
        y.run(1.0f);
        CHECK(z - y.s().players[0].pos.z > 3.0f);
        y.in[0].move_y = 0.0f;
        y.in[0].buttons = BtnJump;
        float top = 0.0f;
        for (int i = 0; i < 40; i++) { y.run(1.0f / 60.0f); top = std::max(top, y.s().players[0].pos.y); }
        CHECK(top > 1.3f);
    }

    void test_respawn() {   // MOV-07
        Yard y;
        y.stand({10, 0, 10}, 0.0f);
        y.press(PressRespawn);
        CHECK(glm::distance(y.s().players[0].pos, yard::SPAWN) < 2.5f);
    }

    void test_grab_carry_throw() {   // MOV-03, MOV-05
        Yard y;
        y.stand({8, 0, 9}, 0.0f);
        const uint16_t id = sim_spawn_prop(&y.sim, Kind::Sand, y.s().players[0].pos + glm::vec3(0, 0, -0.9f));
        y.run(0.5f);
        y.press(PressGrab);
        CHECK(y.s().players[0].held == id);
        y.in[0].move_y = 1.0f;
        y.run(1.5f);
        y.in[0].move_y = 0.0f;
        y.run(0.5f);
        CHECK(glm::distance(find_prop(y.s(), id)->pos, y.s().players[0].pos) < 1.4f);
        CHECK(find_prop(y.s(), id)->pos.y > 0.5f);
        const float z = find_prop(y.s(), id)->pos.z;
        y.press(PressThrow);
        y.run(1.0f);
        CHECK(y.s().players[0].held == 0);
        CHECK(z - find_prop(y.s(), id)->pos.z > 2.0f);
    }

    void test_panel_needs_two() {   // MOV-04
        float height[2];
        for (int n = 1; n <= 2; n++) {
            Yard y(0, n);
            const uint16_t id = sim_spawn_prop(&y.sim, Kind::PanelWall, {10, 1.02f, 10});
            y.run(0.5f);
            for (int p = 0; p < n; p++) {
                const float side = p ? 1.0f : -1.0f;
                y.stand({10 + side * (n == 2 ? 0.8f : 0.0f), 0, 11.0f}, 0.0f, p);
                y.press(PressGrab, p);
                CHECK(y.s().players[p].held == id);
            }
            for (int p = 0; p < n; p++) y.in[p].pitch = 0.4f;
            y.run(2.0f);
            height[n - 1] = find_prop(y.s(), id)->pos.y;
        }
        CHECK(height[0] < 1.25f);                 // one rat cannot lift it off the ground
        CHECK(height[1] > height[0] + 0.3f);      // two can
    }

    void test_dispenser_and_scrap() {   // PRD-12 and the sources
        Yard y;
        y.stand(yard::SAND + glm::vec3(1.5f, 0, 0), WEST);
        y.press(PressUse);
        const uint16_t id = y.s().players[0].held;
        CHECK(id != 0 && find_prop(y.s(), id)->kind == Kind::Sand);
        y.press(PressGrab);
        y.drop(id, yard::SCRAP + glm::vec3(0, 0.5f, 0));
        CHECK(find_prop(y.s(), id) == nullptr);
    }

    void test_mixing() {   // PRD-01, PRD-03, PRD-04, PRD-05
        Yard good;
        good.mix_batch();
        CHECK(good.s().mixer.state == MixerState::Ready);
        CHECK(good.s().mixer.quality > 0.99f);
        CHECK(good.s().mixer.buckets_left == tune::BUCKETS_PER_BATCH);
        const uint16_t b = good.bucket_with(Content::Empty);
        good.drop(b, yard::SPOUT + glm::vec3(0, 0.4f, 0));
        CHECK(find_prop(good.s(), b)->content == Content::Concrete);
        CHECK(good.s().mixer.buckets_left == tune::BUCKETS_PER_BATCH - 1);

        Yard bad;
        bad.load_mixer(3, 0, 0, 0);
        bad.stand(yard::LEVER + glm::vec3(1.0f, 0, 0), WEST);
        bad.press(PressUse);
        bad.run(tune::MIX_SECONDS + 0.5f);
        CHECK(bad.s().mixer.quality < tune::MIX_MIN_QUALITY);

        Yard crank;
        crank.load_mixer(1, 2, 2, 0);
        crank.stand(yard::LEVER + glm::vec3(1.0f, 0, 0), WEST);
        crank.press(PressUse);
        crank.stand(yard::CRANK + glm::vec3(1.0f, 0, 0), WEST);
        crank.in[0].buttons = BtnUse;
        crank.run(tune::MIX_SECONDS * 0.5f + 0.5f);
        CHECK(crank.s().mixer.state == MixerState::Ready);
    }

    // Returns the quality of a panel made in mold 0.
    float make_panel(Yard& y, bool rebar, int tamps, bool steam) {
        y.mix_batch();
        const glm::vec3 above = yard::MOLD[0] + glm::vec3(0, 0.6f, 0);
        if (rebar) {
            y.drop(sim_spawn_prop(&y.sim, Kind::Rebar, above), above);
            CHECK(y.s().molds[0].rebar);
        }
        for (int i = 0; i < tune::BUCKETS_PER_PANEL; i++) {
            const uint16_t b = y.bucket_with(Content::Empty);
            y.drop(b, yard::SPOUT + glm::vec3(0, 0.4f, 0));
            y.drop(b, above);
        }
        CHECK(y.s().molds[0].buckets == tune::BUCKETS_PER_PANEL);
        for (int i = 0; i < tamps; i++) {
            y.stand(yard::MOLD[0] + glm::vec3(0, 0.1f, 0), 0.0f);
            y.in[0].buttons = BtnJump;
            y.run(0.15f);
            y.in[0].buttons = 0;
            y.run(1.2f);
        }
        if (steam) {
            y.stand(yard::VALVE[0] + glm::vec3(1.0f, 0, 0), WEST);
            y.in[0].buttons = BtnUse;
            y.run(tune::CURE_SECONDS / tune::STEAM_MULTIPLIER + 0.5f);
            y.in[0].buttons = 0;
        } else {
            y.run(tune::CURE_SECONDS + 0.5f);
        }
        CHECK(y.s().molds[0].cure >= 1.0f);
        y.stand(yard::MOLD_PANEL[0] + glm::vec3(-1.0f, 0, 0), EAST);
        y.press(PressUse);
        CHECK(y.s().molds[0].buckets == 0);
        const uint16_t panel = y.first(Kind::PanelWall);
        CHECK(panel != 0);
        return panel ? find_prop(y.s(), panel)->quality : 0.0f;
    }

    void test_molding() {   // PRD-06 .. PRD-11
        Yard a;
        a.stand(yard::MOLD_PANEL[0] + glm::vec3(-1.0f, 0, 0), EAST);
        a.press(PressUse);
        CHECK(a.s().molds[0].type == Kind::PanelWindow);

        Yard best;
        const float q_best = make_panel(best, true, 4, true);
        CHECK(q_best > 0.9f);
        Yard lazy;
        const float q_lazy = make_panel(lazy, false, 0, false);
        CHECK(std::fabs(q_lazy - (0.8f - tune::REBAR_PENALTY)) < 0.02f);
    }

    uint16_t spawn_panel(Yard& y, Kind k, glm::vec3 at, float yaw, float quality = 0.9f) {
        const uint16_t id = sim_spawn_prop(&y.sim, k, at, yaw_quat(yaw));
        find_prop(y.s(), id)->quality = quality;
        return id;
    }

    void test_snap_and_order() {   // ASM-01, ASM-02, ASM-03
        Yard y;
        const Contract& c = contracts()[0];
        const Slot& roof = c.slots[3];
        spawn_panel(y, Kind::PanelSlab, roof.pos + glm::vec3(0, 0.1f, 0), 0.0f);
        CHECK(!slot_open(c, y.s().slots, 3));
        CHECK(snap_slot(y.s(), y.s().props.back()) == -1);
        sim_remove_prop(&y.sim, y.s().props.back().id);

        const Slot& back = c.slots[0];
        const uint16_t wall = spawn_panel(y, Kind::PanelWall, back.pos + glm::vec3(0.2f, 0.05f, 0.25f), 0.1f);
        y.run(1.5f);
        CHECK(y.s().slots[0].prop == wall);
        CHECK(glm::distance(find_prop(y.s(), wall)->pos, back.pos) < 0.001f);

        const uint16_t far_off = spawn_panel(y, Kind::PanelWall, c.slots[1].pos + glm::vec3(0, 0.05f, 2.0f), c.slots[1].yaw);
        y.run(1.0f);
        CHECK(y.s().slots[1].prop != far_off);
    }

    void test_crane() {   // ASM-04
        Yard y;
        const Slot& back = contracts()[0].slots[0];
        const uint16_t wall = spawn_panel(y, Kind::PanelWall, {1.0f, 1.05f, -1.32f}, 0.0f);
        y.run(0.5f);
        y.stand(yard::CONSOLE + glm::vec3(0, 0, 1.0f), 0.0f);
        y.press(PressUse);
        CHECK(y.s().crane.operator_player == 0);

        const auto drive = [&](glm::vec3 target) {
            for (int i = 0; i < 600; i++) {
                const glm::vec3 d = target - y.s().crane.hook;
                if (glm::length(d) < 0.08f) break;
                y.in[0].move_x = glm::clamp(d.x * 3.0f, -1.0f, 1.0f);    // yaw 0: right = +X, forward = -Z
                y.in[0].move_y = glm::clamp(-d.z * 3.0f, -1.0f, 1.0f);
                y.in[0].buttons = uint8_t(d.y > 0.04f ? BtnJump : d.y < -0.04f ? BtnDown : 0);
                y.run(1.0f / 60.0f);
            }
            y.in[0].move_x = y.in[0].move_y = 0.0f;
            y.in[0].buttons = 0;
            y.run(1.0f);
        };
        drive({1.0f, 2.4f, -1.32f});
        y.press(PressGrab);
        CHECK(y.s().crane.attached == wall);
        drive({1.0f, 4.5f, -1.32f});
        CHECK(find_prop(y.s(), wall)->pos.y > 2.5f);
        drive({back.pos.x, 4.5f, back.pos.z});
        drive({back.pos.x, back.pos.y + 1.3f, back.pos.z});
        y.press(PressGrab);
        y.run(1.0f);
        CHECK(y.s().slots[0].prop == wall);
        y.press(PressUse);
        CHECK(y.s().crane.operator_player == NOBODY);
    }

    void test_mortar_and_loose_panels() {   // ASM-05
        Yard y;
        const Slot& back = contracts()[0].slots[0];
        const uint16_t wall = spawn_panel(y, Kind::PanelWall, back.pos, 0.0f);
        CHECK(sim_place_panel(&y.sim, wall, 0));
        // a flying sack shakes it loose
        const uint16_t sack = sim_spawn_prop(&y.sim, Kind::Cement, back.pos + glm::vec3(0, 0, 1.5f));
        physics::body_set_velocity(&y.sim.world, y.sim.bodies[sack].handle, {0, 1.5f, -12.0f});
        y.run(0.15f);
        CHECK(y.s().slots[0].prop == 0);

        y.run(1.0f);
        sim_remove_prop(&y.sim, sack);
        sim_move_prop(&y.sim, wall, back.pos + glm::vec3(0, 0.02f, 0));
        CHECK(sim_place_panel(&y.sim, wall, 0));
        const uint16_t trowel = y.first(Kind::Trowel);
        y.stand({back.pos.x, 0.2f, back.pos.z + 1.2f}, 0.0f);
        y.drop(trowel, y.s().players[0].pos + glm::vec3(0, 0.1f, -0.5f));
        y.press(PressGrab);
        CHECK(y.s().players[0].held == trowel);
        y.press(PressUse);
        CHECK(y.s().slots[0].mortared);
    }

    void test_knockdown() {   // MOV-06
        Yard y;
        y.stand({10, 0, 10}, 0.0f);
        const uint16_t sack = sim_spawn_prop(&y.sim, Kind::Cement, y.s().players[0].pos + glm::vec3(0, 0.3f, -1.5f));
        physics::body_set_velocity(&y.sim.world, y.sim.bodies[sack].handle, {0, 0.5f, 10.0f});
        y.run(0.3f);
        CHECK(y.s().players[0].knocked > 0.0f);
    }

    void test_contracts_and_scoring() {   // ASM-06, CON-01, CON-03, CON-04, CON-06
        for (int id = 0; id < int(contracts().size()); id++) {
            Yard y(id);
            const Contract& c = contracts()[size_t(id)];
            // fill in support order, the way players have to
            std::vector<uint16_t> ids(c.slots.size(), 0);
            for (size_t n = 0; n < c.slots.size(); n++) {
                CHECK(slot_open(c, y.s().slots, int(n)));
                ids[n] = spawn_panel(y, c.slots[n].kind, c.slots[n].pos, c.slots[n].yaw, 0.9f);
                CHECK(sim_place_panel(&y.sim, ids[n], int(n)));
            }
            y.run(0.2f);
            CHECK(!y.s().contract.done);        // nothing is mortared yet
            for (SlotState& s : y.s().slots) s.mortared = true;
            y.run(0.1f);
            CHECK(y.s().contract.done == (c.deadline > 0.0f));
            if (c.deadline > 0.0f) {
                CHECK(y.s().contract.stars == 3);
                CHECK(y.s().contract.pay > c.base_pay);
            }
        }
        const Contract& c = contracts()[0];
        ContractState on_time{0, c.deadline - 1, true, 0, 0, 0.9f}, late = on_time, sloppy = on_time;
        late.time = c.deadline + 150;
        sloppy.quality = 0.1f;
        score(c, &on_time);
        score(c, &late);
        score(c, &sloppy);
        CHECK(late.pay < on_time.pay && late.stars == 2);
        CHECK(sloppy.stars == 0);
    }

    // M5: contract 1 from raw materials to payday, using only what a player can do (items are carried
    // to the stations by the test, everything else goes through inputs).
    void test_full_contract_with_the_crane() {
        Yard y;
        const Contract& c = contracts()[0];

        const auto pour_and_cure = [&](int mold) {
            const glm::vec3 above = yard::MOLD[mold] + glm::vec3(0, 0.6f, 0);
            y.drop(sim_spawn_prop(&y.sim, Kind::Rebar, above), above);
            for (int i = 0; i < tune::BUCKETS_PER_PANEL; i++) {
                const uint16_t b = y.bucket_with(Content::Empty);
                y.drop(b, yard::SPOUT + glm::vec3(0, 0.4f, 0));
                y.drop(b, above);
            }
            y.run(tune::CURE_SECONDS + 0.5f);
            y.stand(yard::MOLD_PANEL[mold] + glm::vec3(-1.0f, 0, 0), EAST);
            y.press(PressUse);
            y.run(1.0f);
        };
        const auto drive = [&](glm::vec3 target) {
            for (int i = 0; i < 900; i++) {
                const glm::vec3 d = target - y.s().crane.hook;
                if (glm::length(d) < 0.06f) break;
                y.in[0].move_x = glm::clamp(d.x * 3.0f, -1.0f, 1.0f);
                y.in[0].move_y = glm::clamp(-d.z * 3.0f, -1.0f, 1.0f);
                y.in[0].buttons = uint8_t(d.y > 0.04f ? BtnJump : d.y < -0.04f ? BtnDown : 0);
                y.run(1.0f / 60.0f);
            }
            y.in[0].move_x = y.in[0].move_y = 0.0f;
            y.in[0].buttons = 0;
            y.run(1.5f);
        };
        const auto crane_to_slot = [&](int slot) {
            const Slot& s = c.slots[size_t(slot)];
            uint16_t id = 0;
            for (const Prop& p : y.s().props)
                if (p.kind == s.kind && !(p.flags & PropSlotted)) id = p.id;
            CHECK(id != 0);
            if (!id) return;
            y.stand(yard::CONSOLE + glm::vec3(0, 0, 1.0f), 0.0f);
            y.press(PressUse);
            const glm::vec3 at = find_prop(y.s(), id)->pos;
            const float top = prop_half_extents(s.kind).y + 0.25f;
            drive({at.x, 6.0f, at.z});
            drive({at.x, at.y + top, at.z});
            y.press(PressGrab);
            CHECK(y.s().crane.attached == id);
            drive({y.s().crane.hook.x, 6.5f, y.s().crane.hook.z});
            const int turn = std::fabs(s.yaw) > 0.1f ? 1 : 0;
            while ((y.s().crane.turn & 1) != turn) y.press(PressRotate);
            drive({s.pos.x, 6.5f, s.pos.z});
            drive({s.pos.x, s.pos.y + top + 0.1f, s.pos.z});
            y.press(PressGrab);
            y.run(2.0f);
            CHECK(y.s().slots[size_t(slot)].prop == id);
            y.press(PressUse);
        };

        y.mix_batch();
        pour_and_cure(0);
        crane_to_slot(0);
        pour_and_cure(0);
        crane_to_slot(1);
        y.mix_batch();
        pour_and_cure(0);
        crane_to_slot(2);
        pour_and_cure(1);
        crane_to_slot(3);

        const uint16_t trowel = y.first(Kind::Trowel);
        for (int i = 0; i < int(c.slots.size()); i++) {
            const Slot& s = c.slots[size_t(i)];
            // outside the shelter, next to the panel
            const glm::vec3 out[4] = {{0, 0, -1.2f}, {-1.2f, 0, 0}, {1.2f, 0, 0}, {0, 0, 2.0f}};
            const float yaw[4] = {glm::pi<float>(), EAST, WEST, 0.0f};
            y.stand({s.pos.x + out[i].x, 0.0f, s.pos.z + out[i].z}, yaw[i]);
            if (y.s().players[0].held != trowel) {
                y.drop(trowel, y.s().players[0].pos + forward_of(yaw[i]) * 0.5f);
                y.press(PressGrab);
            }
            y.press(PressUse);
            CHECK(y.s().slots[size_t(i)].mortared);
        }
        y.run(0.2f);
        CHECK(y.s().contract.done);
        CHECK(y.s().contract.stars >= 2);
        CHECK(y.s().contract.quality > 0.7f);
    }

    void test_players_come_and_go() {   // NET-03 capacity, NET-06 drop on leave
        Yard y(0, 4);
        CHECK(sim_add_player(&y.sim, "fifth") == -1);
        const uint16_t id = sim_spawn_prop(&y.sim, Kind::Sand, y.s().players[3].pos + glm::vec3(0, 0, -0.8f));
        y.run(0.3f);
        y.press(PressGrab, 3);
        CHECK(y.s().players[3].held == id);
        sim_remove_player(&y.sim, 3);
        y.run(0.3f);
        CHECK((find_prop(y.s(), id)->flags & PropHeld) == 0);
        CHECK(sim_add_player(&y.sim, "again") == 3);
    }
}

#define RUN(t) do { const int before = g_failures; t(); std::printf("%s %s\n", g_failures == before ? "pass" : "FAIL", #t); std::fflush(stdout); } while (0)

int main() {
    RUN(test_walk_and_jump);
    RUN(test_respawn);
    RUN(test_grab_carry_throw);
    RUN(test_panel_needs_two);
    RUN(test_dispenser_and_scrap);
    RUN(test_mixing);
    RUN(test_molding);
    RUN(test_snap_and_order);
    RUN(test_crane);
    RUN(test_mortar_and_loose_panels);
    RUN(test_knockdown);
    RUN(test_contracts_and_scoring);
    RUN(test_players_come_and_go);
    RUN(test_full_contract_with_the_crane);
    return TEST_RESULT();
}
