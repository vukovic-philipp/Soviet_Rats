// Headless checks for the H requirements of docs/GDD.md. Each test names the IDs it covers.
#include <cmath>
#include <cstdlib>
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
            in[player].pitch = 0.0f;
            sim_teleport_player(&sim, player, at + glm::vec3(0, 0.5f, 0), yaw);
            run(0.3f);
        }
        void look_at(glm::vec3 target, int player = 0) {
            const glm::vec3 d = glm::normalize(target - eye_of(s().players[player]));
            in[player].yaw = std::atan2(d.x, -d.z);
            in[player].pitch = std::asin(d.y);
            run(1.0f / 60.0f);
        }
        void grab(uint16_t id, int player = 0) {
            look_at(find_prop(s(), id)->pos, player);
            press(PressGrab, player);
            CHECK(s().players[player].held == id);
        }
        void drive(int vehicle, int player = 0) {
            const glm::vec3 seat = vehicle_eye(s(), vehicle);
            const glm::vec3 left = s().vehicles[vehicle].rot * glm::vec3(-1, 0, 0);
            glm::vec3 at = seat + left * 1.3f;
            at.y = ground_height(at.x, at.z);
            stand(at, 0.0f, player);
            look_at(seat, player);
            press(PressUse, player);
            CHECK(s().players[player].vehicle == vehicle);
        }
        void park(int vehicle, glm::vec3 pos, float yaw) {
            sim.state.vehicles[vehicle].pos = pos;
            sim.state.vehicles[vehicle].rot = yaw_quat(yaw);
            physics::body_set_transform(&sim.world, sim.vehicles[vehicle].body.body, pos, yaw_quat(yaw));
            run(0.5f);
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
        // Puts ingredients into the drum of the cement truck.
        void load_drum(int cement, int sand, int gravel, int water) {
            const glm::vec3 in_hopper = hopper(truck(s()));
            for (int i = 0; i < cement; i++) drop(sim_spawn_prop(&sim, Kind::Cement, in_hopper), in_hopper);
            for (int i = 0; i < sand; i++) drop(sim_spawn_prop(&sim, Kind::Sand, in_hopper), in_hopper);
            for (int i = 0; i < gravel; i++) drop(sim_spawn_prop(&sim, Kind::Gravel, in_hopper), in_hopper);
            for (int i = 0; i < water; i++) {
                const uint16_t b = bucket_with(Content::Empty);
                stand(yard::TAP + glm::vec3(0, 0, -1.3f), glm::pi<float>());
                drop(b, s().players[0].pos + forward_of(glm::pi<float>()) * 0.7f);
                grab(b);
                press(PressUse);       // fill at the tap
                CHECK(find_prop(s(), b)->content == Content::Water);
                press(PressGrab);
                drop(b, in_hopper);
            }
        }
        void behind_truck() {
            const Vehicle& t = truck(s());
            glm::vec3 at = t.pos + t.rot * glm::vec3(0, 0, 3.6f);
            at.y = 0.0f;
            stand(at, 0.0f);
            look_at(hopper(t));
        }
        void mix_batch() {
            load_drum(1, 2, 2, 1);
            behind_truck();
            press(PressUse);
            CHECK(truck(s()).mixer.state == MixerState::Mixing);
            run(tune::MIX_SECONDS + 0.5f);
        }
        void take_concrete(uint16_t bucket) {
            behind_truck();
            drop(bucket, s().players[0].pos + glm::vec3(0, 0.1f, 0) + forward_of(in[0].yaw) * 0.7f);
            grab(bucket);
            look_at(chute_tip(truck(s())));
            press(PressUse);
            CHECK(find_prop(s(), bucket)->content == Content::Concrete);
            press(PressGrab);
        }
        glm::vec3 mold_point(int m, glm::vec3 local) {
            const Prop* p = find_prop(s(), s().molds[m].prop);
            return p->pos + p->rot * local;
        }
        void at_mold(int m, glm::vec3 local) {      // in front of its lever or valve
            glm::vec3 at = mold_point(m, local + glm::vec3(-1.1f, 0, 0));
            at.y = ground_height(at.x, at.z);
            stand(at, 0.0f);
            look_at(mold_point(m, local));
        }

        // --- mobile crane, driven through player input ------------------------------------------------
        void steer_crane(float x, float y, uint8_t buttons = 0) {
            in[0].move_x = glm::clamp(x, -1.0f, 1.0f);
            in[0].move_y = glm::clamp(y, -1.0f, 1.0f);
            in[0].buttons = buttons;
            run(1.0f / 60.0f);
        }
        void hook_height(float y) {
            for (int i = 0; i < 1200; i++) {
                const Hoist& h = mobile_crane(s()).hoist;
                const float d = y - (h.tip.y - h.rope);
                if (std::fabs(d) < 0.04f) break;
                steer_crane(0, 0, d > 0 ? BtnJump : BtnDown);
            }
            steer_crane(0, 0);
        }
        // Brings the boom tip over a point, keeping it well above the building.
        void boom_over(glm::vec3 to) {
            const Vehicle& c = mobile_crane(s());
            const glm::vec3 local = glm::inverse(c.rot) * (to - c.pos) - BOOM_PIVOT;
            const float r = glm::length(glm::vec2(local.x, local.z));
            const float reach = glm::clamp(std::sqrt(r * r + 36.0f), tune::BOOM_MIN, tune::BOOM_MAX);
            const float height = mobile_crane(s()).hoist.tip.y - mobile_crane(s()).hoist.rope;
            const float lift = std::acos(glm::clamp(r / reach, 0.0f, 1.0f)), swing = std::atan2(local.x, -local.z);
            for (int i = 0; i < 900 && std::fabs(lift - c.lift) > 0.005f; i++) steer_crane(0, (c.lift - lift) * 40.0f);
            for (int i = 0; i < 900 && std::fabs(reach - c.reach) > 0.02f; i++) steer_crane(0, (reach - c.reach) * 20.0f, BtnSprint);
            hook_height(height);                       // luffing moves the hook up and down as well
            for (int i = 0; i < 1500; i++) {
                const float error = std::remainder(swing - c.swing, glm::two_pi<float>());
                if (std::fabs(error) < 0.004f && std::fabs(sim.vehicles[0].slew) < 0.02f) break;
                steer_crane(error * 1.6f, 0);
            }
            steer_crane(0, 0);
            run(4.0f);
        }
        void take_crane(glm::vec3 pos, float yaw) {
            park(0, pos, yaw);
            drive(0);
            press(PressThrow);
            CHECK(s().vehicles[0].working);
        }
        void hook_up(uint16_t id) {
            const Prop* p = find_prop(s(), id);
            const glm::vec3 at = p->pos + p->rot * lift_points(p->kind)[0];
            boom_over(at);
            hook_height(at.y + 0.1f);
            press(PressGrab);
            CHECK(mobile_crane(s()).hoist.attached == id);
            hook_height(at.y + 3.4f);
        }
        void set_down(glm::vec3 at, bool quarter) {
            while ((mobile_crane(s()).hoist.turn & 1) != int(quarter)) press(PressRotate);
            const Prop* p = find_prop(s(), mobile_crane(s()).hoist.attached);
            if (!p) return;
            const float top = lift_points(p->kind)[0].y;
            boom_over(at);
            hook_height(at.y + top + 0.1f);
            run(3.0f);
            press(PressGrab);
            run(2.0f);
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
        y.grab(id);
        y.in[0].pitch = 0.0f;
        y.in[0].move_y = 1.0f;
        y.run(1.5f);
        y.in[0].move_y = 0.0f;
        y.run(0.5f);
        CHECK(glm::distance(find_prop(y.s(), id)->pos, y.s().players[0].pos) < 1.5f);
        CHECK(find_prop(y.s(), id)->pos.y > 0.4f);
        const float z = find_prop(y.s(), id)->pos.z;
        y.press(PressThrow);
        y.run(1.0f);
        CHECK(y.s().players[0].held == 0);
        CHECK(z - find_prop(y.s(), id)->pos.z > 2.0f);
    }

    // MOV-04: grabbed at one end a bar trails the other end over the ground; in the middle it balances.
    void test_things_hang_from_where_they_are_held() {
        for (const bool middle : {false, true}) {
            Yard y;
            y.stand({9, 0, 14}, 0.0f);
            const uint16_t id = sim_spawn_prop(&y.sim, Kind::Rebar, middle ? glm::vec3(9, 0.1f, 12.9f) : glm::vec3(9, 0.1f, 12.1f),
                                               middle ? glm::quat(1, 0, 0, 0) : yaw_quat(glm::half_pi<float>()));
            y.run(0.5f);
            const auto end = [&](float side) {
                const Prop* p = find_prop(y.s(), id);
                return p->pos + p->rot * glm::vec3(0.8f * side, 0, 0);
            };
            const float near_side = end(1).z > end(-1).z ? 1.0f : -1.0f;
            y.look_at(middle ? find_prop(y.s(), id)->pos : end(near_side) * 0.98f + find_prop(y.s(), id)->pos * 0.02f);
            y.press(PressGrab);
            CHECK(y.s().players[0].held == id);
            y.in[0].pitch = 0.1f;
            y.in[0].yaw = middle ? 0.0f : glm::pi<float>();          // turn round and pull it along
            y.run(1.0f);
            const glm::vec3 from = find_prop(y.s(), id)->pos;
            y.in[0].move_y = 1.0f;
            y.run(1.5f);
            CHECK(y.s().players[0].held == id);
            CHECK(glm::distance(from, find_prop(y.s(), id)->pos) > 2.0f);
            const float high = std::max(end(1).y, end(-1).y), low = std::min(end(1).y, end(-1).y);
            if (middle) CHECK(high - low < 0.25f && low > 0.4f);
            else CHECK(low < 0.2f && high > 0.5f);
        }
    }

    void test_panel_needs_two() {   // MOV-04
        float bottom[2], pace[2];
        for (int n = 1; n <= 2; n++) {
            Yard y(0, n);
            const uint16_t id = sim_spawn_prop(&y.sim, Kind::PanelWall, {12, 1.02f, 10});
            y.run(0.5f);
            for (int p = 0; p < n; p++) {
                const float side = p ? 0.9f : -0.9f;
                y.stand({12 + side, 0, 11.0f}, 0.0f, p);
                y.look_at({12 + side, 1.0f, 10.1f}, p);
                y.press(PressGrab, p);
                CHECK(y.s().players[p].held == id);
            }
            for (int p = 0; p < n; p++) { y.in[p].yaw = 0.0f; y.in[p].pitch = 0.4f; }
            y.run(2.0f);
            const Prop* wall = find_prop(y.s(), id);
            bottom[n - 1] = 1e9f;
            for (float x : {-1.2f, 1.2f}) bottom[n - 1] = std::min(bottom[n - 1], (wall->pos + wall->rot * glm::vec3(x, -1.0f, 0)).y);
            pace[n - 1] = carry_speed(y.s().players[0]);
        }
        CHECK(bottom[0] < 0.08f);                 // alone, one side stays on the ground
        CHECK(bottom[1] > 0.15f);                 // two carry it
        CHECK(pace[0] < pace[1] && pace[1] < 0.95f);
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

    void test_debris_container() {   // PRD-12: what is in it goes, what lies beside it stays
        Yard y;
        const auto put = [&](Kind kind, glm::vec3 at) {
            const uint16_t id = sim_spawn_prop(&y.sim, kind, yard::SCRAP + at);
            y.run(1.5f);
            return find_prop(y.s(), id) == nullptr;
        };
        for (float x : {-1.2f, 0.0f, 0.9f, 1.4f}) CHECK(put(Kind::Sand, {x, 1.5f, 0.0f}));
        CHECK(put(Kind::PanelWall, {0.0f, 2.6f, 0.0f}));
        CHECK(!put(Kind::Sand, {0.0f, 0.3f, 1.5f}));
        CHECK(!put(Kind::Sand, {-2.1f, 0.3f, 0.0f}));
        CHECK(!put(Kind::Sand, {2.2f, 0.3f, 0.0f}));
        CHECK(!put(Kind::Gravel, {1.55f, 0.2f, 0.0f}));      // under the sloping end

        // a rat that climbs in gets out again
        y.stand(yard::SCRAP + glm::vec3(-0.6f, 0.4f, 0.0f), WEST);
        y.in[0].move_y = 1.0f;
        y.in[0].buttons = BtnJump;
        y.run(2.0f);
        CHECK(y.s().players[0].pos.x < yard::SCRAP.x - 2.0f);
    }

    void test_site_fence() {   // WLD-05: wire, but nothing gets through
        Yard y;
        y.stand({-12.0f, 0.0f, -tune::YARD_HALF + 2.0f}, 0.0f);
        y.in[0].move_y = 1.0f;
        y.run(3.0f);
        CHECK(y.s().players[0].pos.z > -tune::YARD_HALF);
        y.in[0].move_y = 0.0f;
        int through = 0;
        for (const Kind kind : {Kind::Sand, Kind::Cement, Kind::Bucket, Kind::Rebar, Kind::Trowel})
            for (float x : {-13.1f, -12.4f, -11.7f}) {
                const uint16_t id = sim_spawn_prop(&y.sim, kind, {x, 1.0f, -tune::YARD_HALF + 2.0f});
                physics::body_set_velocity(&y.sim.world, y.sim.bodies[id].handle, {0.0f, 1.0f, -tune::THROW_SPEED});
                y.run(0.8f);
                through += find_prop(y.s(), id)->pos.z < -tune::YARD_HALF;
            }
        CHECK(through == 0);
        const int k = int(VehicleKind::Cargo);
        y.park(k, {-14.0f, 0.2f, -10.0f}, 0.0f);
        y.drive(k);
        y.in[0].move_y = 1.0f;
        y.run(6.0f);
        CHECK(y.s().vehicles[k].pos.z > -tune::YARD_HALF + 2.5f);       // its nose is 3.5 m ahead
        CHECK((y.s().vehicles[k].rot * glm::vec3(0, 1, 0)).y > 0.9f);
    }

    void test_mixing() {   // PRD-01, PRD-03, PRD-04, PRD-05
        Yard good;
        good.mix_batch();
        const Mixer& m = truck(good.s()).mixer;
        CHECK(m.state == MixerState::Ready);
        CHECK(m.quality > 0.99f);
        CHECK(m.buckets_left == tune::BUCKETS_PER_BATCH);
        good.take_concrete(good.bucket_with(Content::Empty));
        CHECK(m.buckets_left == tune::BUCKETS_PER_BATCH - 1);

        Yard bad;
        bad.load_drum(3, 0, 0, 0);
        bad.behind_truck();
        bad.press(PressUse);
        bad.run(tune::MIX_SECONDS + 0.5f);
        CHECK(truck(bad.s()).mixer.quality < tune::MIX_MIN_QUALITY);
    }

    // VEH-03: a rat alone can carry every ingredient to the truck and get it into the hopper.
    void test_loading_the_truck_by_paw() {
        const struct { Kind kind; glm::vec3 from; int slot; } items[] = {
            {Kind::Cement, yard::CEMENT, IngCement}, {Kind::Sand, yard::SAND, IngSand}, {Kind::Gravel, yard::GRAVEL, IngGravel}};
        for (const auto& item : items) {
            Yard y;
            y.stand(item.from + glm::vec3(1.6f, 0, 0), WEST);
            y.press(PressUse);
            const uint16_t id = y.s().players[0].held;
            CHECK(id && find_prop(y.s(), id)->kind == item.kind);
            y.behind_truck();
            sim_move_prop(&y.sim, id, y.s().players[0].pos + glm::vec3(0, 0.2f, 0) + forward_of(y.in[0].yaw) * 0.8f);
            if (!y.s().players[0].held) y.grab(id);
            y.look_at(hopper(truck(y.s())));
            y.run(0.8f);                              // lift it first, or it catches on the tail of the truck
            y.in[0].move_y = 1.0f;
            for (int i = 0; i < 20 && !truck(y.s()).mixer.count[item.slot]; i++) y.run(0.1f);
            CHECK(truck(y.s()).mixer.count[item.slot] == 1);
            CHECK(y.s().players[0].held == 0);
        }
    }

    // Returns the quality of a panel made in mold 0.
    float make_panel(Yard& y, bool rebar, int tamps, bool steam) {
        y.mix_batch();
        const glm::vec3 above = y.mold_point(0, {0, 0.7f, 0});
        if (rebar) {
            y.drop(sim_spawn_prop(&y.sim, Kind::Rebar, above), above);
            CHECK(y.s().molds[0].rebar);
        }
        for (int i = 0; i < tune::BUCKETS_PER_PANEL; i++) {
            const uint16_t b = y.bucket_with(Content::Empty);
            y.take_concrete(b);
            y.drop(b, above);
        }
        CHECK(y.s().molds[0].buckets == tune::BUCKETS_PER_PANEL);
        for (int i = 0; i < tamps; i++) {
            y.stand(y.mold_point(0, {0, 0.3f, 0}), 0.0f);
            y.in[0].buttons = BtnJump;
            y.run(0.15f);
            y.in[0].buttons = 0;
            y.run(1.2f);
        }
        if (steam) {
            y.at_mold(0, MOLD_VALVE);
            y.in[0].buttons = BtnUse;
            y.run(tune::CURE_SECONDS / tune::STEAM_MULTIPLIER + 0.5f);
            y.in[0].buttons = 0;
        } else {
            y.run(tune::CURE_SECONDS + 0.5f);
        }
        CHECK(y.s().molds[0].cure >= 1.0f);
        y.at_mold(0, MOLD_LEVER);
        y.press(PressUse);
        CHECK(y.s().molds[0].buckets == 0);
        const uint16_t panel = y.first(Kind::PanelWall);
        CHECK(panel != 0);
        return panel ? find_prop(y.s(), panel)->quality : 0.0f;
    }

    void test_molding() {   // PRD-06 .. PRD-11
        Yard a;
        a.at_mold(0, MOLD_LEVER);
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

    // PRD-06: molds roll when pushed, brake when let go, spill when tipped, and ride on the cargo truck.
    void test_mobile_molds() {
        Yard y;
        const uint16_t id = y.s().molds[1].prop;
        const glm::vec3 home = find_prop(y.s(), id)->pos;
        CHECK(std::fabs(home.y) < 0.05f);
        y.stand(home + glm::vec3(0, 0, 2.3f), 0.0f);
        y.look_at(y.mold_point(1, {0, 0.3f, 1.4f}));
        y.press(PressGrab);
        CHECK(y.s().players[0].held == id);
        y.in[0].yaw = 0.0f;
        y.in[0].move_y = -1.0f;                            // walk backwards, pulling it along
        y.run(4.0f);
        const float pulled = find_prop(y.s(), id)->pos.z - home.z;
        CHECK(pulled > 2.0f);
        CHECK((find_prop(y.s(), id)->rot * glm::vec3(0, 1, 0)).y > 0.95f);
        y.in[0].move_y = 0.0f;
        y.press(PressGrab);
        y.run(0.5f);
        const glm::vec3 left = find_prop(y.s(), id)->pos;
        y.run(3.0f);
        CHECK(glm::distance(left, find_prop(y.s(), id)->pos) < 0.05f);

        // parked on a slope it stays where it is
        Yard slope;
        glm::vec3 hill = on_ground(-34.0f, 0.0f);
        const uint16_t parked = slope.s().molds[0].prop;
        sim_move_prop(&slope.sim, parked, hill + glm::vec3(0, 0.5f, 0));
        slope.run(2.0f);
        hill = find_prop(slope.s(), parked)->pos;
        slope.run(4.0f);
        CHECK(glm::distance(hill, find_prop(slope.s(), parked)->pos) < 0.2f);

        Yard spill;
        Mold& m = spill.s().molds[0];
        m.buckets = 2;
        m.mix = 0.9f;
        sim_move_prop(&spill.sim, m.prop, {14, 2.0f, 10}, glm::angleAxis(1.2f, glm::vec3(1, 0, 0)));
        spill.run(0.1f);
        CHECK(m.buckets == 0 && m.prop != 0);
    }

    void test_mold_on_the_truck() {   // PRD-06, VEH-08
        Yard y;
        const int lorry = int(VehicleKind::Cargo);
        y.park(lorry, {16.0f, 0.1f, 4.0f}, EAST);
        y.take_crane({10.5f, 0.1f, 8.8f}, EAST);
        const uint16_t mold = y.s().molds[1].prop;
        sim_move_prop(&y.sim, mold, {5.0f, 0.05f, 14.5f});
        y.run(0.3f);
        y.s().molds[1].type = Kind::PanelWall;
        y.hook_up(mold);
        const Vehicle& v = y.s().vehicles[lorry];
        const glm::vec3 bed = v.pos + v.rot * glm::vec3(0, 1.17f, 1.55f);
        y.set_down(bed, false);
        const auto on_bed = [&] {
            const glm::vec3 local = glm::inverse(v.rot) * (find_prop(y.s(), mold)->pos - v.pos);
            return std::fabs(local.x) < 0.5f && local.z > 0.5f && local.z < 2.6f && local.y > 1.0f && local.y < 1.5f;
        };
        CHECK(on_bed());
        y.press(PressUse);

        // a wall made up there has no room to stand beside the mold: it comes out lying in it
        y.s().molds[1].buckets = 2;
        y.s().molds[1].cure = 1.0f;
        y.stand(v.pos + glm::vec3(0, 3, 0) + v.rot * glm::vec3(0, 0, 1.5f), 0.0f);
        y.run(1.0f);
        y.look_at(y.mold_point(1, MOLD_LEVER));
        y.press(PressUse);
        CHECK(y.s().molds[1].buckets == 0);
        const uint16_t panel = y.first(Kind::PanelWall);
        CHECK(panel && std::fabs((find_prop(y.s(), panel)->rot * glm::vec3(0, 1, 0)).y) < 0.3f);

        // off over the bridge: the load must still be there on the other side
        y.park(lorry, {bridge_centre().x - 20.0f, 0.1f, ROAD_Z}, EAST);
        sim_move_prop(&y.sim, panel, {0, 0.2f, 14.0f}, glm::angleAxis(1.57f, glm::vec3(1, 0, 0)));
        sim_move_prop(&y.sim, mold, v.pos + v.rot * glm::vec3(0, 1.2f, 1.55f), v.rot * yaw_quat(EAST));
        y.run(1.0f);
        CHECK(on_bed());
        y.drive(lorry);
        y.in[0].move_y = 1.0f;
        y.run(7.0f);
        CHECK(v.pos.x > bridge_centre().x + 14.0f);
        CHECK(on_bed());
    }

    void test_hitboxes_match_the_models() {   // PHY-01
        Yard y;
        physics::RayHit hit{};
        // under the roof of the hut there is air, the roof itself is solid
        const glm::vec3 hut = yard::HUT;
        CHECK(!physics::world_raycast(&y.sim.world, hut + glm::vec3(-3, 1.2f, 0), {1, 0, 0}, 6.0f, &hit));
        CHECK(physics::world_raycast(&y.sim.world, hut + glm::vec3(0.8f, 4, 0), {0, -1, 0}, 3.0f, &hit));
        // the sand heap is a cone: far out it is low
        CHECK(physics::world_raycast(&y.sim.world, yard::SAND + glm::vec3(0, 3, 0), {0, -1, 0}, 5.0f, &hit));
        CHECK(3.0f - hit.distance > 0.7f);
        CHECK(physics::world_raycast(&y.sim.world, yard::SAND + glm::vec3(0, 3, -0.8f), {0, -1, 0}, 5.0f, &hit));
        CHECK(3.0f - hit.distance < 0.4f);
        // a rat walks through a door that is built in, and not through the wall next to it
        for (const bool door : {true, false}) {
            Yard z(1);
            const Slot& slot = contracts()[1].slots[1];
            CHECK(slot.kind == Kind::PanelDoor);
            CHECK(sim_place_panel(&z.sim, spawn_panel(z, Kind::PanelDoor, slot.pos, slot.yaw), 1));
            z.stand({slot.pos.x + (door ? 0.0f : 0.9f), 0.2f, slot.pos.z + 0.75f}, 0.0f);
            z.in[0].move_y = 1.0f;
            z.run(0.5f);
            CHECK((z.s().players[0].pos.z < slot.pos.z - 0.3f) == door);
        }
    }

    void test_crane() {   // ASM-04, VEH-02
        Yard y;
        const Slot& back = contracts()[0].slots[0];
        const uint16_t wall = spawn_panel(y, Kind::PanelWall, {1.0f, 1.05f, -1.32f}, 0.0f);
        y.take_crane({6.0f, 0.1f, -8.0f}, EAST);
        y.hook_up(wall);
        CHECK(find_prop(y.s(), wall)->pos.y > 2.5f);
        CHECK((find_prop(y.s(), wall)->rot * glm::vec3(0, 1, 0)).y > 0.98f);
        y.set_down(back.pos, false);
        CHECK(y.s().slots[0].prop == wall);
        y.press(PressUse);
        CHECK(y.s().vehicles[0].driver == NOBODY);
    }

    // ASM-04: hooked at one edge, a slab lifts there and drags the opposite edge.
    void test_crane_drags_what_it_hooks_at_one_side() {
        Yard y;
        const uint16_t slab = spawn_panel(y, Kind::PanelSlab, {14.0f, 0.15f, 4.0f}, 0.0f);
        y.take_crane({14.0f, 0.1f, 11.0f}, EAST);
        const glm::vec3 edge = find_prop(y.s(), slab)->pos + glm::vec3(0, 0, 1.22f);
        y.boom_over(edge);
        y.hook_height(edge.y + 0.1f);
        y.press(PressGrab);
        CHECK(mobile_crane(y.s()).hoist.attached == slab);
        y.hook_height(1.5f);
        y.run(1.0f);
        const Prop* p = find_prop(y.s(), slab);
        const auto height = [&](float z) { return (p->pos + p->rot * glm::vec3(0, 0, z)).y; };
        CHECK(height(1.32f) > 1.1f && height(-1.32f) < 0.45f);
        const glm::vec3 from = p->pos;
        for (int i = 0; i < 240; i++) y.steer_crane(1.0f, 0);
        CHECK(glm::length(glm::vec2(p->pos.x - from.x, p->pos.z - from.z)) > 1.5f);
        CHECK(mobile_crane(y.s()).hoist.attached == slab);
        CHECK(height(-1.32f) < 0.45f);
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
        y.grab(trowel);
        y.in[0].yaw = 0.0f;
        CHECK(y.s().players[0].held == trowel);
        y.press(PressUse);
        CHECK(y.s().slots[0].mortared);
    }

    void test_knockdown() {   // MOV-06
        Yard y;
        y.stand({10, 0, 10}, 0.0f);
        const uint16_t sack = sim_spawn_prop(&y.sim, Kind::Cement, y.s().players[0].pos + glm::vec3(0, 0.3f, -1.5f));
        physics::body_set_velocity(&y.sim.world, y.sim.bodies[sack].handle, {0, 0.5f, 8.0f});
        y.run(0.3f);
        CHECK(y.s().players[0].knocked > 0.0f);
        CHECK(y.s().players[0].dead <= 0.0f);
    }

    void test_deaths() {   // DTH-01 .. DTH-07
        {
            Yard y;                                             // a slab from the crane
            y.stand({12, 0, 10}, 0.0f);
            const uint16_t slab = spawn_panel(y, Kind::PanelSlab, {12, 5.0f, 10}, 0.0f);
            y.run(1.0f);
            CHECK(y.s().players[0].dead > 0.0f && y.s().players[0].cause == Death::Crushed);
            CHECK(y.s().contract.deaths == 1);
            sim_remove_prop(&y.sim, slab);
            y.run(tune::RESPAWN_SECONDS + 0.2f);
            CHECK(y.s().players[0].dead <= 0.0f);
            CHECK(glm::distance(y.s().players[0].pos, yard::SPAWN) < 2.5f);
        }
        {
            Yard y;                                             // a wall tips over onto a rat ...
            y.stand({12, 0, 10}, 0.0f);
            const uint16_t wall = spawn_panel(y, Kind::PanelWall, {12, 1.05f, 8.9f}, 0.0f);
            physics::body_set_angular_velocity(&y.sim.world, y.sim.bodies[wall].handle, {1.2f, 0, 0});
            y.run(2.0f);
            CHECK(y.s().players[0].dead > 0.0f);
        }
        {
            Yard y;                                             // ... unless the doorway comes down around it
            y.stand({12, 0, 10}, 0.0f);
            const uint16_t door = spawn_panel(y, Kind::PanelDoor, {12, 1.05f, 9.2f}, 0.0f);
            physics::body_set_angular_velocity(&y.sim.world, y.sim.bodies[door].handle, {1.2f, 0, 0});
            y.run(2.0f);
            CHECK(find_prop(y.s(), door)->pos.y < 0.4f);
            CHECK(y.s().players[0].dead <= 0.0f);
        }
        {
            Yard y;                                             // resting and gently carried things are harmless
            y.stand({12, 0, 10}, 0.0f);
            spawn_panel(y, Kind::PanelWall, {12, 1.02f, 8.5f}, 0.0f);
            y.in[0].move_y = 1.0f;
            y.in[0].buttons = BtnSprint;
            y.run(2.0f);
            CHECK(y.s().players[0].dead <= 0.0f && y.s().players[0].knocked <= 0.0f);
        }
        {
            Yard y;                                             // falls
            y.stand({12, 7.0f, 10}, 0.0f);
            y.run(1.5f);
            CHECK(y.s().players[0].dead > 0.0f && y.s().players[0].cause == Death::Fell);
        }
        {
            Yard y;                                             // the river
            const float z = -30.0f, x = river_centre(z);
            y.stand({x, ground_height(x, z), z}, 0.0f);
            y.run(tune::DROWN_SECONDS + 0.5f);
            CHECK(y.s().players[0].dead > 0.0f && y.s().players[0].cause == Death::Drowned);
        }
        {
            Yard y;                                             // the drum
            truck(y.s()).mixer.state = MixerState::Mixing;
            y.stand(hopper(truck(y.s())), 0.0f);
            CHECK(y.s().players[0].dead > 0.0f && y.s().players[0].cause == Death::Mixed);
        }
        ContractState clean{0, 100.0f, true, 0, 0, 0.9f}, bloody = clean;
        bloody.deaths = 4;
        score(contracts()[0], &clean);
        score(contracts()[0], &bloody);
        CHECK(bloody.pay < clean.pay && bloody.pay > clean.pay / 2);
    }

    void test_terrain() {   // WLD-01 .. WLD-03
        Yard y;
        float lowest = 1e9f, highest = -1e9f;
        for (float x = -94.7f; x < 96; x += 7.31f) {
            for (float z = -94.3f; z < 96; z += 7.13f) {
                const float h = ground_height(x, z);
                lowest = std::min(lowest, h);
                highest = std::max(highest, h);
                physics::RayHit hit{};
                CHECK(physics::world_raycast(&y.sim.world, {x, 40, z}, {0, -1, 0}, 60.0f, &hit));
                CHECK(40.0f - hit.distance > h - 0.05f);            // the mesh, or something standing on it
            }
        }
        CHECK(highest - lowest > 12.0f);
        CHECK(lowest < tune::WATER_LEVEL - 1.0f);
        for (const glm::vec3& at : {yard::PARKING[1], yard::MOLD_HOME[0], yard::MOLD_HOME[1], yard::FOUNDATION, yard::SPAWN, yard::PARKING[0]})
            CHECK(std::fabs(ground_height(at.x, at.z)) < 0.001f);
        CHECK(ground_height(yard::DACHA.x, yard::DACHA.z) == yard::DACHA.y);

        // a sack rolling down a hill stays on top of the ground
        const uint16_t sack = sim_spawn_prop(&y.sim, Kind::Cement, on_ground(-50.0f, 40.0f) + glm::vec3(0, 6, 0));
        y.run(4.0f);
        const Prop* p = find_prop(y.s(), sack);
        CHECK(p && p->pos.y > ground_height(p->pos.x, p->pos.z) - 0.05f);
    }

    void test_driving() {   // VEH-01, VEH-06
        for (int v = 0; v < tune::VEHICLES; v++) {
            Yard y;
            y.run(1.0f);
            const float rest = y.s().vehicles[v].pos.y;
            CHECK(std::fabs(rest) < 0.15f);
            y.drive(v);
            const glm::vec3 from = y.s().vehicles[v].pos;
            y.in[0].move_y = 1.0f;
            y.run(2.5f);
            const glm::vec3 moved = y.s().vehicles[v].pos - from;
            CHECK(moved.x > 3.0f && std::fabs(moved.z) < 1.0f);       // parked facing east
            y.in[0].move_x = 1.0f;                                     // right is south from there
            y.run(1.5f);
            CHECK(y.s().vehicles[v].pos.z > from.z + 0.3f);
            y.in[0].move_y = y.in[0].move_x = 0.0f;
            y.in[0].buttons = BtnJump;
            y.run(2.0f);
            CHECK(glm::length(y.s().vehicles[v].vel) < 0.3f);
            CHECK(glm::distance(eye_of(y.s().players[0]), vehicle_eye(y.s(), v)) < 0.01f);
            y.in[0].buttons = 0;
            y.press(PressRespawn);                                     // towed home
            CHECK(glm::distance(y.s().vehicles[v].pos, yard::PARKING[v]) < 0.5f);
            y.press(PressUse);
            CHECK(y.s().players[0].vehicle == NOBODY && y.s().vehicles[v].driver == NOBODY);
            y.run(0.5f);
            CHECK(glm::distance(y.s().players[0].pos, y.s().vehicles[v].pos) > 1.2f);
            CHECK(y.s().players[0].pos.y > 0.3f && y.s().players[0].pos.y < 0.8f);
        }
    }

    void test_run_over() {   // DTH-02
        Yard y(0, 2);
        y.park(1, {2.0f, 0.1f, 14.0f}, EAST);
        y.drive(1);
        const glm::vec3 lorry = y.s().vehicles[1].pos;
        y.stand({lorry.x + 11.0f, 0, lorry.z}, 0.0f, 1);
        y.in[0].move_y = 1.0f;
        for (int i = 0; i < 40 && y.s().players[1].dead <= 0.0f; i++) y.run(0.1f);
        CHECK(y.s().players[1].dead > 0.0f && y.s().players[1].cause == Death::RunOver);
        CHECK(y.s().players[0].dead <= 0.0f);
    }

    void test_bridge() {   // WLD-03: a loaded crane can cross the river
        Yard y;
        const int k = int(VehicleKind::Crane);
        const float x = bridge_centre().x;
        y.park(k, {x - 18.0f, 0.2f, ROAD_Z}, EAST);
        y.drive(k);
        y.in[0].move_y = 1.0f;
        y.run(8.0f);
        CHECK(y.s().vehicles[k].pos.x > x + 14.0f);
        CHECK(y.s().vehicles[k].pos.y > -0.5f);
    }

    void test_site_road() {   // WLD-04: from the bridge to the second plot without touching the grass
        const std::vector<glm::vec2>& road = site_road();
        CHECK(glm::distance(road.front(), {bridge_centre().x + BRIDGE_HALF, ROAD_Z}) < 2.0f);
        CHECK(glm::distance(road.back(), {yard::DACHA.x, yard::DACHA.z}) < 7.0f);
        for (size_t i = 0; i + 1 < road.size(); i++)
            for (float t = 0.0f; t < 1.0f; t += 0.1f) {
                const glm::vec2 a = glm::mix(road[i], road[i + 1], t), d = glm::normalize(road[i + 1] - road[i]);
                const float here = ground_height(a.x, a.y);
                CHECK(std::fabs(ground_height(a.x + d.x, a.y + d.y) - here) < 0.3f);              // no steep climb
                CHECK(std::fabs(ground_height(a.x - d.y * 2, a.y + d.x * 2) - here) < 0.5f);      // no side slope
            }
        for (const Placed& p : scenery()) CHECK(p.kind == Decor::Fence || site_road_distance(p.pos.x, p.pos.z) > 5.0f);

        for (const VehicleKind kind : {VehicleKind::Cargo, VehicleKind::Crane, VehicleKind::Truck, VehicleKind::Digger}) {
            Yard y;
            const int k = int(kind);
            y.park(k, {bridge_centre().x + 8.0f, 0.3f, ROAD_Z}, EAST);
            y.drive(k);
            y.in[0].move_y = 0.6f;
            size_t next = 1;
            float worst = 0.0f;
            for (int i = 0; i < 40 * 60 && next < road.size(); i++) {
                const Vehicle& v = y.s().vehicles[k];
                const glm::vec2 at(v.pos.x, v.pos.z), to = road[next] - at;
                if (glm::length(to) < 3.5f) { next++; continue; }
                const glm::vec3 f = v.rot * glm::vec3(0, 0, -1);
                const float error = std::remainder(std::atan2(to.x, -to.y) - std::atan2(f.x, -f.z), glm::two_pi<float>());
                y.in[0].move_x = glm::clamp(error * 2.0f, -1.0f, 1.0f);
                y.in[0].move_y = glm::length(v.vel) > 3.5f ? 0.0f : 0.6f;
                if (at.x > bridge_centre().x + BRIDGE_HALF) worst = std::max(worst, site_road_distance(at.x, at.y));
                y.run(1.0f / 60.0f);
            }
            CHECK(next == road.size());
            CHECK(worst < SITE_ROAD_HALF);
        }
    }

    void test_beacons() {   // VEH-09
        Yard y;
        y.press(PressBeacon);                        // on foot the key does nothing
        for (const Vehicle& v : y.s().vehicles) CHECK(!v.beacon);
        for (int k = 0; k < tune::VEHICLES; k++) {
            y.drive(k);
            y.press(PressBeacon);
            for (int i = 0; i < tune::VEHICLES; i++) CHECK(y.s().vehicles[i].beacon == (i == k));
            y.press(PressUse);                       // stays on when the driver gets out
            CHECK(y.s().vehicles[k].beacon && y.s().players[0].vehicle == NOBODY);
            y.drive(k);
            y.press(PressBeacon);
            CHECK(!y.s().vehicles[k].beacon);
            y.press(PressUse);
        }
    }

    void test_digger_and_truck() {   // VEH-03, VEH-04, VEH-05
        Yard y;
        const int dig = int(VehicleKind::Digger), lorry = int(VehicleKind::Truck);
        // the digger stands between the sand heap and the truck's hopper
        y.park(lorry, {-14.0f, 0.1f, -9.2f}, 0.0f);
        const glm::vec3 hop = hopper(y.s().vehicles[lorry]);
        y.park(dig, {-14.0f, 0.1f, -3.4f}, glm::pi<float>());           // faces the sand
        y.drive(dig);
        y.press(PressThrow);
        CHECK(y.s().vehicles[dig].working);
        const auto arm = [&](float reach, float lift) {
            for (int i = 0; i < 400; i++) {
                const Vehicle& v = y.s().vehicles[dig];
                const float dr = reach - v.reach, dl = lift - v.lift;
                if (std::fabs(dr) + std::fabs(dl) < 0.08f) break;
                y.in[0].move_y = glm::clamp(dr * 4.0f, -1.0f, 1.0f);
                y.in[0].buttons = uint8_t(dl > 0.04f ? BtnJump : dl < -0.04f ? BtnDown : 0);
                y.run(1.0f / 60.0f);
            }
            y.in[0].move_y = 0.0f;
            y.in[0].buttons = 0;
        };
        arm(3.2f, 0.6f);
        y.press(PressGrab);
        CHECK(y.s().vehicles[dig].loads == tune::DIG_SCOOPS && y.s().vehicles[dig].load == Kind::Sand);
        arm(2.6f, 3.0f);
        for (int i = 0; i < 600; i++) {                                  // swing round to the hopper
            const glm::vec3 b = bucket_at(y.s().vehicles[dig]) - y.s().vehicles[dig].pos, h = hop - y.s().vehicles[dig].pos;
            const float error = std::remainder(std::atan2(h.x, -h.z) - std::atan2(b.x, -b.z), glm::two_pi<float>());
            if (std::fabs(error) < 0.03f) break;
            y.in[0].move_x = glm::clamp(error * 3.0f, -1.0f, 1.0f);
            y.run(1.0f / 60.0f);
        }
        y.in[0].move_x = 0.0f;
        arm(glm::length(glm::vec2(hop.x - y.s().vehicles[dig].pos.x, hop.z - y.s().vehicles[dig].pos.z)), 3.0f);
        y.press(PressGrab);
        CHECK(y.s().vehicles[dig].loads == 0);
        CHECK(y.s().vehicles[lorry].mixer.count[IngSand] == tune::DIG_SCOOPS);
        y.press(PressUse);

        Mixer& m = y.s().vehicles[lorry].mixer;
        m.count[IngCement] = 2;
        m.count[IngGravel] = 4;
        m.count[IngWater] = 2;
        y.drive(lorry);
        y.press(PressRotate);
        CHECK(m.state == MixerState::Mixing);
        y.run(tune::MIX_SECONDS + 0.5f);
        CHECK(m.state == MixerState::Ready && m.quality > 0.99f && m.buckets_left == 8);
        y.press(PressUse);

        // back it up to mold 0 and pour from the chute
        y.park(lorry, {yard::MOLD_HOME[0].x, 0.1f, yard::MOLD_HOME[0].z - 5.0f}, 0.0f);
        y.drive(lorry);
        y.press(PressThrow);
        y.in[0].buttons = BtnJump;
        y.run(tune::POUR_SECONDS * 1.5f);
        CHECK(y.s().molds[0].buckets == tune::BUCKETS_PER_PANEL);
        CHECK(m.buckets_left == 6);
    }

    void test_mobile_crane() {   // VEH-02
        Yard y;
        const int k = int(VehicleKind::Crane);
        y.park(k, {-30.0f + 45.0f, 0.1f, -13.0f}, 0.0f);
        const glm::vec3 tip = boom_tip(y.s().vehicles[k]);
        const uint16_t wall = spawn_panel(y, Kind::PanelWall, {tip.x, 1.05f, tip.z}, 0.0f);
        y.drive(k);
        y.press(PressThrow);
        const auto hold = [&](Buttons b, float seconds) { y.in[0].buttons = b; y.run(seconds); y.in[0].buttons = 0; y.run(0.5f); };
        for (int i = 0; i < 40 && y.s().vehicles[k].hoist.hook.y > 2.4f; i++) hold(BtnDown, 0.1f);
        y.press(PressGrab);
        CHECK(y.s().vehicles[k].hoist.attached == wall);
        y.in[0].move_y = -1.0f;                                         // boom up
        y.run(2.0f);
        y.in[0].move_y = 0.0f;
        y.run(2.0f);
        CHECK(find_prop(y.s(), wall)->pos.y > 1.8f);
        const float before = std::atan2(y.s().vehicles[k].hoist.hook.x - 15.0f, 13.0f);
        y.in[0].move_x = 1.0f;
        y.run(2.0f);
        y.in[0].move_x = 0.0f;
        y.run(1.0f);
        CHECK(std::atan2(y.s().vehicles[k].hoist.hook.x - 15.0f, 13.0f) > before + 0.1f);
        CHECK((y.s().vehicles[k].rot * glm::vec3(0, 1, 0)).y > 0.97f);     // it does not tip over
        CHECK(y.s().vehicles[k].hoist.attached == wall);
        y.press(PressGrab);
        CHECK(y.s().vehicles[k].hoist.attached == 0);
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
            const glm::vec3 above = y.mold_point(mold, {0, 0.7f, 0});
            y.drop(sim_spawn_prop(&y.sim, Kind::Rebar, above), above);
            for (int i = 0; i < tune::BUCKETS_PER_PANEL; i++) {
                const uint16_t b = y.bucket_with(Content::Empty);
                y.take_concrete(b);
                y.drop(b, above);
            }
            y.run(tune::CURE_SECONDS + 0.5f);
            y.at_mold(mold, MOLD_LEVER);
            y.press(PressUse);
            y.run(1.0f);
        };
        const auto crane_to_slot = [&](int slot) {
            const Slot& s = c.slots[size_t(slot)];
            uint16_t id = 0;
            for (const Prop& p : y.s().props)
                if (p.kind == s.kind && !(p.flags & PropSlotted)) id = p.id;
            CHECK(id != 0);
            if (!id) return;
            y.drive(0);
            y.press(PressThrow);
            y.hook_up(id);
            y.set_down(s.pos, std::fabs(s.yaw) > 0.1f);
            CHECK(y.s().slots[size_t(slot)].prop == id);
            y.press(PressUse);
        };

        y.park(0, {5.5f, 0.1f, -6.0f}, EAST);
        y.mix_batch();
        pour_and_cure(0);
        crane_to_slot(0);
        pour_and_cure(0);
        crane_to_slot(1);
        y.mix_batch();
        pour_and_cure(0);
        crane_to_slot(2);
        pour_and_cure(1);
        y.press(PressUse);
        y.park(0, {3.0f, 0.1f, 6.4f}, EAST);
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
                y.grab(trowel);
            }
            y.in[0].yaw = yaw[i];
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
        y.grab(id, 3);
        sim_remove_player(&y.sim, 3);
        y.run(0.3f);
        CHECK((find_prop(y.s(), id)->flags & PropHeld) == 0);
        CHECK(sim_add_player(&y.sim, "again") == 3);
    }
}

// sim_test [part parts]: runs every parts-th test, so ctest can run them side by side.
int main(int argc, char** argv) {
    set_assets(RATS_ASSETS);
    const int part = argc > 2 ? std::atoi(argv[1]) : 0, parts = argc > 2 ? std::atoi(argv[2]) : 1;
#define T(t) {#t, t}
    const struct { const char* name; void (*run)(); } tests[] = {
        T(test_full_contract_with_the_crane), T(test_molding), T(test_deaths), T(test_driving), T(test_crane),
        T(test_mixing), T(test_digger_and_truck), T(test_mobile_crane), T(test_contracts_and_scoring),
        T(test_crane_drags_what_it_hooks_at_one_side), T(test_walk_and_jump), T(test_respawn), T(test_grab_carry_throw),
        T(test_things_hang_from_where_they_are_held), T(test_panel_needs_two), T(test_dispenser_and_scrap), T(test_debris_container), T(test_site_fence),
        T(test_snap_and_order), T(test_mortar_and_loose_panels), T(test_knockdown), T(test_players_come_and_go),
        T(test_terrain), T(test_run_over), T(test_bridge), T(test_site_road), T(test_beacons), T(test_mold_on_the_truck), T(test_mobile_molds),
        T(test_loading_the_truck_by_paw), T(test_hitboxes_match_the_models)};
    int n = 0;
    for (const auto& t : tests) {
        if (n++ % parts != part) continue;
        const int before = g_failures;
        t.run();
        std::printf("%s %s\n", g_failures == before ? "pass" : "FAIL", t.name);
        std::fflush(stdout);
    }
    return TEST_RESULT();
}
