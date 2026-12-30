// Headless checks for the H requirements of docs/GDD.md. Each test names the IDs it covers.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>
#include <sstream>
#include <string>

#include <glm/gtc/constants.hpp>

#include "test.hpp"
#include "save.hpp"
#include "sim_internal.hpp"
#include "worldgen.hpp"

using namespace rats;

namespace {
    constexpr float WEST = -glm::half_pi<float>();   // yaw facing -X
    constexpr float EAST = glm::half_pi<float>();
    constexpr float PANEL_PITCH = tune::SLAB_W;      // between the middles of two rooms

    constexpr uint32_t PINNED = 2755608318u;                  // of a generated contract, see test_generated_contracts
    constexpr uint32_t PINNED_LIT = 1194884757u;                // the same, with lamps
    constexpr uint32_t PINNED_WORLDS[7] = {785388143u, 4168947127u, 1046353732u, 2128042488u, 2304558866u, 3318326256u, 339405453u};       // see test_pinned_worlds

    int look_for_away() {          // a small contract whose site is away from the parking lot
        for (uint32_t board = 1;; board++)
            if (const int id = offer(board, Category::Small, 1); contract_at(id).world->away) return id;
    }

    VehicleKind widest() {
        const auto width = [](VehicleKind k) { float w = 0.0f; for (const physics::BoxPart& b : vehicle_shape(k)) w = std::max(w, std::fabs(b.center.x) + b.half.x); return w; };
        VehicleKind best = VehicleKind(0);
        for (int k = 1; k < tune::VEHICLE_KINDS; k++) if (width(VehicleKind(k)) > width(best)) best = VehicleKind(k);
        return best;
    }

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
        // ASM-12: loads the trowel in the paws and flings mortar at a point, as often as it takes.
        void mortar(glm::vec3 at, int player = 0) {
            Prop* trowel = find_prop(s(), s().players[player].held);
            CHECK(trowel && trowel->kind == Kind::Trowel);
            if (!trowel) return;
            trowel->content = Content::Mortar;
            trowel->quality = 1.0f;
            look_at(at, player);
            press(PressThrow, player);
            run(0.5f);
        }
        void mortar_slot(int slot, int player = 0) {
            for (const glm::vec3& at : joint_points(s(), slot)) if (!s().slots[size_t(slot)].mortared) mortar(at, player);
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
            at.y = ground_height(Land::Meadow, at.x, at.z);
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
            at.y = ground_height(Land::Meadow, at.x, at.z);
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
        float clearance = 6.0f;                        // how far the boom tip stays above its pivot
        // Brings the boom tip over a point, keeping it well above the building.
        void boom_over(glm::vec3 to) {
            const Vehicle& c = mobile_crane(s());
            const glm::vec3 local = glm::inverse(c.rot) * (to - c.pos) - BOOM_PIVOT;
            const float r = glm::length(glm::vec2(local.x, local.z));
            const float reach = glm::clamp(std::sqrt(r * r + clearance * clearance), tune::BOOM_MIN, tune::BOOM_MAX);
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

    void test_tool_rack() {   // SIT-01, in every land
        for (const int contract : {0, 6, 7}) {
            Yard y(contract);
            const Base& b = base_of(y.s());
            std::vector<uint16_t> trowels, buckets;
            for (const Prop& p : y.s().props) {
                if (p.kind == Kind::Trowel) trowels.push_back(p.id);
                if (p.kind == Kind::Bucket) buckets.push_back(p.id);
            }
            CHECK(trowels.size() == size_t(HOOKS) && buckets.size() == size_t(tune::BUCKETS));
            y.run(3.0f);
            for (int i = 0; i < HOOKS; i++) {
                const Prop* p = find_prop(y.s(), trowels[size_t(i)]);
                CHECK((p->flags & PropHung) && glm::distance(p->pos, hook_at(b, i)) < 0.01f);
            }
            for (int i = 0; i < tune::BUCKETS; i++) {      // on the shelf, upright
                const Prop* p = find_prop(y.s(), buckets[size_t(i)]);
                CHECK(glm::distance(p->pos, bucket_spot(b, i)) < 0.06f && (p->rot * glm::vec3(0, 1, 0)).y > 0.99f);
            }
            for (const uint16_t id : {trowels[0], buckets[1]}) {       // within reach of a rat in front of it
                y.stand(rack_at(b) + glm::vec3(-0.2f, 0, -1.3f), glm::pi<float>());
                y.grab(id);
                CHECK(!(find_prop(y.s(), id)->flags & PropHung));
                y.in[0].move_y = -1.0f;                                  // walks off with it
                y.run(0.6f);
                y.in[0].move_y = 0.0f;
                CHECK(y.s().players[0].held == id);
                CHECK(find_prop(y.s(), id)->pos.z < rack_at(b).z - 1.5f);
                y.press(PressGrab);
                y.run(1.5f);
                CHECK(!(find_prop(y.s(), id)->flags & PropHung) && find_prop(y.s(), id)->pos.y < 0.5f);
            }
            // back on the hook by paw
            y.stand(rack_at(b) + glm::vec3(-0.35f, 0, -1.25f), glm::pi<float>());
            y.drop(trowels[0], y.s().players[0].pos + glm::vec3(0, 0.2f, 0.7f));
            y.grab(trowels[0]);
            y.look_at(hook_at(b, 0) + glm::vec3(0, 0.15f, 0));
            y.run(1.0f);
            y.press(PressGrab);
            CHECK(find_prop(y.s(), trowels[0])->flags & PropHung);
            // and out of the debris container
            y.drop(trowels[1], b.scrap + glm::vec3(0, 0.6f, 0));
            y.run(0.2f);
            const Prop* p = find_prop(y.s(), trowels[1]);
            CHECK((p->flags & PropHung) && glm::distance(p->pos, hook_at(b, 1)) < 0.01f);
        }
    }

    void test_cigarettes() {   // SIT-02, in every land
        for (const int contract : {0, 6, 7}) {
            Yard y(contract);
            const Base& b = base_of(y.s());
            const Player& me = y.s().players[0];
            for (const Brand brand : {Brand::RoteFackel, Brand::DerStahlmann}) {
                y.stand(glm::vec3(drawer_at(b, brand).x, b.office.y, machine_at(b).z - 0.95f), glm::pi<float>());
                const Interaction it = find_interaction(y.s(), 0);
                CHECK(it.act == Act::Cigarette && Brand(it.index) == brand);
                y.press(PressUse);
                CHECK(me.smokes == brand && me.burns > tune::CIGARETTE_SECONDS - 1.0f);
            }
            if (contract) continue;
            y.run(tune::CIGARETTE_SECONDS - 5.0f);
            CHECK(me.smokes == Brand::DerStahlmann);
            y.run(6.0f);
            CHECK(me.smokes == Brand::None);
            y.press(PressUse);
            CHECK(me.smokes != Brand::None);
            y.press(PressRespawn);                       // the next rat brings none
            CHECK(me.smokes == Brand::None);
        }
    }

    void test_everything_waits_on_the_lot() {   // WLD-10, SIT-01, SIT-02: away from the parking lot there is nothing but the building place
        for (int l = 0; l < int(Land::Bureau); l++) for (const Category category : {Category::Small, Category::Large}) {
            int id = 0;
            for (uint32_t board = 1; !id; board++)
                if (const int k = offer(board, category, 1); contract_at(k).land == Land(l) && contract_at(k).world->away) id = k;
            Yard y(id);
            y.s().loadout.wide = 1;
            sim_load(&y.sim, id);
            y.run(0.5f);
            const World& w = world_at(id);
            const Base& b = w.base;
            const auto inside = [](const Fenced& f, glm::vec3 at) { return std::max(std::fabs(at.x - f.middle.x), std::fabs(at.z - f.middle.z)) < f.half - 1.0f; };
            int containers = 0, machines = 0;
            for (const StaticThing& t : level_things(id)) {
                const std::string name = t.model;
                containers += name == "site_office";
                machines += name == "cigarette_machine";
                const bool of_the_building = name.starts_with("foundation") || name == "scaffold" || name == "power_post" || name == "cable_drum" || name == "lamp_crate";
                CHECK(inside(w.yards[1], t.pos) == of_the_building);
                if (!of_the_building && name != "bridge" && t.scale == 1.0f) CHECK(inside(w.yards[0], t.pos));        // heaps of the quarry are larger
            }
            CHECK(containers == 1 && machines == 1);

            // what was packed is there too, and stays where it is
            bool wide = false;
            std::vector<glm::vec3> before;
            for (const Prop& p : y.s().props) {
                before.push_back(p.pos);
                wide = wide || p.kind == Kind::MoldWide;
                if (p.kind != Kind::Drill) CHECK(inside(w.yards[0], p.pos));
            }
            CHECK(wide);
            y.run(3.0f);
            for (size_t i = 0; i < before.size(); i++) CHECK(glm::distance(y.s().props[i].pos, before[i]) < 0.12f);
            for (int v = 0; v < tune::VEHICLE_KINDS; v++) if (y.s().vehicles[v].model) CHECK(glm::distance(y.s().vehicles[v].pos, b.parking[v]) < 0.2f);

            // everything can be reached and gives what it should
            const struct { glm::vec3 at; Kind kind; } supplies[] = {{b.cement, Kind::Cement}, {b.sand, Kind::Sand}, {b.gravel, Kind::Gravel}, {b.rebar, Kind::Rebar}};
            for (const auto& s : supplies) {
                y.stand(s.at + glm::vec3(0, 0, 1.6f), 0.0f);
                y.press(PressUse);
                const Prop* p = find_prop(y.s(), y.s().players[0].held);
                CHECK(p && p->kind == s.kind);
                y.press(PressRespawn);
                CHECK(glm::distance(y.s().players[0].pos, spawn_point(y.s(), 0)) < 0.6f);
            }
            for (const Brand brand : {Brand::RoteFackel, Brand::DerStahlmann}) {
                y.stand(glm::vec3(drawer_at(b, brand).x, b.office.y, machine_at(b).z - 0.95f), glm::pi<float>());
                y.s().players[0].smokes = Brand::None;
                y.press(PressUse);
                CHECK(y.s().players[0].smokes == brand);
            }

            // a save in which a mold and a trowel are at the site, as they were before 0.17, keeps them there
            const uint16_t mold = y.s().molds[0].prop, trowel = y.first(Kind::Trowel);
            const glm::vec3 there = w.yards[1].middle + glm::vec3(-14.0f, 0.1f, 14.0f);
            sim_move_prop(&y.sim, mold, there);
            sim_move_prop(&y.sim, trowel, there + glm::vec3(3.0f, 0.5f, 0.0f));
            Sim again;
            Playthrough info;
            CHECK(save_read(&again, save_write(y.sim, {"x", 1, 2.0}), &info));
            for (int i = 0; i < 60; i++) sim_step(&again);
            CHECK(glm::distance(find_prop(again.state, mold)->pos, there) < 0.3f && inside(w.yards[1], find_prop(again.state, trowel)->pos));
            sim_destroy(&again);
        }
    }

    void test_smoking_too_much() {   // SIT-03
        const auto coughs = [](const GameState& s) {
            int n = 0;
            for (const Event& e : s.events) n += e.seq && e.sound == Sound::Cough;
            return n;
        };
        const auto at_machine = [](Yard& y) {
            const Base& b = base_of(y.s());
            y.stand(glm::vec3(drawer_at(b, Brand::RoteFackel).x, b.office.y, machine_at(b).z - 0.95f), glm::pi<float>());
        };
        {   // three in a row
            Yard y;
            const Player& me = y.s().players[0];
            at_machine(y);
            for (int i = 0; i < 2; i++) { y.press(PressUse); y.run(1.0f); }
            CHECK(me.smokes != Brand::None && me.sick == 0.0f && coughs(y.s()) == 0);
            y.press(PressUse);
            CHECK(me.sick > tune::SICK_SECONDS - 1.0f);
            y.run(tune::SICK_SECONDS - 1.0f);
            CHECK(me.sick > 0.0f && coughs(y.s()) >= 4);
            y.run(1.5f);
            CHECK(me.sick == 0.0f && me.dead <= 0.0f);          // it passes, although that one still burns
            CHECK(me.smokes != Brand::None);
            y.press(PressUse);                                   // has learnt nothing
            CHECK(me.sick > 0.0f);
            y.press(PressRespawn);
            CHECK(me.sick == 0.0f);
        }
        {   // with breaks in between nothing happens
            Yard y;
            at_machine(y);
            for (int i = 0; i < 4; i++) {
                y.press(PressUse);
                CHECK(y.s().players[0].sick == 0.0f);
                y.run(tune::SMOKE_FADE * 0.7f);
            }
        }
    }

    void test_vehicles_wait_at_the_container() {   // WLD-07, in every land, with everything a contract can bring
        for (const int contract : {10, 11, 12}) {
            Yard y(contract);
            const Base& b = base_of(y.s());
            for (int k = 0; k < tune::VEHICLE_KINDS; k++) {
                const glm::vec3 d = glm::abs(b.parking[k] - b.office);
                CHECK(std::max(d.x, d.z) < (k < 4 ? 12.0f : 13.0f));                 // the additional places are at the ends of the row
                CHECK(glm::distance(vehicle_closest(y.s().vehicles[k], rack_at(b) + glm::vec3(0, 0.5f, -1.2f)), rack_at(b) + glm::vec3(0, 0.5f, -1.2f)) > 1.5f);   // the rack stays free
                for (int p = 0; p < tune::MAX_PLAYERS; p++) {
                    const glm::vec3 at = spawn_point(y.s(), p);
                    CHECK(glm::distance(vehicle_closest(y.s().vehicles[k], at), at) > 1.0f);
                }
            }
            // each gets out while the others still stand there, by going forward with some steering
            for (int k = 0; k < tune::VEHICLE_KINDS; k++) {
                float best = 0.0f;
                for (const float steer : {-1.0f, -0.4f, 0.0f, 0.4f, 1.0f}) {
                    Yard z(contract);
                    sim_teleport_player(&z.sim, 0, z.s().vehicles[k].pos + glm::vec3(0, 3, 0));
                    rats::detail::vehicle_enter(&z.sim, 0, k);
                    const glm::vec3 from = z.s().vehicles[k].pos;
                    z.in[0].move_y = 0.6f;
                    z.in[0].move_x = steer;
                    z.run(k == int(VehicleKind::Digger) ? 5.0f : 3.0f);
                    z.in[0].move_x = 0.0f;
                    z.run(1.5f);
                    best = std::max(best, glm::distance(from, z.s().vehicles[k].pos));
                }
                if (best < 6.0f) std::fprintf(stderr, "contract %d: the %s gets only %.1f m far\n", contract, vehicle_name(VehicleKind(k)), double(best));
                CHECK(best > 6.0f);
            }
        }
    }

    // SHOP-02, LOAD-05, WLD-07: any six machines find room, nobody pushes anybody, and each of them gets out.
    void test_full_fleets() {
        const int away = look_for_away();
        for (const int id : {0, 11, 12, away}) for (int m = 0; m < tune::MACHINES; m++) {
            if (machines()[size_t(m)].model > 1) continue;               // the heavy ones are as large
            Loadout l;
            std::fill(std::begin(l.machine), std::end(l.machine), uint8_t(0));
            l.machine[m] = uint8_t(tune::VEHICLES);
            Yard y(id);
            y.s().loadout = l;
            sim_load(&y.sim, id);
            const Base& b = base_of(y.s());
            y.run(1.5f);
            for (int k = 0; k < tune::VEHICLES; k++) {
                const Vehicle& v = y.s().vehicles[k];
                CHECK(v.model == 1 && v.kind == machines()[size_t(m)].kind);
                const glm::vec3 moved = v.pos - parking_spot(b, k, v.kind);
                if (glm::length(moved) > 0.15f) std::fprintf(stderr, "level %d: %s on place %d was pushed %.2f m\n", id, vehicle_name(v.kind), k, double(glm::length(moved)));
                CHECK(glm::length(moved) < 0.15f && (v.rot * glm::vec3(0, 1, 0)).y > 0.99f);
                for (int p = 0; p < tune::MAX_PLAYERS; p++) CHECK(glm::distance(vehicle_closest(v, spawn_point(y.s(), p)), spawn_point(y.s(), p)) > 0.6f);
                for (const Prop& p : y.s().props) if (is_heavy(p.kind)) CHECK(glm::distance(vehicle_closest(v, p.pos), p.pos) > (is_mold(p.kind) ? 1.45f : 0.5f));
            }
            if (machines()[size_t(m)].kind != widest()) continue;
            for (int k = 0; k < tune::VEHICLES; k++) {
                float best = 0.0f;
                for (const float steer : {0.0f, -0.4f, 0.4f, -1.0f, 1.0f}) {
                    if (best > 6.0f) break;
                    sim_load(&y.sim, id);
                    y.run(0.2f);
                    rats::detail::vehicle_enter(&y.sim, 0, k);
                    const glm::vec3 from = y.s().vehicles[k].pos;
                    y.in[0].move_y = 0.6f;
                    y.in[0].move_x = steer;
                    y.run(3.0f);
                    y.in[0].move_x = 0.0f;
                    y.run(1.5f);
                    y.in[0].move_y = 0.0f;
                    best = std::max(best, glm::distance(from, y.s().vehicles[k].pos));
                }
                if (best < 6.0f) std::fprintf(stderr, "level %d, place %d: only %.1f m far\n", id, k, double(best));
                CHECK(best > 6.0f);
            }
        }
    }

    // Two of a kind on one site work side by side, each with its own hook, drum and load.
    void test_two_of_a_kind() {
        Yard y(0, 2);
        y.s().loadout = Loadout{{1, 2, 0, 0, 1}, 1, 0, 2, 1};
        sim_load(&y.sim, 0);
        y.run(0.5f);
        const std::array<int, tune::VEHICLES> row = line_up(y.s().loadout);
        CHECK(row[0] == machine_of(VehicleKind::Crane, 2) && row[1] == 1 && row[2] < 0 && row[3] < 0);       // the best one has the place of its kind
        CHECK(row[4] == 0 && row[5] == 1);
        // both cranes lift a panel at the same time
        const int cranes[2] = {0, 4};
        uint16_t loads[2];
        y.park(0, {-16.0f, 0.1f, 6.0f}, WEST);
        y.park(4, {14.0f, 0.1f, -14.0f}, EAST);
        for (int i = 0; i < 2; i++) {
            const Vehicle& v = y.s().vehicles[cranes[i]];
            CHECK(v.kind == VehicleKind::Crane);
            loads[i] = sim_spawn_prop(&y.sim, Kind::PanelSlab, v.hoist.hook - glm::vec3(0, 0.6f, 0));
            rats::detail::hoist_toggle(&y.sim, cranes[i]);
            rats::detail::vehicle_enter(&y.sim, i, cranes[i]);
            y.press(PressThrow, i);
            CHECK(v.hoist.attached == loads[i] && v.working);
        }
        rats::detail::hoist_toggle(&y.sim, 4);                           // letting go here does not let go there
        CHECK(y.s().vehicles[4].hoist.attached == 0 && y.s().vehicles[0].hoist.attached == loads[0]);
        rats::detail::hoist_toggle(&y.sim, 4);
        CHECK(y.s().vehicles[4].hoist.attached == loads[1]);
        const float swing = y.s().vehicles[4].swing;
        y.in[0].move_x = 1.0f;
        y.run(1.0f);
        y.in[0].move_x = 0.0f;
        CHECK(std::fabs(y.s().vehicles[0].swing) > 0.2f && std::fabs(y.s().vehicles[4].swing - swing) < 0.01f);
        for (int i = 0; i < 2; i++) CHECK(y.s().vehicles[cranes[i]].hoist.attached == loads[i] && (find_prop(y.s(), loads[i])->flags & PropOnCrane));
        // so do both cement trucks
        for (int i = 0; i < 2; i++) for (int n = 0; n <= i; n++) {
            const glm::vec3 at = hopper(y.s().vehicles[i ? 5 : 1]);
            y.drop(sim_spawn_prop(&y.sim, Kind::Cement, at), at);
        }
        CHECK(y.s().vehicles[1].mixer.count[IngCement] == 1 && y.s().vehicles[5].mixer.count[IngCement] == 2);
        // saved and loaded they are the same
        y.s().ledger.board = 3;
        const std::string text = save_write(y.sim, {"x", 1, 0.0});
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, text, &info) && save_write(again, {"x", 1, 0.0}) == text);
        for (int i = 0; i < 2; i++) CHECK(again.state.vehicles[cranes[i]].hoist.attached == loads[i]);
        CHECK(again.state.vehicles[5].mixer.count[IngCement] == 2 && again.state.vehicles[4].model == 1 && again.state.vehicles[0].model == 2);
        sim_destroy(&again);
        // towed home, each goes to its own place
        y.press(PressRespawn, 1);
        CHECK(glm::distance(y.s().vehicles[4].pos, base_of(y.s()).parking[4]) < 0.5f && glm::distance(y.s().vehicles[0].pos, base_of(y.s()).parking[0]) > 3.0f);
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

    void test_site_fence() {   // WLD-06: wire, but nothing gets through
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

    // PRD-17: on a site without a cement truck the small mixer does it all, by paw.
    void test_small_mixer() {
        Yard y;
        sim_destroy(&y.sim);
        CHECK(sim_create(&y.sim, 0, Loadout{{1, 0, 0, 0}, 1, 0, 2, 1}));
        sim_add_player(&y.sim, "tester");
        y.run(0.5f);
        CHECK(!truck(y.s()).model);
        const auto body = [&] { return find_prop(y.s(), y.s().mixer.prop); };
        const Mixer& m = y.s().mixer.drum;
        const auto mouth = [&] { return mixer_mouth(*body()); };
        const glm::vec3 home = body()->pos;
        const auto in_front = [&] {
            const glm::vec3 at = body()->pos + body()->rot * glm::vec3(0, 0, -1.5f);
            y.stand({at.x, 0, at.z}, glm::pi<float>());
            y.look_at(mouth());
        };
        // a rat carries every solid ingredient there and gets it in
        const struct { Kind kind; glm::vec3 from; int slot; } items[] = {
            {Kind::Cement, yard::CEMENT, IngCement}, {Kind::Sand, yard::SAND, IngSand}, {Kind::Gravel, yard::GRAVEL, IngGravel}};
        for (const auto& item : items) {
            y.stand(item.from + glm::vec3(1.6f, 0, 0), WEST);
            y.press(PressUse);
            const uint16_t id = y.s().players[0].held;
            CHECK(id && find_prop(y.s(), id)->kind == item.kind);
            const glm::vec3 at = body()->pos + body()->rot * glm::vec3(0, 0, -2.2f);
            y.in[0].yaw = glm::pi<float>();
            sim_teleport_player(&y.sim, 0, {at.x, 0.5f, at.z}, glm::pi<float>());
            sim_move_prop(&y.sim, id, y.s().players[0].pos + glm::vec3(0, 0.2f, 0.8f));
            y.run(0.3f);
            if (!y.s().players[0].held) y.grab(id);
            y.look_at(mouth());
            y.in[0].move_y = 0.6f;
            for (int i = 0; i < 20 && !m.count[item.slot]; i++) y.run(0.1f);
            y.in[0].move_y = 0.0f;
            CHECK(m.count[item.slot] == 1 && y.s().players[0].held == 0);
        }
        CHECK(glm::distance(body()->pos, home) < 0.15f);                 // its wheels are braked
        for (const Kind k : {Kind::Sand, Kind::Gravel}) y.drop(sim_spawn_prop(&y.sim, k, mouth()), mouth());
        const uint16_t pail = y.bucket_with(Content::Empty);
        rats::detail::set_content(&y.sim, *find_prop(y.s(), pail), Content::Water, 0.0f);
        y.drop(pail, mouth());
        CHECK(m.count[IngWater] == 1 && find_prop(y.s(), pail)->content == Content::Empty);
        y.drop(pail, {-3, 0.3f, 1});
        in_front();
        CHECK(find_interaction(y.s(), 0).act == Act::StartMixer && find_interaction(y.s(), 0).index == HAND_MIXER);
        y.press(PressUse);
        CHECK(m.state == MixerState::Mixing);
        y.run(tune::MIX_SECONDS + 0.3f);                                 // slower than the truck
        CHECK(m.state == MixerState::Mixing);
        y.run(tune::MIX_SECONDS / tune::MIXER_SPEED - tune::MIX_SECONDS);
        CHECK(m.state == MixerState::Ready && m.quality > 0.99f && m.buckets_left == tune::BUCKETS_PER_BATCH);

        // pushed to where the concrete is wanted, it keeps what is in it
        const glm::vec3 bar = body()->pos + body()->rot * glm::vec3(0, 0, 1.6f);
        y.stand({bar.x, 0, bar.z}, 0.0f);
        y.look_at(body()->pos + glm::vec3(0, 0.4f, 0.4f));
        y.press(PressGrab);
        CHECK(y.s().players[0].held == body()->id);
        const glm::vec3 from = body()->pos;
        y.in[0].move_y = 1.0f;
        y.run(2.5f);
        y.in[0].move_y = 0.0f;
        y.run(0.3f);
        y.press(PressGrab);
        CHECK(glm::distance(body()->pos, from) > 2.0f && (body()->rot * glm::vec3(0, 1, 0)).y > 0.95f);
        CHECK(m.state == MixerState::Ready && y.s().players[0].dead <= 0.0f);

        // buckets are filled at its mouth
        in_front();
        y.drop(pail, y.s().players[0].pos + glm::vec3(0, 0.1f, 0) + forward_of(y.in[0].yaw) * 0.5f);
        y.grab(pail);
        y.look_at(mouth());
        y.press(PressUse);
        CHECK(find_prop(y.s(), pail)->content == Content::Concrete && find_prop(y.s(), pail)->quality > 0.99f && m.buckets_left == tune::BUCKETS_PER_BATCH - 1);
        y.press(PressGrab);

        // knocked over it is empty, and it takes no more than fits
        const glm::vec3 lies = home;                                     // away from the rebar rack
        sim_move_prop(&y.sim, body()->id, lies + glm::vec3(0, 0.5f, 0), glm::angleAxis(1.5f, glm::vec3(0, 0, 1)));
        y.run(0.2f);
        CHECK(m.state == MixerState::Loading && m.buckets_left == 0);
        sim_move_prop(&y.sim, body()->id, lies);
        sim_teleport_player(&y.sim, 0, {0, 0.5f, 12}, 0.0f);
        y.run(0.5f);
        for (int i = 0; i < tune::MIXER_CAPACITY + 1; i++) {
            const uint16_t id = sim_spawn_prop(&y.sim, Kind::Sand, mouth());
            y.drop(id, mouth());
            if (find_prop(y.s(), id)) sim_remove_prop(&y.sim, id);
        }
        CHECK(m.count[IngSand] == tune::MIXER_CAPACITY);

        // the crane carries it, saved and loaded it is the same
        y.s().mixer.drum.count[IngSand] = 2;
        y.s().ledger.board = 3;
        const uint16_t id = body()->id;
        y.clearance = 6.0f;
        y.take_crane({lies.x + 6.0f, 0.1f, lies.z}, 0.0f);
        y.hook_up(id);
        CHECK(body()->pos.y > 2.0f && m.count[IngSand] == 2);
        const std::string text = save_write(y.sim, {"x", 1, 0.0});
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, text, &info));
        CHECK(again.state.mixer.prop == id && again.state.mixer.drum.count[IngSand] == 2 && !truck(again.state).model);
        CHECK(save_write(again, {"x", 1, 0.0}) == text);
        sim_destroy(&again);
    }

    // PRD-17: in every layout there is room around it, and it stays where it is.
    void test_where_the_mixer_waits() {
        for (const int id : {0, 11, 12, look_for_away()}) {
            Yard y(id);
            const glm::vec3 at = find_prop(y.s(), y.s().mixer.prop)->pos;
            CHECK(glm::distance(at, base_of(y.s()).mixer) < 0.1f);
            for (const Prop& p : y.s().props) if (p.kind != Kind::Mixer) CHECK(glm::distance(closest_point(p, at), at) > 0.8f);
            for (int k = 0; k < tune::VEHICLE_KINDS; k++) if (y.s().vehicles[k].model) CHECK(glm::distance(vehicle_closest(y.s().vehicles[k], at), at) > 0.9f);
            for (int p = 0; p < tune::MAX_PLAYERS; p++) CHECK(glm::distance(spawn_point(y.s(), p), at) > 1.2f);
            y.stand(at + glm::vec3(0, 0, -1.4f), glm::pi<float>());      // a rat can stand before its mouth
            CHECK(glm::distance(y.s().players[0].pos * glm::vec3(1, 0, 1), (at + glm::vec3(0, 0, -1.4f)) * glm::vec3(1, 0, 1)) < 0.2f);
        }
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
        glm::vec3 hill = on_ground(Land::Meadow, -34.0f, 0.0f);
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
        // over the low gate of the debris container there is air as far as its sloping end; it is open from above
        const glm::vec3 bin = yard::SCRAP;
        CHECK(physics::world_raycast(&y.sim.world, bin + glm::vec3(-3, 1.0f, 0), {1, 0, 0}, 6.0f, &hit) && hit.distance > 4.0f && hit.distance < 5.0f);
        CHECK(physics::world_raycast(&y.sim.world, bin + glm::vec3(0, 4, 0.5f), {0, -1, 0}, 5.0f, &hit) && hit.distance > 3.2f);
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
        CHECK(y.s().players[0].held == trowel);
        const std::vector<glm::vec3> joints = joint_points(y.s(), 0);
        CHECK(joints.size() == 3);
        for (size_t i = 0; i < joints.size(); i++) {           // one after the other, only the last one does it
            CHECK(!y.s().slots[0].mortared);
            y.mortar(joints[i]);
            CHECK(y.s().slots[0].joints >> i & 1);
        }
        CHECK(y.s().slots[0].mortared && y.s().splats.size() == 3 && y.s().blobs.empty());
        for (const Splat& m : y.s().splats) CHECK(m.normal.z > 0.95f);       // flat on the wall, on our side
    }

    void test_mortar_tub() {   // ASM-11, in every land
        for (const int contract : {0, 6, 7}) {
            Yard y(contract);
            Tub& t = y.s().tub;
            const uint16_t trowel = y.first(Kind::Trowel);
            const glm::vec3 at = tub_spot(base_of(y.s()));
            y.run(1.0f);
            CHECK(t.dollops == tune::TUB_DOLLOPS && glm::distance(find_prop(y.s(), t.prop)->pos, at) < 0.06f);
            y.stand(at * glm::vec3(1, 0, 1) + glm::vec3(0, 0, -1.1f), glm::pi<float>());
            y.drop(trowel, y.s().players[0].pos + glm::vec3(0, 0.3f, 0.5f));
            y.grab(trowel);
            y.look_at(at);
            CHECK(find_interaction(y.s(), 0).act == Act::Scoop);
            y.press(PressUse);
            CHECK(trowel_load(*find_prop(y.s(), trowel)) == tune::TROWEL_DOLLOPS && t.dollops == tune::TUB_DOLLOPS - tune::TROWEL_DOLLOPS);
            CHECK(find_interaction(y.s(), 0).act != Act::Scoop);

            // a new batch only goes in when the old one runs out, and nothing more than the recipe
            const auto drop_in = [&](Kind k) { const uint16_t id = sim_spawn_prop(&y.sim, k, at + glm::vec3(0, 0.4f, 0)); y.run(0.1f); const bool gone = !find_prop(y.s(), id); sim_remove_prop(&y.sim, id); return gone; };
            CHECK(!drop_in(Kind::Cement));
            t.dollops = 3;
            CHECK(drop_in(Kind::Cement) && !drop_in(Kind::Cement) && !drop_in(Kind::Gravel) && drop_in(Kind::Sand) && drop_in(Kind::Sand) && !drop_in(Kind::Sand));
            const auto swirl = [&](float seconds) {            // the look goes round, the trowel follows it
                for (int i = 0; i < int(seconds * 60.0f); i++) {
                    const float a = float(i) / 60.0f * 7.0f;
                    y.look_at(at + glm::vec3(std::cos(a) * 0.3f, 0.35f, std::sin(a) * 0.3f));
                }
            };
            swirl(1.0f);
            CHECK(t.stirred == 0.0f);                          // no water yet
            const uint16_t bucket = y.first(Kind::Bucket);
            rats::detail::set_content(&y.sim, *find_prop(y.s(), bucket), Content::Water, 0.0f);
            y.drop(bucket, at + glm::vec3(0, 0.5f, 0));
            CHECK(t.water == 1 && find_prop(y.s(), bucket)->content == Content::Empty);
            y.drop(bucket, at + glm::vec3(3, 0.2f, -3));
            y.look_at(at + glm::vec3(0, 0.35f, 0));
            y.run(0.5f);
            const float still = t.stirred;
            y.run(1.0f);
            CHECK(t.stirred - still < 0.02f);                  // holding it in is not stirring
            swirl(8.0f);
            CHECK(t.dollops == 3 + tune::TUB_DOLLOPS && t.cement == 0 && t.water == 0 && t.stirred == 0.0f);
            // scrapped or sunk, it returns
            y.drop(t.prop, base_of(y.s()).scrap + glm::vec3(0, 0.6f, 0));
            y.run(1.0f);
            CHECK(find_prop(y.s(), t.prop) && glm::distance(find_prop(y.s(), t.prop)->pos, at) < 0.1f && t.dollops == 3 + tune::TUB_DOLLOPS);
        }
    }

    void test_mortar_in_the_face() {   // ASM-13
        Yard y(0, 2);
        const uint16_t trowel = y.first(Kind::Trowel);
        y.stand({0, 0, 9}, 0.0f);
        y.stand({0, 0, 5}, 0.0f, 1);
        y.drop(trowel, y.s().players[0].pos + glm::vec3(0, 0.1f, -0.5f));
        y.grab(trowel);
        y.mortar(y.s().players[1].pos + glm::vec3(0, 0.2f, 0));
        CHECK(y.s().players[1].muddy > 3.0f && y.s().players[0].muddy == 0.0f && y.s().players[1].dead <= 0.0f && y.s().players[1].knocked <= 0.0f);
        CHECK(trowel_load(*find_prop(y.s(), trowel)) == tune::TROWEL_DOLLOPS - 1 && y.s().players[0].held == trowel);
        y.run(tune::MUD_SECONDS);
        CHECK(y.s().players[1].muddy == 0.0f);
        // an empty trowel is thrown as before
        find_prop(y.s(), trowel)->content = Content::Empty;
        y.press(PressThrow);
        CHECK(y.s().players[0].held == 0);
    }

    // ASM-12: a rat inside or in front can reach every joint of every building.
    void test_joints() {
        for (const Contract& c : contracts()) {
            GameState s;
            s.contract.id = int(&c - contracts().data());
            s.slots.assign(c.slots.size(), SlotState{});
            for (int i = 0; i < int(c.slots.size()); i++) {
                const std::vector<glm::vec3> joints = joint_points(s, i);
                CHECK(joints.size() >= 2 && joints.size() <= 4);
                for (const glm::vec3& at : joints) CHECK(glm::distance(at, c.slots[size_t(i)].pos) < tune::PANEL_W);
            }
        }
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
            Yard y;                                             // a high fall that does not kill does not flatten either
            y.stand({12, 4.5f, 10}, 0.0f);
            y.run(1.3f);
            const Player& p = y.s().players[0];
            CHECK((p.flags & PlayerGrounded) && p.pos.y < 1.5f);
            CHECK(p.dead <= 0.0f && p.knocked <= 0.0f);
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
            y.stand({x, ground_height(Land::Meadow, x, z), z}, 0.0f);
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
                const float h = ground_height(Land::Meadow, x, z);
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
            CHECK(std::fabs(ground_height(Land::Meadow, at.x, at.z)) < 0.001f);
        CHECK(ground_height(Land::Meadow, yard::DACHA.x, yard::DACHA.z) == yard::DACHA.y);

        // a sack rolling down a hill stays on top of the ground
        const uint16_t sack = sim_spawn_prop(&y.sim, Kind::Cement, on_ground(Land::Meadow, -50.0f, 40.0f) + glm::vec3(0, 6, 0));
        y.run(4.0f);
        const Prop* p = find_prop(y.s(), sack);
        CHECK(p && p->pos.y > ground_height(Land::Meadow, p->pos.x, p->pos.z) - 0.05f);
    }

    void test_driving() {   // VEH-01, VEH-06
        for (int v = 0; v < tune::VEHICLE_KINDS; v++) {
            Yard y;
            y.run(1.0f);
            const float rest = y.s().vehicles[v].pos.y;
            CHECK(std::fabs(rest) < 0.15f);
            y.park(v, {-10.0f, 0.1f, -13.5f}, EAST);                   // room to manoeuvre
            y.drive(v);
            const glm::vec3 from = y.s().vehicles[v].pos;
            y.in[0].move_y = 1.0f;
            y.run(2.5f);
            const glm::vec3 moved = y.s().vehicles[v].pos - from;
            CHECK(moved.x > 3.0f && std::fabs(moved.z) < 1.0f);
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

    void test_seats() {   // VEH-01: where the driver looks does not turn the seat, the excavator's house does
        Yard y;
        y.drive(int(VehicleKind::Digger));
        const auto ahead = [&](int k) { return vehicle_seat(y.s(), k) * glm::vec3(0, 0, -1); };
        const glm::vec3 before = ahead(2);
        const glm::vec3 eye = vehicle_eye(y.s(), 2);
        y.in[0].yaw = 2.5f;
        y.in[0].pitch = 0.6f;
        y.run(1.0f);
        CHECK(std::fabs(y.s().players[0].yaw - 2.5f) < 0.01f);
        CHECK(glm::distance(ahead(2), before) < 0.02f && glm::distance(vehicle_eye(y.s(), 2), eye) < 0.02f);
        y.s().vehicles[2].swing = EAST;
        CHECK(glm::dot(ahead(2), y.s().vehicles[2].rot * glm::vec3(1, 0, 0)) > 0.99f);
        y.s().vehicles[0].swing = EAST;                                // the crane's boom turns behind the cab
        CHECK(glm::dot(ahead(0), y.s().vehicles[0].rot * glm::vec3(0, 0, -1)) > 0.99f);
    }

    void test_run_over() {   // DTH-02
        Yard y(0, 2);
        y.park(1, {-5.0f, 0.1f, 8.0f}, EAST);                          // a clear lane in front of the parked ones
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
                const float here = ground_height(Land::Meadow, a.x, a.y);
                CHECK(std::fabs(ground_height(Land::Meadow, a.x + d.x, a.y + d.y) - here) < 0.3f);              // no steep climb
                CHECK(std::fabs(ground_height(Land::Meadow, a.x - d.y * 2, a.y + d.x * 2) - here) < 0.5f);      // no side slope
            }
        for (const Placed& p : scenery(Land::Meadow)) CHECK(p.kind == Decor::Fence || site_road_distance(p.pos.x, p.pos.z) > 5.0f);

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
        for (int k = 0; k < tune::VEHICLE_KINDS; k++) {
            y.drive(k);
            y.press(PressBeacon);
            for (int i = 0; i < tune::VEHICLE_KINDS; i++) CHECK(y.s().vehicles[i].beacon == (i == k));
            y.press(PressUse);                       // stays on when the driver gets out
            CHECK(y.s().vehicles[k].beacon && y.s().players[0].vehicle == NOBODY);
            y.drive(k);
            y.press(PressBeacon);
            CHECK(!y.s().vehicles[k].beacon);
            y.press(PressUse);
        }
    }

    void test_horns() {   // VEH-11
        Yard y;
        const auto honks = [&] {
            int n = 0;
            for (const Event& e : y.s().events) n += e.seq && e.sound == Sound::Horn;
            return n;
        };
        y.press(PressHorn);                          // on foot the key does nothing
        CHECK(honks() == 0);
        for (int k = 0; k < tune::VEHICLE_KINDS; k++) {
            for (const bool working : {false, true}) {
                y.drive(k);
                y.s().vehicles[k].working = working;
                for (Event& e : y.s().events) e = {};
                y.press(PressHorn);
                CHECK(honks() == 1);
                for (const Event& e : y.s().events)
                    if (e.sound == Sound::Horn && e.seq) CHECK(glm::distance(e.pos, y.s().vehicles[k].pos) < 1.0f);
                y.s().vehicles[k].working = false;
                y.press(PressUse);
            }
        }
        y.drive(int(VehicleKind::Cargo));            // the left button no longer honks
        for (Event& e : y.s().events) e = {};
        y.press(PressGrab);
        CHECK(honks() == 0);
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

    void test_boom_clears_the_cab() {   // VEH-02: however low it swings
        const struct { VehicleKind kind; float half; } cranes[] = {{VehicleKind::Crane, 0.25f}, {VehicleKind::Titan, 0.44f}};     // half the height of the outer section (*.blend)
        for (const auto& c : cranes) {
            Vehicle v;
            v.kind = c.kind;
            const glm::vec3 pivot = boom_pivot(v);
            float roof = 0.0f, back = -10.0f;                           // top of what stands in front of the house, its rear edge
            for (const physics::BoxPart& b : vehicle_shape(c.kind)) {
                if (b.center.z > 0.0f) continue;
                roof = std::max(roof, b.center.y + b.half.y);
                if (b.center.y > 1.0f) back = std::max(back, b.center.z + b.half.z);
            }
            CHECK(pivot.y + std::tan(tune::BOOM_LOW) * (pivot.z - back) - c.half / std::cos(tune::BOOM_LOW) > roof - (c.kind == VehicleKind::Titan ? 0.0f : -0.05f));
        }
    }

    void test_ultra_heavy_crane() {   // VEH-13
        // five sections, and even all the way out each of them still sits in the one before it
        const float out = (tune::TITAN_BOOM_MAX - TITAN_MOUTH) / float(tune::TITAN_SECTIONS), in = (tune::TITAN_BOOM_MIN - TITAN_MOUTH) / float(tune::TITAN_SECTIONS);
        CHECK(tune::TITAN_SECTIONS == 5 && in > 0.05f && out + 0.3f < TITAN_SECTION);
        float wide = 1.0f, high = 1.0f;
        for (int i = 0; i < tune::TITAN_SECTIONS; i++) {
            const physics::CollisionMesh* mesh = model_mesh(("titan_" + std::to_string(i + 1)).c_str());
            CHECK(mesh != nullptr);
            if (!mesh) continue;
            glm::vec3 low(100.0f), top(-100.0f);
            for (const glm::vec3& p : mesh->verts) { low = glm::min(low, p); top = glm::max(top, p); }
            CHECK(std::fabs(top.z - TITAN_SECTION) < 0.05f && low.z > -0.05f);
            CHECK(top.x < wide && top.y < high);                         // thinner and thinner
            wide = top.x;
            high = top.y;
        }

        Yard y;
        const int k = int(VehicleKind::Titan);
        const Vehicle& v = y.s().vehicles[k];
        CHECK(v.model == 1 && v.kind == VehicleKind::Titan && is_crane(v.kind));
        y.park(k, {15.0f, 0.1f, -13.0f}, 0.0f);
        y.drive(k);
        y.press(PressThrow);
        CHECK(v.working);
        const auto steer = [&](float x, float up, uint8_t buttons, float seconds) {
            y.in[0].move_x = x;
            y.in[0].move_y = up;
            y.in[0].buttons = buttons;
            y.run(seconds);
            y.in[0].move_x = y.in[0].move_y = 0.0f;
            y.in[0].buttons = 0;
        };
        steer(0, -1.0f, 0, 2.6f);                                         // the arm up, then all five sections out
        steer(0, 1.0f, BtnSprint, 13.0f);
        CHECK(v.reach == tune::TITAN_BOOM_MAX && glm::distance(boom_tip(v), v.pos + v.rot * TITAN_PIVOT) > 33.9f);
        CHECK(v.hoist.tip.y > 25.0f);                                     // over any building there is
        // the hook comes down to the ground from there, and what it takes goes up again
        for (int i = 0; i < 100 && v.hoist.hook.y > 2.2f; i++) steer(0, 0, BtnDown, 0.1f);
        y.run(3.0f);
        CHECK(v.hoist.hook.y < 2.3f);
        const glm::vec3 under = v.hoist.hook;
        const uint16_t load = spawn_panel(y, Kind::PanelSlab2, {under.x, ground_height(Land::Meadow, under.x, under.z) + 0.15f, under.z}, 0.0f);
        for (int i = 0; i < 40 && v.hoist.hook.y > find_prop(y.s(), load)->pos.y + 1.0f; i++) steer(0, 0, BtnDown, 0.05f);
        y.press(PressGrab);
        CHECK(v.hoist.attached == load);
        steer(0, 0, BtnJump, 4.0f);
        CHECK(find_prop(y.s(), load)->pos.y > 10.0f);
        steer(1.0f, 0, 0, 5.0f);                                          // swung sideways, where it is weakest
        steer(0, -1.0f, 0, 0.5f);
        y.run(2.0f);
        CHECK(v.hoist.attached == load && (v.rot * glm::vec3(0, 1, 0)).y > 0.97f && glm::distance(v.pos, glm::vec3(15.0f, v.pos.y, -13.0f)) < 0.5f);
        const std::string text = save_write(y.sim, {"x", 1, 0.0});
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, text, &info));
        CHECK(again.state.vehicles[k].reach == tune::TITAN_BOOM_MAX && again.state.vehicles[k].hoist.attached == load && std::fabs(again.state.vehicles[k].hoist.rope - v.hoist.rope) < 0.001f);
        sim_destroy(&again);
        steer(0, -1.0f, BtnSprint, 13.0f);
        CHECK(v.reach == tune::TITAN_BOOM_MIN);
        // it is stronger and longer than the others, and it stands on their shelf
        Vehicle heavy;
        heavy.model = 2;
        CHECK(boom_max(v) > 1.5f * boom_max(heavy) && cable_force(v) > 2.0f * cable_force(heavy) && lift_speed(v) > lift_speed(heavy) && top_speed(v) < top_speed(heavy));
        const int m = machine_of(VehicleKind::Titan, 1);
        CHECK(shelf_of(m) == shelf_of(0) && machines()[size_t(m)].price > machines()[size_t(machine_of(VehicleKind::Crane, 2))].price);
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

    // Walks there, as the crow flies.
    void walk(Yard& y, glm::vec3 to, int player = 0) {
        for (int i = 0; i < 400; i++) {
            const glm::vec3 d = to - y.s().players[player].pos;
            if (glm::length(glm::vec2(d.x, d.z)) < 0.15f) break;
            y.in[player].yaw = std::atan2(d.x, -d.z);
            y.in[player].pitch = 0.0f;
            y.in[player].move_y = 1.0f;
            y.run(1.0f / 60.0f);
        }
        y.in[player].move_y = 0.0f;
        y.run(0.3f);
        const glm::vec3 d = to - y.s().players[player].pos;
        CHECK(glm::length(glm::vec2(d.x, d.z)) < 0.4f);
    }
    // West of the switch, the drum or the crate, looking at it.
    void face(Yard& y, glm::vec3 at, int player = 0) {
        y.stand(at + glm::vec3(-1.3f, 0, 0), EAST, player);
    }
    void hang_lamps(Yard& y) {
        const Contract& c = contract_of(y.s());
        for (int i = 0; i < int(c.lamps.size()); i++) sim_spawn_prop(&y.sim, Kind::Lamp, lamp_spot(c, i));
        y.run(0.05f);
        CHECK(int(y.s().power.hung) == (1 << c.lamps.size()) - 1);
    }

    void light_up(Yard& y) {
        const int lamps = int(contract_of(y.s()).lamps.size());
        if (!lamps) return;
        hang_lamps(y);
        for (int i = 0; i < lamps; i++) y.s().power.cables.push_back({int8_t(i - 1), int8_t(i), 0, {}, {}});
        y.s().power.on = true;
        y.run(0.1f);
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
            CHECK(y.s().contract.done == (c.deadline > 0.0f && c.lamps.empty()));      // ELE-06: not in the dark
            light_up(y);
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
            const glm::vec3 out[4] = {{0, 0, -1.6f}, {-1.6f, 0, 0}, {1.6f, 0, 0}, {0, 0, 0.2f}};     // the roof from below
            const float yaw[4] = {glm::pi<float>(), EAST, WEST, 0.0f};
            if (y.s().players[0].held) y.press(PressGrab);              // the walk around the corner is a jump here
            y.stand({s.pos.x + out[i].x, 0.0f, s.pos.z + out[i].z}, yaw[i]);
            if (y.s().players[0].held != trowel) {
                y.drop(trowel, y.s().players[0].pos + forward_of(yaw[i]) * 0.5f);
                y.grab(trowel);
            }
            y.mortar_slot(i);
            CHECK(y.s().slots[size_t(i)].mortared);
        }
        y.run(0.2f);
        CHECK(y.s().contract.done);
        CHECK(y.s().contract.stars >= 2);
        CHECK(y.s().contract.quality > 0.7f);
    }

    // Fills the slots of a plan from..to in order, the way players have to.
    void build(Yard& y, int from, int to, bool mortar) {
        const Contract& c = contract_of(y.s());
        for (int i = from; i < to; i++) {
            CHECK(sim_place_panel(&y.sim, spawn_panel(y, c.slots[size_t(i)].kind, c.slots[size_t(i)].pos, c.slots[size_t(i)].yaw), i));
            y.s().slots[size_t(i)].mortared = mortar;
        }
    }
    int standing(Yard& y) {
        int n = 0;
        for (const SlotState& slot : y.s().slots) n += slot.prop != 0;
        return n;
    }

    void test_bureau() {   // BUR-01 .. BUR-04, CON-08
        Yard y(BUREAU, 4);
        CHECK(y.s().bureau && y.s().props.empty());
        // nobody gets out, however they run and jump
        for (int dir = 0; dir < 8; dir++) {
            for (int p = 0; p < 4; p++) {
                y.in[p].yaw = float(dir) * 0.785f + float(p);
                y.in[p].move_y = 1.0f;
                y.in[p].buttons = BtnSprint | BtnJump;
            }
            y.run(2.0f);
            for (const Player& p : y.s().players) {
                CHECK(std::fabs(p.pos.x) < BUREAU_HALF.x && std::fabs(p.pos.z) < BUREAU_HALF.z);
                CHECK(p.pos.y > 0.3f && p.pos.y < 2.0f && p.dead <= 0.0f);
            }
        }
        for (PlayerInput& in : y.in) { in.move_y = 0.0f; in.buttons = 0; }
        y.run(1.0f);
        for (int p = 1; p < 4; p++) y.stand({0.6f + 0.6f * float(p), 0, 0.3f}, 0.0f, p);
        y.stand({2.3f, 0, 0}, EAST);
        CHECK(find_interaction(y.s(), 0).act == Act::LockedDoor);
        y.press(PressUse);
        CHECK(y.s().bureau);

        // walk to the computer from the spawn
        y.stand({0.6f, 0, 0}, WEST);
        y.in[0].move_y = 1.0f;
        y.run(1.0f);
        y.in[0].move_y = 0.0f;
        CHECK(find_interaction(y.s(), 0).act == Act::Computer);
        y.press(PressUse);
        CHECK(y.s().desk.user == 0);
        y.stand({-1.0f, 0, 0.6f}, WEST, 1);
        CHECK(find_interaction(y.s(), 1).act != Act::Computer);          // one at a time
        const glm::vec3 seat = y.s().players[0].pos;
        const auto push = [&](float x, float up) {
            y.in[0].move_x = x;
            y.in[0].move_y = up;
            y.run(0.3f);                                                  // holding it moves one step only
            y.in[0].move_x = y.in[0].move_y = 0.0f;
            y.run(0.1f);
        };
        const std::vector<int> offered = offers_in(y.s().ledger, Category::Small), large = offers_in(y.s().ledger, Category::Large);
        const std::vector<int> small(offered.begin() + tune::OFFERS, offered.end());       // those written by hand
        CHECK(small.size() == contracts_in(Category::Small).size() && is_generated(offered[0]) && by_hand(small.back()) == contracts_in(Category::Small).back());
        // the front page first (BUR-05)
        CHECK(y.s().desk.page == DeskPage::Home && y.s().desk.row == HomeContracts);
        push(0, -1);
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Pool);
        y.press(PressThrow);
        CHECK(y.s().desk.page == DeskPage::Home && y.s().desk.row == HomePool);
        push(0, 1);
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Contracts);
        CHECK(y.s().desk.contract == small[0]);
        push(0, -1);
        CHECK(y.s().desk.contract == small[1]);
        push(0, 1);
        push(0, 1);
        CHECK(y.s().desk.contract == offered[tune::OFFERS - 1]);
        push(1, 0);
        push(1, 0);
        CHECK(y.s().desk.contract == large[0]);
        CHECK(glm::distance(seat, y.s().players[0].pos) < 0.05f);
        push(0, -1);
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Paper);
        y.press(PressThrow);                                              // changed our mind
        CHECK(y.s().desk.page == DeskPage::Contracts && y.s().desk.user == 0);
        y.press(PressUse);
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Packing && y.s().desk.signing <= 0.0f);
        // the crane stays at home (LOAD-05)
        CHECK(y.s().desk.row == LoadMachines && y.s().loadout.machine[0] == 1);
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Machines);
        y.press(PressUse);
        CHECK(y.s().loadout.machine[0] == 0);
        y.press(PressThrow);
        CHECK(y.s().desk.page == DeskPage::Packing && y.s().desk.row == LoadMachines && y.s().loadout.machine[0] == 0);
        push(0, -1);
        push(-1, 0);
        CHECK(y.s().loadout.molds == contract_at(large[1]).molds - 1);
        y.press(PressUse);                                                // done with the molds, not signed yet
        CHECK(y.s().desk.row == LoadSign && y.s().desk.signing <= 0.0f);
        y.press(PressUse);
        CHECK(y.s().desk.signing > 0.0f && y.s().bureau);
        const uint32_t heard = y.s().event_seq;
        y.run(tune::SIGN_SECONDS + 0.2f);
        CHECK(!y.s().bureau && y.s().contract.id == large[1]);
        CHECK(y.s().slots.size() == contract_at(large[1]).slots.size());
        for (const Vehicle& v : y.s().vehicles) CHECK(!v.model);          // no machines at all: there is the small mixer
        CHECK(y.s().event_seq >= heard && y.s().desk.user == NOBODY);
        for (int p = 0; p < 4; p++) CHECK(y.s().players[p].active && glm::distance(y.s().players[p].pos, spawn_point(y.s(), p)) < 0.6f);

        // stand up, leave, and somebody who leaves the game frees the chair
        Yard z(BUREAU, 2);
        z.stand({-1.1f, 0, 0}, WEST);
        z.press(PressUse);
        z.press(PressThrow);
        CHECK(z.s().desk.user == NOBODY);
        z.press(PressUse);
        CHECK(z.s().desk.user == 0);
        sim_remove_player(&z.sim, 0);
        CHECK(z.s().desk.user == NOBODY);
    }

    void test_leaving_the_computer() {   // BUR-02: whoever sat there takes no contract along
        Yard y(BUREAU, 2);
        const int id = offer(3, Category::Gigantic, 0);
        y.s().desk.user = 1;
        y.s().desk.contract = id;
        sim_remove_player(&y.sim, 1);
        CHECK(y.s().desk.user == NOBODY && y.s().desk.contract == id);
    }

    void test_back_to_the_bureau() {   // CON-05, CON-08
        Yard y(6, 2);
        build(y, 0, int(y.s().slots.size()), true);
        y.run(0.1f);
        CHECK(y.s().contract.done && !y.s().bureau);
        const int pay = y.s().contract.pay;
        CHECK(y.s().ledger.stars[6] == 4 && y.s().ledger.bulbles == pay && pay > 0);
        y.run(tune::RETURN_SECONDS + 0.2f);
        CHECK(y.s().bureau && by_hand(y.s().desk.contract) == 6);
        CHECK(y.s().ledger.stars[6] == 4 && y.s().ledger.bulbles == pay);
        CHECK(y.s().players[1].active && std::fabs(y.s().players[1].pos.x) < BUREAU_HALF.x);
        CHECK(sim_load(&y.sim, 0));                                       // a second site after the first
        y.run(0.5f);
        CHECK(!y.s().contract.done && y.s().contract.pay == 0 && standing(y) == 0);
    }

    void test_categories_and_lands() {   // CON-07, WLD-05
        bool lands[int(Land::Count)] = {};
        for (int k = 0; k < int(Category::Count); k++) CHECK(contracts_in(Category(k)).empty() == (Category(k) == Category::Gigantic));      // nobody has written one of those
        CHECK(contracts().size() <= size_t(tune::MAX_CONTRACTS));
        for (size_t id = 0; id < contracts().size(); id++) {
            const Contract& c = contracts()[id];
            lands[int(c.land)] = true;
            const size_t n = c.slots.size();
            if (c.category == Category::Small) CHECK(c.storeys == 1 && n <= 8);
            if (c.category == Category::Medium) CHECK(c.storeys <= 2 && n >= 9 && n <= 20);
            if (c.category == Category::Large) CHECK(c.storeys >= 4 && c.storeys <= 5 && n >= 36);
            CHECK(int(scaffold_modules(c).size()) == (has_stairs(c) ? 0 : c.storeys - 1));
        }
        CHECK(lands[int(Land::Meadow)] && lands[int(Land::Tundra)] && lands[int(Land::Steppe)]);

        for (const int id : {3, 8, 10, 11, 12}) {
            Yard y(id);
            const Contract& c = contract_of(y.s());
            const Base& b = base_of(y.s());
            const auto flat = [&](glm::vec3 at) { return std::fabs(ground_height(c.land, at.x, at.z)) < 0.01f; };
            for (const glm::vec3& at : {b.cement, b.sand, b.gravel, b.rebar, b.tap, rack_at(b), b.scrap, b.office, b.spawn, c.site}) CHECK(flat(at));
            std::vector<glm::vec3> before;
            for (const Prop& p : y.s().props) before.push_back(p.pos);
            y.run(3.0f);
            // nothing starts inside something else and gets pushed out
            for (size_t i = 0; i < before.size(); i++) {
                const glm::vec3 d = y.s().props[i].pos - before[i];
                CHECK(glm::length(glm::vec2(d.x, d.z)) < 0.12f);
            }
            for (int v = 0; v < tune::VEHICLE_KINDS; v++) {
                CHECK(glm::distance(y.s().vehicles[v].pos, b.parking[v]) < 0.2f);
                CHECK(flat(b.parking[v]));
            }
            int molds = 0;
            for (const Mold& m : y.s().molds) molds += m.prop != 0;
            CHECK(molds == c.molds);
            for (const Placed& p : scenery(c.land))
                if (p.kind != Decor::Fence && p.kind != Decor::Banner) CHECK(std::max(std::fabs(p.pos.x), std::fabs(p.pos.z)) > 22.0f);
            // supplies work here as they do at home
            y.stand(b.sand + glm::vec3(1.6f, 0, 0), WEST);
            y.press(PressUse);
            CHECK(y.s().players[0].held != 0);
            y.press(PressRespawn);
            CHECK(glm::distance(y.s().players[0].pos, spawn_point(y.s(), 0)) < 0.6f);
        }
        for (const Land land : {Land::Tundra, Land::Steppe})             // no water there, so nobody drowns
            for (float x = -98.0f; x < 99.0f; x += 3.7f)
                for (float z = -98.0f; z < 99.0f; z += 3.7f) CHECK(ground_height(land, x, z) >= 0.0f);
    }

    // Everything about a generated contract that can go wrong on paper, for thousands of them.
    // The rooms of a storey as a graph: how many doors lie between them, never through a stairwell.
    struct Rooms {
        const Contract& c;
        int storey;
        std::vector<glm::vec3> at;
        std::vector<char> stairs;                      // a stairwell, on the highest storey as well
        std::vector<int> slab;
        std::set<std::pair<int, int>> doors;           // in half metres
        static std::pair<int, int> key(glm::vec3 p) { return {int(std::lround(p.x * 4.0f)), int(std::lround(p.z * 4.0f))}; }
        Rooms(const Contract& contract, int s) : c(contract), storey(s) {
            std::set<std::pair<int, int>> wells;
            for (const Slot& a : c.slots) if (a.kind == Kind::PanelStairs) wells.insert(key(a.pos));
            for (int i = 0; i < int(c.slots.size()); i++) {
                const Slot& a = c.slots[size_t(i)];
                if (a.storey != s) continue;
                if (is_slab(a.kind)) { at.push_back(a.pos); stairs.push_back(wells.contains(key(a.pos))); slab.push_back(i); }
                if (a.kind == Kind::PanelDoor) doors.insert(key(a.pos));
            }
        }
        bool door(glm::vec3 p) const {
            const auto [x, z] = key(p);
            for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) if (doors.contains({x + dx, z + dz})) return true;
            return false;
        }
        int find(glm::vec3 p) const {
            for (size_t i = 0; i < at.size(); i++) if (glm::length(glm::vec2(at[i].x - p.x, at[i].z - p.z)) < 0.2f) return int(i);
            return -1;
        }
        std::vector<int> far_from(const std::vector<int>& start) const {
            std::vector<int> out(at.size(), -1), open = start;
            for (int i : start) if (i >= 0) out[size_t(i)] = 0;
            for (size_t k = 0; k < open.size(); k++)
                for (size_t i = 0; open[k] >= 0 && i < at.size(); i++) {
                    if (out[i] >= 0 || stairs[i] || glm::distance(at[i], at[size_t(open[k])]) > PANEL_PITCH + 0.1f || !door((at[i] + at[size_t(open[k])]) * 0.5f)) continue;
                    out[i] = out[size_t(open[k])] + 1;
                    open.push_back(int(i));
                }
            return out;
        }
        std::vector<int> fronts() const {              // the rooms one steps into from the stairs
            std::vector<int> out;
            for (const Slot& a : c.slots) if (a.kind == Kind::PanelStairs && a.storey == 0) out.push_back(find(a.pos + yaw_quat(a.yaw) * glm::vec3(0, 0, PANEL_PITCH)));
            return out;
        }
    };

    // ASM-14: every flight leads from the room in front of it to the one above, and is closed to the others.
    void check_stairs(const Contract& c) {
        int flights = 0, wells = 0;
        for (int i = 0; i < int(c.slots.size()); i++) {
            const Slot& a = c.slots[size_t(i)];
            if (a.kind == Kind::PanelWell) {
                wells++;
                CHECK(std::count_if(a.supports.begin(), a.supports.end(), [&](int s) { const Slot& b = c.slots[size_t(s)]; return b.kind == Kind::PanelStairs && b.storey == a.storey && std::fabs(b.yaw - a.yaw) < 0.01f; }) == 1);
            }
            if (a.kind != Kind::PanelStairs) continue;
            flights++;
            CHECK(a.storey + 1 < c.storeys && a.supports.size() == size_t(a.storey ? 1 : 0));
            if (a.storey) CHECK(c.slots[size_t(a.supports[0])].kind == Kind::PanelWell && std::fabs(c.slots[size_t(a.supports[0])].yaw - a.yaw) < 0.01f);
            for (int s : {a.storey, a.storey + 1}) {
                const Rooms rooms(c, s);
                for (int turn = 0; turn < 4; turn++) {
                    const glm::vec3 side = yaw_quat(a.yaw + float(turn) * glm::half_pi<float>()) * glm::vec3(0, 0, 1);
                    CHECK(rooms.door(a.pos + side * (PANEL_PITCH / 2)) == (turn == 0));
                    if (turn == 0) CHECK(rooms.find(a.pos + side * PANEL_PITCH) >= 0);
                }
            }
        }
        CHECK(flights == wells && flights > 0 && flights % (c.storeys - 1) == 0);
    }

    enum class Numbers { Now, Drawn, Worlds };         // the ones on the board; from before 0.16; from before 0.19
    int offered(Numbers which, uint32_t board, int category, int place) {
        return which == Numbers::Now ? offer(board, Category(category), place) : old_offer(board, Category(category), place, which == Numbers::Worlds);
    }

    void check_generated_contracts(Numbers which) {
        const bool old = which == Numbers::Drawn, now = which == Numbers::Now;
        int cheapest = 1 << 30, across = 0, terraces = 0;
        for (const int m : shop_list()) cheapest = std::min(cheapest, machines()[size_t(m)].price);
        std::set<std::string> plans[4];
        std::set<int> pays;
        size_t largest = 0;
        int tallest = 0;
        bool lands[int(Land::Count)] = {};
        int lamps[2] = {};
        uint32_t board = 1;
        constexpr int BOARDS = 400;
        for (int n = 0; n < BOARDS; n++, board = next_board(board)) {
            for (int k = 0; k < (now && n % 10 == 0 ? 4 : 3); k++) {
                std::set<std::string> names;
                for (int place = 0; place < tune::OFFERS; place++) {
                    const int id = offered(which, board, k, place);
                    CHECK(is_generated(id) && contract_exists(id));
                    const Contract& c = contract_at(id);
                    CHECK(contract_exists(id));
                    const int before = g_failures, panels = int(c.slots.size());
                    names.insert(c.name);
                    pays.insert(c.base_pay);
                    lands[int(c.land)] = true;
                    CHECK(c.category == Category(k) && c.number >= 100 && c.closing[0]);
                    const bool inside = has_stairs(c);                                       // ASM-14
                    if (!now) CHECK(!inside);
                    else CHECK(inside == (c.storeys > 1 && c.slots.size() > 18) || k == 1);
                    CHECK(k < 2 || !now || inside);
                    CHECK(int(scaffold_modules(c).size()) == (inside ? 0 : c.storeys - 1));
                    if (inside) check_stairs(c);
                    if (k == 3) {
                        largest = std::max(largest, c.slots.size());
                        tallest = std::max(tallest, c.storeys);
                        CHECK(c.storeys >= 5 && c.storeys <= 8 && panels >= 120 && panels < tune::MAX_SLOTS && c.world->away && c.molds == 4);
                    }
                    if (k == 0) CHECK(c.storeys == 1 && panels >= 4 && panels <= 13);
                    if (k == 1) CHECK(c.storeys <= 2 && panels >= 9 && panels <= (now ? 47 : 46));
                    if (k == 2) CHECK(c.storeys >= 3 && c.storeys <= 5 && panels >= 34 && panels <= (now ? 135 : 130));

                    // pay follows the work, within what hurry, quality and land add
                    const float each = float(c.base_pay - tune::PAY_LAMP * int(c.lamps.size())) / float(panels);
                    const bool far = c.world ? c.world->away : c.site == yard::DACHA;
                    CHECK(far || (each >= 240.0f && each <= (k == 3 ? 700.0f : 600.0f)));
                    if (k == 0) CHECK(c.base_pay * 3 / 2 < cheapest);
                    lamps[c.lamps.empty() ? 0 : 1]++;
                    CHECK(c.deadline >= 600.0f && c.deadline <= (k == 3 ? 30.0f : 4.0f) * 3600.0f && c.min_quality >= 0.3f && c.min_quality <= 0.7f);
                    across += far;

                    std::string plan;
                    glm::vec3 low(1e9f), high(-1e9f);
                    for (int i = 0; i < panels; i++) {
                        const Slot& a = c.slots[size_t(i)];
                        plan += char('0' + int(a.kind));
                        plan += std::to_string(int(std::lround((a.pos.x - c.site.x) * 10))) + "," + std::to_string(int(std::lround((a.pos.z - c.site.z) * 10))) + ";";
                        low = glm::min(low, a.pos);
                        high = glm::max(high, a.pos);
                        for (int s : a.supports) CHECK(s >= 0 && s < i);                    // can be built in this order
                        CHECK(a.supports.empty() == (a.storey == 0 && !is_slab(a.kind)));
                        CHECK(carriers(c, i).size() + (a.kind == Kind::PanelWell) == a.supports.size());                  // waits for what it stands on, no more
                        if (is_slab(a.kind)) CHECK(carriers(c, i).size() >= 3);
                        for (int j = 0; j < i; j++) CHECK(glm::distance(a.pos, c.slots[size_t(j)].pos) > 0.9f);
                    }
                    plans[k].insert(plan);

                    // from the stairs, or the first room, through doors into every room of every storey
                    for (int s = 0; s < c.storeys; s++) {
                        if (inside) {
                            const Rooms hall(c, s);
                            const std::vector<int> fronts = hall.fronts(), far = hall.far_from({fronts[0]});
                            for (int f : fronts) CHECK(f >= 0);
                            for (size_t i = 0; i < far.size(); i++) CHECK((far[i] >= 0) == !hall.stairs[i]);
                            if (s == 0) {                                               // and one can get in
                                bool in = false;
                                for (size_t i = 0; i < far.size(); i++)
                                    for (const glm::vec3& d : {glm::vec3(0, 0, PANEL_PITCH), glm::vec3(0, 0, -PANEL_PITCH), glm::vec3(PANEL_PITCH, 0, 0), glm::vec3(-PANEL_PITCH, 0, 0)})
                                        in = in || (hall.find(hall.at[i] + d) < 0 && hall.door(hall.at[i] + d * 0.5f));
                                CHECK(in);
                            }
                            terraces += s && far.size() < Rooms(c, s - 1).at.size();
                            continue;
                        }
                        std::vector<glm::vec3> rooms;
                        for (const Slot& a : c.slots) if (a.storey == s && a.kind == Kind::PanelSlab) rooms.push_back(a.pos);
                        const auto door = [&](glm::vec3 at) {
                            for (const Slot& a : c.slots)
                                if (a.storey == s && a.kind == Kind::PanelDoor && glm::length(glm::vec2(a.pos.x - at.x, a.pos.z - at.z)) < 0.1f) return true;
                            return false;
                        };
                        std::vector<bool> seen(rooms.size(), false);
                        size_t start = 0;
                        if (c.storeys > 1) {
                            const glm::vec3 stair = scaffold_modules(c)[0];
                            for (size_t i = 0; i < rooms.size(); i++)
                                if (glm::length(glm::vec2(rooms[i].x - stair.x, rooms[i].z - stair.z)) < 2.0f) start = i;
                            CHECK(std::fabs(rooms[start].z - stair.z) < 0.01f && door(rooms[start] + glm::vec3(PANEL_PITCH / 2, 0, 0)));
                        }
                        std::vector<size_t> open = {start};
                        seen[start] = true;
                        while (!open.empty()) {
                            const size_t at = open.back();
                            open.pop_back();
                            for (size_t i = 0; i < rooms.size(); i++)
                                if (!seen[i] && glm::distance(rooms[i], rooms[at]) < PANEL_PITCH + 0.1f && door((rooms[i] + rooms[at]) * 0.5f)) { seen[i] = true; open.push_back(i); }
                        }
                        CHECK(std::find(seen.begin(), seen.end(), false) == seen.end());
                        if (s) terraces += rooms.size() < size_t(std::count_if(c.slots.begin(), c.slots.end(), [&](const Slot& a) { return a.storey == s - 1 && a.kind == Kind::PanelSlab; }));
                    }

                    // the building, its foundation and its stairs leave the base alone and stand on level ground
                    const Base& b = world_at(id).base;
                    const bool tower = c.storeys > 1 && !inside;                              // a scaffold in the east
                    const float east = tower ? 2.3f : 0.8f;
                    const auto away = [&](glm::vec3 at) {
                        const float dx = std::max({low.x - 0.8f - at.x, 0.0f, at.x - high.x - east}), dz = std::max({low.z - 0.8f - at.z, 0.0f, at.z - high.z - (tower ? 3.4f : 0.8f)});
                        return std::sqrt(dx * dx + dz * dz);
                    };
                    if (c.world || !far) {
                        for (int i = 0; i < c.molds; i++) CHECK(away(b.mold_home[i]) > 1.42f);
                        for (int i = 0; i < tune::VEHICLE_KINDS; i++) CHECK(away(b.parking[i]) > 3.0f);
                        for (const glm::vec3& at : {b.cement, b.sand, b.gravel, b.rebar, b.tap, b.scrap, rack_at(b)}) CHECK(away(at) > 1.5f);
                        for (int p = 0; p < tune::MAX_PLAYERS; p++) CHECK(away(b.spawn + glm::vec3(float(p) - 1.5f, 0, 0)) > 0.5f);
                    }
                    if (!c.world || n % 25 == 0) for (float x : {low.x - 0.8f, high.x + east})
                        for (float z : {low.z - 0.8f, high.z + 0.8f}) CHECK(std::fabs(ground_height(world_at(id), x, z) - c.site.y) < 0.05f);

                    // VEH-02: the ordinary crane, standing 3 m from the north or south front, sets every part from above; of a
                    // gigantic building the long-boom crane (SHOP-02), and the ultra heavy one (VEH-13) from 6 m away
                    const float arm = k == 3 ? tune::HEAVY_BOOM_MAX : tune::BOOM_MAX;
                    if (k == 3) CHECK(high.y - c.site.y + 2.4f - TITAN_PIVOT.y < 20.0f && (high.z - low.z) / 2 + 6.0f < 16.0f);
                    CHECK(arm_needed(c) < arm);
                    if (g_failures != before) { std::fprintf(stderr, "contract %d (%s, %d panels, land %d)\n", id, c.name, panels, int(c.land)); return; }
                }
                CHECK(names.size() == size_t(tune::OFFERS));                                // no board offers the same thing twice
            }
        }
        CHECK(across > 5 && terraces > 100);
        for (int l = 0; l < int(Land::Bureau); l++) CHECK(lands[l] || (old && l > int(Land::Steppe)));
        CHECK(plans[0].size() > 30 && plans[1].size() > BOARDS * 3 && plans[2].size() > size_t(BOARDS * (now ? 37 : 39) / 10) && pays.size() > 150);
        if (now) CHECK(largest > 800 && tallest == 8 && plans[3].size() > size_t(BOARDS / 10 * 39 / 10));
        CHECK(lamps[0] > BOARDS * 5 && lamps[1] > BOARDS * 5);                              // ELE-07: about half
    }
    void test_generated_contracts() { check_generated_contracts(Numbers::Now); }   // CON-07, CON-09, CON-10, ASM-03, ASM-09
    void test_old_generated_contracts() {   // the same for the numbers in old saves
        check_generated_contracts(Numbers::Drawn);
        for (const int bad : {-1, int(contracts().size()), 1 << 29 | 31 << 24, 1 << 30 | 255 << 22}) CHECK(!contract_exists(bad) && by_hand(bad) < 0);

        // Saved sites name their contract by number: what a number stands for must never change.
        const Contract& c = contract_at(1743084144);
        uint32_t sum = uint32_t(c.base_pay) * 31u + uint32_t(c.deadline) + uint32_t(c.land);
        for (const Slot& a : c.slots) sum = sum * 16777619u ^ (uint32_t(a.kind) << 20 ^ uint32_t(std::lround(a.pos.x * 50.0f) + 5000) << 8 ^ uint32_t(std::lround(a.pos.z * 50.0f) + 5000));
        if (sum != PINNED) std::fprintf(stderr, "the pinned contract is now %uu\n", sum);
        CHECK(sum == PINNED);
        uint32_t lit = 0;                                                                   // and one with lamps
        const Contract& bright = contract_at(2118135865);
        CHECK(bright.category == Category::Large && !bright.lamps.empty());
        for (const Slot& a : bright.slots) lit = lit * 16777619u ^ (uint32_t(a.kind) << 20 ^ uint32_t(std::lround(a.pos.x * 50.0f) + 5000) << 8 ^ uint32_t(std::lround(a.pos.z * 50.0f) + 5000));
        for (int slab : bright.lamps) lit = lit * 31u + uint32_t(slab);
        lit = lit * 31u + uint32_t(bright.base_pay) + uint32_t(bright.deadline);
        if (lit != PINNED_LIT) std::fprintf(stderr, "the pinned contract with lamps is now %uu\n", lit);
        CHECK(lit == PINNED_LIT);
    }

    void test_generated_contracts_before_019() { check_generated_contracts(Numbers::Worlds); }

    // Everything about a world that can go wrong on paper.
    void test_worlds() {   // WLD-08 .. WLD-10
        const auto level = [](const World& w, glm::vec3 at) { return std::fabs(ground_height(w, at.x, at.z) - at.y) < 0.01f; };
        for (int l = 0; l < int(Land::Bureau); l++) {
            std::set<std::pair<int, int>> homes, sites;
            int far = 0, over = 0;
            constexpr int SEEDS = 120;
            for (uint32_t seed = 1; seed <= SEEDS; seed++) {
                const Land land = Land(l);
                const std::shared_ptr<const World> made = make_world(land, seed * 7919u, 1 + int(seed % 4), 1 + int(seed % 3));
                const World& w = *made;
                const int before = g_failures;
                const Base& b = w.base;
                homes.insert({int(w.yards[0].middle.x), int(w.yards[0].middle.z)});
                sites.insert({int(w.site.x), int(w.site.z)});
                far += w.away;
                over += w.across;
                CHECK(!w.roads.empty() && w.yards.size() == (w.away ? 2u : 1u));                  // the plan worked out
                CHECK(w.across == (w.river && (river_centre(w, w.site.z) < w.site.x) != (river_centre(w, b.office.z) < b.office.x)));

                // the tap can be reached from the front (PRD-16)
                const glm::vec3 into = forward_of(b.tap_yaw), in_front = b.tap + into * 6.0f;
                CHECK(glm::dot(into, w.yards.front().middle - b.tap) > 0.0f);
                CHECK(std::max(std::fabs(in_front.x - w.yards.front().middle.x), std::fabs(in_front.z - w.yards.front().middle.z)) < w.yards.front().half);

                // yards are level, and everything stands inside of the right one
                const Fenced& home = w.yards.front();
                const Fenced& work = w.yards.back();
                const auto within = [](const Fenced& f, glm::vec3 at) { return std::max(std::fabs(at.x - f.middle.x), std::fabs(at.z - f.middle.z)) < f.half - 1.5f; };
                CHECK(level(w, w.site) && within(work, w.site));
                for (const glm::vec3& at : {b.cement, b.sand, b.gravel, b.rebar, b.tap, b.scrap}) CHECK(level(w, at) && within(home, at));
                for (const glm::vec3& at : b.mold_home) CHECK(level(w, at) && within(home, at));
                for (const glm::vec3& at : b.parking) CHECK(level(w, at) && within(home, at));
                CHECK(level(w, b.office) && within(home, b.office) && within(home, b.spawn) && glm::distance(b.office, b.spawn) < 9.0f);
                if (w.away) CHECK(glm::distance(home.middle, work.middle) > 45.0f);

                // roads: gentle, dry, free, and the first one joins the two yards
                for (const Road& road : w.roads) {
                    CHECK(road.line.size() == road.height.size());
                    for (size_t i = 0; i + 1 < road.line.size(); i++) {
                        const glm::vec2 d = glm::normalize(road.line[i + 1] - road.line[i]);
                        for (float t = 0.0f; t < 1.0f; t += 0.25f) {
                            const glm::vec2 a = glm::mix(road.line[i], road.line[i + 1], t);
                            const bool bridge = w.river && std::fabs(a.x - w.bridge.x) < BRIDGE_HALF + 1.0f && std::fabs(a.y - w.bridge.z) < 0.5f;
                            if (bridge) continue;
                            const float here = ground_height(w, a.x, a.y);
                            CHECK(here > tune::WATER_LEVEL + 0.4f && here < 8.0f);
                            CHECK(std::fabs(ground_height(w, a.x + d.x, a.y + d.y) - here) < 0.3f);
                            for (float side : {-2.0f, 2.0f}) CHECK(std::fabs(ground_height(w, a.x - d.y * side, a.y + d.x * side) - here) < 0.6f);
                        }
                    }
                }
                if (w.away) CHECK(std::max(std::fabs(w.roads[0].line.back().x - work.middle.x), std::fabs(w.roads[0].line.back().y - work.middle.z)) < work.half + 0.1f);
                for (const Placed& p : scenery(w)) {
                    if (!decor_solid(p.kind) || p.kind == Decor::Banner) continue;
                    CHECK(!on_a_road(w, p.pos.x, p.pos.z, 0.3f));
                    if (p.kind == Decor::Fence) continue;
                    for (const Fenced& f : w.yards) CHECK(std::max(std::fabs(p.pos.x - f.middle.x), std::fabs(p.pos.z - f.middle.z)) > f.half);
                }

                // the same number is the same world
                const std::shared_ptr<const World> again = make_world(land, seed * 7919u, 1 + int(seed % 4), 1 + int(seed % 3));
                for (float x = -90.0f; x < 95.0f; x += 23.0f) CHECK(ground_height(*again, x, -x * 0.7f) == ground_height(w, x, -x * 0.7f));
                CHECK(again->site == w.site && scenery(*again).size() == scenery(w).size());
                if (g_failures != before) { std::fprintf(stderr, "world of land %d, seed %u, away %d\n", l, seed * 7919u, int(w.away)); return; }
            }
            CHECK(homes.size() > SEEDS / 2 && sites.size() > SEEDS * 3 / 4);                      // no two alike
            CHECK(far > SEEDS / 4 && far < SEEDS * 4 / 5 && (over > 0) == (Land(l) == Land::Meadow));
        }
    }

    // What saves refer to by number: the plan of the world a contract is in, in whole metres.
    void test_pinned_worlds() {   // WLD-08, CON-09
        const auto sum_of = [](int id) {
            const Contract& c = contract_at(id);
            const World& w = *c.world;
            uint32_t sum = uint32_t(c.base_pay) * 31u + uint32_t(c.deadline) + uint32_t(c.land) * 7u + uint32_t(w.away);
            const auto add = [&](float v) { sum = sum * 16777619u ^ uint32_t(std::lround(v) + 5000); };
            for (const Slot& a : c.slots) sum = sum * 31u + uint32_t(a.kind);
            for (int slab : c.lamps) sum = sum * 31u + uint32_t(slab);
            for (const Fenced& f : w.yards) { add(f.middle.x); add(f.middle.z); add(f.half); }
            for (const Road& r : w.roads) { add(float(r.line.size())); add(r.line.back().x); add(r.line.back().y); }
            add(c.site.x); add(c.site.z);
            return sum;
        };
        const uint32_t now[7] = {sum_of(2045074032), sum_of(1992935079), sum_of(1890955563), sum_of(2140494448),      // the last one with lamps
                                 sum_of(2144833325), sum_of(2145706549), sum_of(2147392720)};   // since 0.19
        for (int i = 0; i < 7; i++) {
            if (now[i] != PINNED_WORLDS[i]) std::fprintf(stderr, "pinned world %d is now %uu\n", i, now[i]);
            CHECK(now[i] == PINNED_WORLDS[i]);
        }
    }

    void test_city_and_bog() {   // WLD-11, WLD-12
        int houses = 0, wet = 0;
        for (uint32_t seed = 1; seed <= 40; seed++) {
            const std::shared_ptr<const World> city = make_world(Land::City, seed * 7919u, 2, 1), bog = make_world(Land::Bog, seed * 7919u, 2, 1);
            // houses stand apart from each other and leave the road free as wide as it is
            const std::vector<Placed>& all = scenery(*city);
            std::vector<glm::vec3> tall;
            for (const Placed& p : all) if (p.kind == Decor::Tower || p.kind == Decor::House || p.kind == Decor::Shop) tall.push_back(p.pos);
            houses += int(tall.size());
            CHECK(city->roads.size() > 6);
            for (size_t i = 0; i < tall.size(); i++) {
                CHECK(!on_a_road(*city, tall[i].x, tall[i].z, 2.7f));
                for (size_t k = 0; k < i; k++) CHECK(glm::distance(tall[i], tall[k]) > 5.4f);
            }
            for (float x = -90.0f; x <= 90.0f; x += 3.0f)
                for (float z = -90.0f; z <= 90.0f; z += 3.0f) {
                    const float h = ground_height(*bog, x, z);
                    CHECK(h > tune::BOG_FLOOR - 0.01f);
                    wet += h < tune::WATER_LEVEL;
                }
        }
        CHECK(houses > 40 * 20);
        CHECK(wet > 40 * 61 * 61 / 25 && wet < 40 * 61 * 61 / 3);

        // wading: a rat stands in the deepest pool for longer than it can hold its breath, walks on, and a bucket stays where it is
        int id = 0;
        for (uint32_t board = 1; !id; board++) if (contract_at(offer(board, Category::Small, 1)).land == Land::Bog) id = offer(board, Category::Small, 1);
        const World& w = world_at(id);
        glm::vec3 pool(0, 9, 0);
        for (float x = -70.0f; x <= 70.0f; x += 1.0f)
            for (float z = -70.0f; z <= 70.0f; z += 1.0f) if (const float h = ground_height(w, x, z); h < pool.y) pool = {x, h, z};
        CHECK(pool.y < tune::WATER_LEVEL - 0.2f);
        Yard y(id);
        const int rat = 0;
        sim_teleport_player(&y.sim, rat, pool + glm::vec3(0, 0.5f, 0), 0.0f);
        const uint16_t bucket = sim_spawn_prop(&y.sim, Kind::Bucket, pool + glm::vec3(0.8f, 0.6f, 0.0f));
        for (int i = 0; i < int(tune::DROWN_SECONDS * 60.0f) * 2; i++) sim_step(&y.sim);
        CHECK(y.sim.state.players[rat].dead <= 0.0f && y.sim.state.players[rat].breath > 0.9f);
        const Prop* left = find_prop(y.sim.state, bucket);
        CHECK(left && glm::distance(left->pos, pool) < 3.0f);
        const glm::vec3 before = y.sim.state.players[rat].pos;
        PlayerInput in;
        in.move_y = 1.0f;
        for (int i = 0; i < 90; i++) { sim_set_input(&y.sim, rat, in); sim_step(&y.sim); }
        CHECK(glm::distance(before, y.sim.state.players[rat].pos) > 1.0f);
    }

    // WLD-10: every vehicle gets from its parking spot to the site, on the road.
    void test_worlds_are_driven() {
        for (int l = 0; l < int(Land::Bureau); l++) for (int k = 0; k < tune::VEHICLE_KINDS; k++) {
            // a small contract in this land with a site that is away
            int id = 0;
            for (uint32_t board = 10u + uint32_t(k) * 1000u; !id; board++) {
                const int candidate = offer(board, Category::Small, 1);
                const Contract& c = contract_at(candidate);
                if (c.land == Land(l) && c.world->away && (Land(l) != Land::Meadow || c.world->across == (k % 2 == 0))) id = candidate;
            }
            Yard y(id);
            const World& w = world_of(y.s());
            const Fenced& home = w.yards[0];
            // forward into the lane, along it to the gate, then the road
            std::vector<glm::vec2> route;
            const glm::vec2 gate = w.roads[0].line.front(), middle(home.middle.x, home.middle.z), from = gate - middle;
            const float out = std::fabs(from.x) > std::fabs(from.y) ? 0.0f : 1.0f;
            if (out > 0.0f) route.push_back({home.middle.x + (w.base.parking[k].x - home.middle.x) * 0.5f, home.middle.z - 6.5f});
            else route.push_back({w.base.parking[k].x, home.middle.z - 5.5f});
            for (const glm::vec2& p : w.roads[0].line) route.push_back(p);
            uint16_t load = 0;
            if (VehicleKind(k) == VehicleKind::Crane) {          // PRD-06: without a cargo truck the crane brings the molds
                y.clearance = 4.0f;
                rats::detail::vehicle_enter(&y.sim, 0, k);
                y.press(PressThrow);
                load = y.s().molds[0].prop;
                y.hook_up(load);
                y.boom_over(y.s().vehicles[k].pos + glm::vec3(0, 0, -7.0f));
                y.press(PressThrow);
                CHECK(!y.s().vehicles[k].working && y.s().vehicles[k].hoist.attached == load);
            } else rats::detail::vehicle_enter(&y.sim, 0, k);
            const glm::vec2 inward = glm::normalize(glm::vec2(w.yards[1].middle.x, w.yards[1].middle.z) - route.back());
            route.push_back(route.back() + inward * 4.0f);
            size_t next = 0;
            float worst = 0.0f;
            const float reach = VehicleKind(k) == VehicleKind::Digger ? 2.0f : 4.0f;
            for (int i = 0; i < 150 * 60 && next < route.size(); i++) {
                const Vehicle& v = y.s().vehicles[k];
                const glm::vec2 at(v.pos.x, v.pos.z), to = route[next] - at;
                if (glm::length(to) < reach) { next++; continue; }
                const glm::vec3 f = v.rot * glm::vec3(0, 0, -1);
                const float error = std::remainder(std::atan2(to.x, -to.y) - std::atan2(f.x, -f.z), glm::two_pi<float>());
                y.in[0].move_x = glm::clamp(error * 2.0f, -1.0f, 1.0f);
                y.in[0].move_y = glm::length(v.vel) > 4.5f ? 0.0f : 0.6f;
                if (std::max(std::fabs(at.x - home.middle.x), std::fabs(at.y - home.middle.z)) > home.half + 2.0f) worst = std::max(worst, road_distance(w.roads[0], at.x, at.y));
                y.run(1.0f / 60.0f);
            }
            const bool arrived = next == route.size() && worst < SITE_ROAD_HALF;
            if (!arrived) std::fprintf(stderr, "land %d, the %s: %d of %d points, %.1f m off the road\n", l, vehicle_name(VehicleKind(k)), int(next), int(route.size()), double(worst));
            CHECK(arrived);
            if (load) CHECK(y.s().vehicles[k].hoist.attached == load && glm::distance(find_prop(y.s(), load)->pos, y.s().vehicles[k].pos) < 14.0f);
        }
    }

    // WLD-08: the contracts written by hand come with a world of their own; the building stays the same.
    void test_contracts_by_hand_elsewhere() {
        for (int i = 0; i < int(contracts().size()); i++) {
            const Contract& plan = contracts()[size_t(i)];
            for (uint32_t seed = 1; seed < 6; seed++) {
                const int id = in_a_world(i, seed * 1000u);
                CHECK(contract_exists(id) && !is_generated(id) && by_hand(id) == i);
                const Contract& c = contract_at(id);
                CHECK(c.world && c.land == plan.land && c.slots.size() == plan.slots.size() && c.site == c.world->site);
                for (size_t k = 0; k < c.slots.size(); k++) CHECK(glm::distance(c.slots[k].pos - c.site, plan.slots[k].pos - plan.site) < 0.001f && c.slots[k].kind == plan.slots[k].kind);
                if (plan.site == yard::DACHA) CHECK(c.world->across);
                if (plan.category == Category::Holiday) CHECK(!c.world->away);
            }
        }
        // finished somewhere, counted where it belongs
        const int id = in_a_world(1, 5u);
        Yard y(id);
        build(y, 0, int(y.s().slots.size()), true);
        y.run(0.1f);
        CHECK(y.s().contract.done && y.s().ledger.stars[1] == 4 && y.s().ledger.orders == 0);
        // and the save comes back to the same place
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, save_write(y.sim, {"x", 1, 0.0}), &info) && again.state.contract.id == id && world_of(again.state).site == contract_of(y.s()).site);
        sim_destroy(&again);
    }

    // The same in the world: nothing starts inside something, the crew gets paid, the board changes, the site survives saving.
    void test_generated_contracts_are_built() {   // CON-09, SAV-01
        for (const uint32_t board : {3u, 4u}) for (int k = 0; k < 3; k++) for (int place = 0; place < tune::OFFERS; place++) {
            const int id = offer(board, Category(k), place);
            Yard y(id);
            const Contract& c = contract_at(id);
            CHECK(y.s().contract.id == id && &contract_of(y.s()) == &c);
            std::vector<glm::vec3> before;
            for (const Prop& p : y.s().props) before.push_back(p.pos);
            y.run(1.0f);
            for (size_t i = 0; i < before.size(); i++) CHECK(glm::distance(glm::vec2(y.s().props[i].pos.x, y.s().props[i].pos.z), glm::vec2(before[i].x, before[i].z)) < 0.12f);
            build(y, 0, int(c.slots.size()) - 1, true);
            if (place == 3) {
                Sim again;
                Playthrough info;
                CHECK(save_read(&again, save_write(y.sim, {"x", 1, 0.0}), &info));
                CHECK(again.state.contract.id == id && again.state.slots.size() == c.slots.size() && again.state.slots[0].mortared);
                sim_destroy(&again);
            }
            const uint32_t old = y.s().ledger.board;
            build(y, int(c.slots.size()) - 1, int(c.slots.size()), true);
            y.run(0.1f);
            CHECK(y.s().contract.done == c.lamps.empty());                // ELE-06
            light_up(y);
            CHECK(y.s().contract.done && standing(y) == int(c.slots.size()));
            CHECK(y.s().ledger.orders == 1 && y.s().ledger.bulbles == y.s().contract.pay && y.s().contract.pay > c.base_pay);
            CHECK(y.s().ledger.board != old);
            CHECK(sim_load(&y.sim, BUREAU));
            const std::vector<int> list = offers_in(y.s().ledger, c.category);
            CHECK(std::find(list.begin(), list.end(), id) == list.end() && y.s().desk.contract == list[0]);      // something new
        }
    }

    bool climb(Yard& y, const Slot& stairs, bool up);

    int largest_house() {                              // among the first boards
        int best = 0;
        for (uint32_t board = 1; board <= 40; board++)
            if (const int id = offer(board, Category::Gigantic, 3); !best || contract_at(id).slots.size() > contract_at(best).slots.size()) best = id;
        return best;
    }

    void test_a_gigantic_house() {   // CON-07, ASM-14, SAV-01: all of it on a real site
        const int id = largest_house();
        const Contract& c = contract_at(id);
        const int all = int(c.slots.size());
        CHECK(all > 800 && c.storeys >= 7);
        Yard y(id);
        build(y, 0, all - 1, true);
        // from the ground to the highest floor on the inside
        std::vector<const Slot*> flights;
        for (const Slot& a : c.slots) if (a.kind == Kind::PanelStairs && int(flights.size()) == a.storey) flights.push_back(&a);
        CHECK(int(flights.size()) == c.storeys - 1);
        const glm::vec3 foot = flights[0]->pos + yaw_quat(flights[0]->yaw) * glm::vec3(-0.6f, -STAIRS_MIDDLE, 0.86f);
        y.stand(foot, 0.0f);
        for (const Slot* flight : flights) CHECK(climb(y, *flight, true));
        CHECK(y.s().players[0].pos.y > c.site.y + float(c.storeys - 1) * STOREY);

        Sim again;
        Playthrough info;
        CHECK(save_read(&again, save_write(y.sim, {"x", 1, 0.0}), &info) && info.name == "x");
        CHECK(again.state.contract.id == id && again.state.slots.size() == c.slots.size());
        for (int i = 0; i < all - 1; i++) CHECK(again.state.slots[size_t(i)].prop && again.state.slots[size_t(i)].mortared);
        sim_destroy(&again);

        // hours go by, and the clock still counts every second
        y.s().contract.time = 50000.0f;
        y.run(5.0f);
        CHECK(std::fabs(y.s().contract.time - 50005.0f) < 0.3f);
        const int before = y.s().ledger.bulbles;
        build(y, all - 1, all, true);
        light_up(y);
        y.run(0.1f);
        CHECK(y.s().contract.done && y.s().ledger.bulbles > before + 100000);
        // CON-03: a day of work is not lost for ten minutes
        ContractState late;
        late.quality = 0.9f;
        late.time = c.deadline + 600.0f;
        score(c, &late);
        CHECK(late.stars == 2 && late.pay > c.base_pay / 2 && late.pay < c.base_pay * 14 / 10);
    }

    // --- electricity (ELE) ------------------------------------------------------------------------
    void test_a_lamp_from_crate_to_light() {   // ELE-01 .. ELE-06, by paw only
        Yard y(14);
        const Contract& c = contract_of(y.s());
        CHECK(c.lamps.size() == 1);
        const PowerPlace place = power_place(c);
        const int slab = c.lamps[0];
        build(y, 0, slab, true);
        CHECK(!lamp_open(y.s(), 0));
        build(y, slab, slab + 1, true);
        CHECK(lamp_open(y.s(), 0) && int(c.slots.size()) == slab + 1);
        y.run(0.2f);
        CHECK(!y.s().contract.done);                          // all walls, but dark

        face(y, place.crate);
        CHECK(find_interaction(y.s(), 0).act == Act::TakeLamp);
        y.press(PressUse);
        const Prop* lamp = find_prop(y.s(), y.s().players[0].held);
        CHECK(lamp && lamp->kind == Kind::Lamp);
        // on its own feet through the door in the south wall
        const glm::vec3 porch = c.site + glm::vec3(0, 0, 2.6f), room = c.site + glm::vec3(0, 0, 0.5f), corner = c.site + glm::vec3(-4.9f, 0, 2.9f);
        walk(y, corner);
        walk(y, porch);
        walk(y, room);
        y.look_at(lamp_spot(c, 0));
        y.run(0.6f);
        y.press(PressGrab);
        y.run(0.1f);
        CHECK(lamp_hung(y.s(), 0) && !y.first(Kind::Lamp) && !lamp_lit(y.s(), 0));

        walk(y, porch);
        walk(y, corner);
        face(y, place.drum);
        CHECK(find_interaction(y.s(), 0).act == Act::TakeCable);
        y.press(PressUse);
        const uint16_t plug = y.s().players[0].held;
        CHECK(plug && find_prop(y.s(), plug)->kind == Kind::Plug && y.s().power.cables.size() == 1);
        walk(y, corner);
        walk(y, porch);
        walk(y, room);
        CHECK(y.s().players[0].held == plug);
        const Cable& cable = y.s().power.cables[0];
        CHECK(cable.bends.size() >= 1 && cable_left(y.s(), cable) > tune::CABLE_LENGTH - 20.0f && cable_left(y.s(), cable) < tune::CABLE_LENGTH - 6.0f);     // round the door post
        // back out and in again: what was laid is picked up, nothing piles up
        const size_t bends = cable.bends.size();
        walk(y, porch);
        walk(y, room);
        CHECK(cable.bends.size() <= bends + 1);
        CHECK(find_interaction(y.s(), 0).act == Act::PlugIn);
        y.press(PressUse);
        CHECK(cable.to == 0 && cable.plug == 0 && y.s().players[0].held == 0 && !y.first(Kind::Plug));
        CHECK(joined(y.s(), MAINS, 0) && !lamp_lit(y.s(), 0) && !y.s().contract.done);

        walk(y, porch);
        walk(y, corner);
        face(y, place.post);
        CHECK(find_interaction(y.s(), 0).act == Act::MainSwitch);
        y.press(PressUse);
        CHECK(lamp_lit(y.s(), 0) && y.s().contract.done && y.s().players[0].knocked <= 0.0f);
    }

    void test_shocks_and_cables() {   // ELE-03 .. ELE-05
        Yard y(15, 2);
        const Contract& c = contract_of(y.s());
        const PowerPlace place = power_place(c);
        build(y, 0, int(c.slots.size()), false);
        Power& power = y.s().power;
        const auto take = [&]() {
            face(y, place.drum);
            y.press(PressUse);
            return y.s().players[0].held;
        };
        // from however close it was taken, it does not stay stuck in the drum or the crate
        for (const float away : {0.75f, 1.0f, 1.3f, 1.9f})
            for (const glm::vec3& at : {place.drum, place.crate}) {
                y.stand(at - glm::vec3(away, 0, 0), EAST);
                y.press(PressUse);
                const uint16_t id = y.s().players[0].held;
                CHECK(id != 0);
                const glm::vec3 side = at.z > place.post.z ? glm::vec3(-4.6f, 0, 3.4f) : glm::vec3(-4.6f, 0, -3.4f);
                walk(y, c.site + side);
                walk(y, c.site + side * glm::vec3(0, 0, 1));
                CHECK(y.s().players[0].held == id);
                y.press(PressGrab);
                sim_remove_prop(&y.sim, id);
                y.run(0.1f);
                CHECK(power.cables.empty());
            }
        // wound up again where it came from
        CHECK(take() && power.cables.size() == 1);
        CHECK(find_interaction(y.s(), 0).act == Act::WindUp);
        y.press(PressUse);
        CHECK(power.cables.empty() && !y.first(Kind::Plug) && y.s().players[0].held == 0);

        // a friend at the switch
        const uint16_t plug = take();
        face(y, place.post, 1);
        y.press(PressUse, 1);
        CHECK(power.on && y.s().players[0].knocked > 0.0f && y.s().players[0].held == 0 && y.s().players[0].dead <= 0.0f && y.s().players[1].knocked <= 0.0f);
        CHECK(power.cables.size() == 1 && find_prop(y.s(), plug));
        y.run(tune::KNOCK_TIME + 0.2f);
        CHECK(y.s().players[0].knocked <= 0.0f);              // lying there it hurts nobody
        y.look_at(find_prop(y.s(), plug)->pos);
        y.press(PressGrab);
        CHECK(y.s().players[0].knocked > 0.0f);               // picking it up does

        // but thrown at a lamp it is as good as any other
        hang_lamps(y);
        CHECK(lamps_lit(y.s()) == 0);
        sim_move_prop(&y.sim, plug, lamp_spot(c, 0) + glm::vec3(0.2f, 0.1f, 0));
        y.run(0.05f);
        CHECK(lamps_lit(y.s()) == 1 && lamp_lit(y.s(), 0) && power.cables[0].to == 0);
        y.press(PressUse, 1);
        CHECK(!power.on && lamps_lit(y.s()) == 0);

        // from lamp to lamp; the second one hangs on the first, whichever way the cable was pulled
        const auto chain = [&](int from, int to) {
            y.run(tune::KNOCK_TIME);
            y.stand(c.slots[size_t(c.lamps[size_t(from)])].pos * glm::vec3(1, 0, 1) + glm::vec3(0, lamp_spot(c, from).y - 1.8f, 0.4f), 0.0f);
            const Interaction it = find_interaction(y.s(), 0);
            CHECK(it.act == Act::TakeCable && it.index == from);
            y.press(PressUse);
            const uint16_t end = y.s().players[0].held;
            CHECK(end && !can_plug(y.s(), *cable_of(y.s(), end), from));
            y.press(PressGrab);
            sim_move_prop(&y.sim, end, lamp_spot(c, to));
            y.run(0.05f);
        };
        chain(1, 0);
        chain(1, 2);
        CHECK(joined(y.s(), MAINS, 1) && joined(y.s(), MAINS, 2) && !joined(y.s(), MAINS, 3));
        y.press(PressUse, 1);
        CHECK(lamps_lit(y.s()) == 3);

        // its ceiling comes down: lamp 1 falls, what hung on it goes dark, both cables have loose ends again
        const uint16_t panel = y.s().slots[size_t(c.lamps[1])].prop;
        for (SlotState& slot : y.s().slots) if (slot.prop == panel) slot = SlotState{};
        find_prop(y.s(), panel)->flags = 0;
        rats::detail::rebuild_body(&y.sim, *find_prop(y.s(), panel));
        sim_move_prop(&y.sim, panel, {-12, 1, 12});
        y.run(1.0f / 60.0f);
        CHECK(!lamp_hung(y.s(), 1) && y.first(Kind::Lamp) && lamps_lit(y.s()) == 1 && power.cables.size() == 3);
        int loose = 0;
        for (const Cable& k : power.cables) loose += k.to == LOOSE && find_prop(y.s(), k.plug);
        CHECK(loose == 2);
        // scrapped plugs take their cable along
        std::vector<uint16_t> ends;
        for (const Cable& k : power.cables) if (k.to == LOOSE) ends.push_back(k.plug);
        for (uint16_t id : ends) y.drop(id, base_of(y.s()).scrap + glm::vec3(0, 0.6f, 0));
        CHECK(power.cables.size() == 1 && lamps_lit(y.s()) == 1);

        // only so many loose ends at a time
        y.press(PressUse, 1);
        y.stand({-14, 0, 14}, 0.0f, 1);
        for (int i = 0; i < tune::LOOSE_CABLES; i++) {
            CHECK(take());
            y.press(PressGrab);
        }
        const uint16_t oldest = power.cables[1].plug;
        CHECK(take() && power.cables.size() == size_t(tune::LOOSE_CABLES) + 1 && !find_prop(y.s(), oldest));       // never stuck without one
    }

    void test_pins_and_canals() {   // ELE-09, ELE-10
        Yard y(14);
        const Contract& c = contract_of(y.s());
        build(y, 0, int(c.slots.size()), true);
        hang_lamps(y);
        y.s().ledger.board = 3;
        Power& power = y.s().power;
        const Player& me = y.s().players[0];
        uint16_t wall = 0;
        for (size_t i = 0; i < c.slots.size(); i++) if (c.slots[i].kind == Kind::PanelWall) wall = y.s().slots[i].prop;
        CHECK(wall != 0);
        if (!wall) return;
        const glm::vec3 mid = find_prop(y.s(), wall)->pos, axis = canal_axis(*find_prop(y.s(), wall));
        const glm::vec3 out = glm::dot(mid - c.site, axis) > 0.0f ? axis : -axis, along = glm::cross(out, glm::vec3(0, 1, 0));
        const glm::vec3 front = mid * glm::vec3(1, 0, 1) + glm::vec3(0, c.site.y, 0) + out * 1.4f, inside = front - out * 2.6f;
        const auto at = [&](glm::vec3 feet, glm::vec3 target) { y.stand(feet, 0.0f); y.look_at(target); y.run(0.3f); y.look_at(target); };

        // the drill waits by the crate
        const uint16_t drill = y.first(Kind::Drill);
        CHECK(drill && glm::distance(find_prop(y.s(), drill)->pos, drill_spot(c)) < 0.6f);
        sim_move_prop(&y.sim, drill, front + along * 0.8f + glm::vec3(0, 0.4f, 0));
        y.run(0.5f);
        y.stand(front, 0.0f);
        y.grab(drill);
        const glm::vec3 hole = mid + along * 0.4f + glm::vec3(0, 0.1f, 0);
        at(front, hole);
        CHECK(find_interaction(y.s(), 0).act == Act::Drill);
        y.in[0].buttons = BtnUse;
        y.run(tune::DRILL_SECONDS * 0.5f);
        CHECK(power.canals.empty() && (me.flags & PlayerUsing) && find_prop(y.s(), drill)->quality > 0.3f);
        y.in[0].buttons = 0;
        y.run(0.1f);
        CHECK(find_prop(y.s(), drill)->quality == 0.0f);      // let go: from the start
        y.in[0].buttons = BtnUse;
        y.run(tune::DRILL_SECONDS + 0.2f);
        y.in[0].buttons = 0;
        CHECK(power.canals.size() == 1 && power.canals[0].panel == wall);
        CHECK(find_interaction(y.s(), 0).act != Act::Drill);  // there is one already
        y.look_at(front + glm::vec3(0, -1, 0));
        CHECK(find_interaction(y.s(), 0).act != Act::Drill);  // not the ground
        y.press(PressGrab);
        sim_move_prop(&y.sim, drill, {-14, 1, 14});

        face(y, power_place(c).drum);
        y.press(PressUse);
        const uint16_t plug = me.held;
        CHECK(plug != 0);
        face(y, power_place(c).post);
        CHECK(find_interaction(y.s(), 0).act != Act::MainSwitch);     // would only hurt itself
        const Cable& cable = power.cables[0];
        // pinned where the rat looks, and it stays there wherever the rat goes
        const auto pins = [&] { return std::count_if(cable.bends.begin(), cable.bends.end(), [](const Bend& b) { return b.kind == BendKind::Pinned; }); };
        const glm::vec3 pin = mid - along * 0.5f + glm::vec3(0, 0.3f, 0);
        at(front, pin);
        y.press(PressThrow);
        CHECK(me.held == plug && pins() == 1 && cable.bends.back().kind == BendKind::Pinned && cable.bends.back().on == wall);
        const glm::vec3 pinned = cable.bends.back().pos;
        CHECK(glm::distance(pinned, pin) < 0.25f && glm::dot(cable.bends.back().normal, out) > 0.98f);
        walk(y, front + out * 1.5f + along * 1.5f);
        walk(y, front);
        CHECK(pins() == 1 && glm::distance(cable.bends.back().pos, pinned) < 1e-4f);
        // not into the air
        y.look_at(front + out * 5.0f + glm::vec3(0, 6, 0));
        y.press(PressThrow);
        CHECK(pins() == 1 && me.held == plug);
        // off again, and on again
        y.press(PressRotate);
        y.run(0.3f);
        CHECK(pins() == 0 && cable.bends.empty());            // nothing in the way: straight to the paw
        at(front, pin);
        y.press(PressThrow);
        CHECK(pins() == 1);

        // through the wall
        at(front, hole);
        CHECK(find_interaction(y.s(), 0).act == Act::Feed);
        y.press(PressUse);
        CHECK(me.held == 0 && cable.bends.size() == 3 && cable.bends[2].kind == BendKind::Canal && (find_prop(y.s(), plug)->flags & PropHung));
        CHECK(glm::dot(find_prop(y.s(), plug)->pos - mid, out) < 0.0f);
        y.run(1.0f);
        {
            const std::string text = save_write(y.sim, {"x", 1, 0.0});
            Sim again;
            Playthrough info;
            CHECK(save_read(&again, text, &info));
            const Power& p = again.state.power;
            CHECK(p.canals.size() == 1 && p.cables.size() == 1 && p.cables[0].bends.size() == 3 && p.cables[0].bends[0].kind == BendKind::Pinned && p.cables[0].bends[0].on == wall);
            CHECK(find_prop(again.state, plug) && (find_prop(again.state, plug)->flags & PropHung));
            CHECK(save_write(again, {"x", 1, 0.0}) == text);
            sim_destroy(&again);
            const auto with = [&](const std::string& line) { return std::string(text).insert(text.find("cable "), line); };
            for (const char* bad : {"canal 0 0 0 0\n", "canal 1 nan 0 0\n", "cable 0 1 0 0\nfixed 0 1 0 0 1 0\n"}) CHECK(!save_read(&again, with(bad), &info));
            CHECK(save_read(&again, with("canal 4242 0 0 0\n"), &info) && again.state.power.canals.size() == 1);
            sim_destroy(&again);
        }
        // taken on the other side and brought to the lamp
        y.stand(inside, 0.0f);
        y.grab(plug);
        CHECK(!(find_prop(y.s(), plug)->flags & PropHung) && cable.bends.size() == 3);
        at(c.site + glm::vec3(0, 0, 0.5f), lamp_spot(c, 0));
        CHECK(find_interaction(y.s(), 0).act == Act::PlugIn);
        y.press(PressUse);
        CHECK(cable.to == 0 && joined(y.s(), MAINS, 0));

        // pulled out again, and back through the wall
        CHECK(cable_at(y.s(), 0) == 0);
        y.press(PressRotate);
        const uint16_t end = me.held;
        CHECK(end && cable.to == LOOSE && cable.plug == end && power.cables.size() == 1);
        at(inside, hole);
        y.press(PressRotate);
        CHECK(me.held == 0 && cable.bends.size() == 1 && glm::dot(find_prop(y.s(), end)->pos - mid, out) > 0.0f);

        // the wall falls: canal and pin go with it, the plug drops
        for (SlotState& slot : y.s().slots) if (slot.prop == wall) slot = SlotState{};
        find_prop(y.s(), wall)->flags = 0;
        rats::detail::rebuild_body(&y.sim, *find_prop(y.s(), wall));
        sim_move_prop(&y.sim, wall, {-12, 1, 12});
        y.run(1.0f);
        CHECK(power.canals.size() == 1 && pins() == 0 && find_prop(y.s(), end) && !(find_prop(y.s(), end)->flags & PropHung));
    }

    // ELE-10: walls, ceilings; not through windows or the foundation. Every canal ends in the open on both sides.
    void test_where_canals_go() {
        Yard y(15);
        const Contract& c = contract_of(y.s());
        build(y, 0, int(c.slots.size()), true);
        const uint16_t drill = y.first(Kind::Drill);
        y.stand(find_prop(y.s(), drill)->pos * glm::vec3(1, 0, 1) - glm::vec3(1.0f, 0, 0), EAST);
        y.grab(drill);
        int solid = 0, open = 0, up = 0;
        Player& me = y.s().players[0];
        for (const Slot& slot : c.slots) {
            if (is_slab(slot.kind) && slot.storey == 0) {
                me.pos = slot.pos + glm::vec3(0.5f, -1.8f, 0.4f);
                me.pitch = 1.5f;
                Canal canal;
                up += aimed_canal(y.s(), 0, &canal);
            }
            if (is_slab(slot.kind)) continue;
            const glm::vec3 axis = yaw_quat(slot.yaw) * glm::vec3(0, 0, 1), side = yaw_quat(slot.yaw) * glm::vec3(1, 0, 0);
            for (int i = -9; i <= 9; i++) {
                me.pos = slot.pos + axis * 1.0f + side * (float(i) * 0.1f);
                me.pos.y += slot.pos.y - eye_of(me).y;
                me.yaw = slot.yaw;
                me.pitch = 0.0f;
                Canal canal;
                if (!aimed_canal(y.s(), 0, &canal)) { open++; continue; }
                solid++;
                const Prop& panel = *find_prop(y.s(), canal.panel);
                CHECK(glm::distance(canal_end(panel, canal, 0), canal_end(panel, canal, 1)) > tune::PANEL_T);
            }
        }
        CHECK(up > 0 && solid > 20 && open > 20);
    }

    void test_cable_has_an_end() {   // ELE-04
        Yard y(15);
        const PowerPlace place = power_place(contract_of(y.s()));
        const glm::vec3 socket = socket_at(y.s(), MAINS);
        face(y, place.drum);
        y.press(PressUse);
        const uint16_t plug = y.s().players[0].held;
        CHECK(plug != 0);
        // pins it to the ground in one corner, then runs away with it, right across the yard
        float farthest = 0.0f;
        for (const glm::vec3& to : {glm::vec3(-9.0f, 0, 16.0f), glm::vec3(-9.0f, 0, 2.0f), glm::vec3(20.5f, 0, -20.5f)}) {
            for (int i = 0; i < 700; i++) {
                const glm::vec3 d = to - y.s().players[0].pos;
                if (glm::length(glm::vec2(d.x, d.z)) < 0.3f) break;
                y.in[0].yaw = std::atan2(d.x, -d.z);
                y.in[0].move_y = 1.0f;
                y.run(1.0f / 60.0f);
                farthest = std::max(farthest, glm::distance(find_prop(y.s(), plug)->pos, socket));
            }
            if (to.z < 10.0f) continue;
            y.in[0].move_y = 0.0f;
            y.in[0].pitch = -1.2f;
            y.run(0.3f);
            y.press(PressThrow);
            y.in[0].pitch = 0.0f;
            CHECK(!y.s().power.cables[0].bends.empty() && y.s().power.cables[0].bends.back().kind == BendKind::Pinned);
        }
        y.in[0].move_y = 0.0f;
        CHECK(farthest > 15.0f && farthest < tune::CABLE_LENGTH + 1.0f);
        CHECK(y.s().players[0].held == 0);                    // torn from its paws
        y.run(2.0f);
        float used = 0.0f;
        const std::vector<glm::vec3> path = cable_path(y.s(), y.s().power.cables[0]);
        for (size_t i = 1; i < path.size(); i++) used += glm::distance(path[i - 1], path[i]);
        CHECK(used < tune::CABLE_LENGTH + 0.6f);
    }

    // ELE-01, ELE-07: switch, drum and crate stand on level ground with room for a rat in front, clear of everything else.
    void test_power_places() {
        std::vector<int> ids;
        for (int i = 0; i < int(contracts().size()); i++) ids.push_back(i);
        uint32_t board = 9;
        for (int n = 0; n < 60; n++, board = next_board(board))
            for (int k = 0; k < 4; k++) for (int place = 0; place < tune::OFFERS; place++) for (const Numbers which : {Numbers::Now, Numbers::Drawn, Numbers::Worlds}) if (k < 3 || which == Numbers::Now) ids.push_back(offered(which, board, k, place));
        for (int i = 0; i < int(contracts().size()); i++) for (uint32_t seed = 1; seed < 40; seed++) ids.push_back(in_a_world(i, seed * 1000u));
        int with = 0, without = 0;
        for (const int id : ids) {
            const Contract& c = contract_at(id);
            (c.lamps.empty() ? without : with)++;
            if (c.lamps.empty()) continue;
            const int before = g_failures;
            CHECK(c.lamps.size() <= size_t(tune::MAX_LAMPS));
            std::set<int> storeys;
            for (int slab : c.lamps) { CHECK(c.slots[size_t(slab)].kind == Kind::PanelSlab); storeys.insert(c.slots[size_t(slab)].storey); }
            CHECK(int(storeys.size()) == c.storeys && std::set<int>(c.lamps.begin(), c.lamps.end()).size() == c.lamps.size());
            const PowerPlace p = power_place(c);
            const World& w = world_at(id);
            const Base& b = w.base;
            CHECK(!is_generated(id) || (c.world ? !c.world->across : c.site != yard::DACHA));          // ELE-07
            for (const glm::vec3& at : {p.post, p.drum, p.crate}) {
                const glm::vec3 front = at - glm::vec3(1.0f, 0, 0);
                for (const glm::vec3& q : {at, front}) {
                    CHECK(std::fabs(ground_height(w, q.x, q.z) - c.site.y) < 0.05f);
                    const auto off = [&](glm::vec3 other) { return glm::length(glm::vec2(q.x - other.x, q.z - other.z)); };
                    for (int i = 0; i < c.molds; i++) CHECK(off(b.mold_home[i]) > 2.0f);
                    for (const glm::vec3& v : b.parking) CHECK(off(v) > 2.6f);
                    for (const glm::vec3& v : {b.cement, b.sand, b.gravel, b.rebar, b.tap, b.scrap, b.office, tub_spot(b)}) CHECK(off(v) > 1.9f);
                    for (const Heap& h : b.heaps) CHECK(off(h.pos) > 1.5f + h.scale);
                }
            }
            if (g_failures != before) { std::fprintf(stderr, "contract %d (%s, land %d)\n", id, c.name, int(c.land)); return; }
        }
        CHECK(with > 200 && without > 200);
    }

    // Houses with stairs inside: the longest cable it takes to join all lamps to the mains, laid through doors only.
    float longest_cable(const Contract& c, int id) {
        glm::vec3 low(1e9f), high(-1e9f);
        for (const Slot& a : c.slots) { low = glm::min(low, a.pos); high = glm::max(high, a.pos); }
        const int n = int(c.lamps.size());
        std::vector<Rooms> floors;
        for (int s = 0; s < c.storeys; s++) floors.emplace_back(c, s);
        std::vector<std::vector<float>> way(size_t(n + 1), std::vector<float>(size_t(n + 1), 1e9f));      // the last one is the mains
        const auto join = [&](int a, int b, float metres) { way[size_t(a)][size_t(b)] = way[size_t(b)][size_t(a)] = std::min(way[size_t(a)][size_t(b)], metres); };
        for (int i = 0; i < n; i++) {
            const Slot& slab = c.slots[size_t(c.lamps[size_t(i)])];
            const Rooms& floor = floors[size_t(slab.storey)];
            const std::vector<int> far = floor.far_from({floor.find(slab.pos)}), fronts = floor.fronts();
            for (int k = 0; k < n; k++) {
                const Slot& other = c.slots[size_t(c.lamps[size_t(k)])];
                if (k == i) continue;
                if (other.storey == slab.storey) join(i, k, float(far[size_t(floor.find(other.pos))]) * PANEL_PITCH + 1.0f);
                if (other.storey != slab.storey + 1) continue;
                const Rooms& above = floors[size_t(other.storey)];
                const std::vector<int> there = above.far_from({above.find(other.pos)}), ends = above.fronts();
                for (size_t f = 0; f < fronts.size(); f++) join(i, k, float(far[size_t(fronts[f])] + there[size_t(ends[f])] + 2) * PANEL_PITCH + 6.0f);
            }
            if (slab.storey) continue;
            const glm::vec3 drum = power_place(c).drum;
            for (size_t r = 0; r < floor.at.size(); r++) {                    // round the south-west corner to a front door
                const glm::vec3 out = floor.at[r] + glm::vec3(0, 0, PANEL_PITCH);
                if (far[r] < 0 || floor.find(out) >= 0 || !floor.door(floor.at[r] + glm::vec3(0, 0, PANEL_PITCH / 2))) continue;
                join(i, n, high.z + 0.3f - drum.z + out.x - drum.x + high.z - floor.at[r].z + float(far[r]) * PANEL_PITCH + 2.0f);
            }
        }
        // the shortest ones first, until everything hangs together
        std::vector<char> in(size_t(n + 1), 0);
        in[size_t(n)] = 1;
        float longest = 0.0f;
        for (int k = 0; k < n; k++) {
            float best = 1e9f;
            int next = 0;
            for (int a = 0; a <= n; a++) for (int b = 0; b < n; b++) if (in[size_t(a)] && !in[size_t(b)] && way[size_t(a)][size_t(b)] < best) { best = way[size_t(a)][size_t(b)]; next = b; }
            in[size_t(next)] = 1;
            longest = std::max(longest, best);
        }
        if (longest >= tune::CABLE_LENGTH) std::fprintf(stderr, "contract %d (%d lamps, %d storeys, %d panels) needs a cable of %.1f m\n", id, n, c.storeys, int(c.slots.size()), double(longest));
        return longest;
    }

    // ELE-04: the cable is long enough for every lamp: to the stairs and up for the lowest one of a floor, across for the rest.
    void test_cables_reach() {
        std::vector<int> ids = {5, 14, 15};
        uint32_t board = 5;
        for (int n = 0; n < 200; n++, board = next_board(board))
            for (int k = 0; k < (n % 8 ? 3 : 4); k++) for (int place = 0; place < tune::OFFERS; place++) for (const Numbers which : {Numbers::Now, Numbers::Drawn}) if (k < 3 || which == Numbers::Now) ids.push_back(offered(which, board, k, place));
        float longest = 0.0f, through = 0.0f;
        for (const int id : ids) {
            const Contract& c = contract_at(id);
            if (c.lamps.empty()) continue;
            if (has_stairs(c)) { through = std::max(through, longest_cable(c, id)); continue; }
            glm::vec3 low(1e9f), high(-1e9f);
            for (const Slot& a : c.slots) { low = glm::min(low, a.pos); high = glm::max(high, a.pos); }
            const float wide = high.x - low.x, deep = high.z - low.z;
            const auto across = [&](glm::vec3 a, glm::vec3 b) { return std::fabs(a.x - b.x) + std::fabs(a.z - b.z) + 2.0f; };      // along the walls
            for (int s = 0; s < c.storeys; s++) {
                float best = 1e9f;
                for (int i = 0; i < int(c.lamps.size()); i++) {
                    if (c.slots[size_t(c.lamps[size_t(i)])].storey != s) continue;
                    const glm::vec3 to = lamp_spot(c, i);
                    if (s == 0) best = std::min(best, across(power_place(c).drum, to) + deep + 2.0f);                              // round the building first
                    for (int k = 0; s > 0 && k < int(c.lamps.size()); k++) {
                        if (c.slots[size_t(c.lamps[size_t(k)])].storey != s - 1) continue;
                        const glm::vec3 stair = scaffold_modules(c)[0], from = lamp_spot(c, k);
                        best = std::min(best, across(from, stair) + 6.0f + across(stair, to));
                    }
                }
                longest = std::max(longest, best);
                CHECK(wide < 12.0f);
            }
        }
        if (longest >= tune::CABLE_LENGTH) std::fprintf(stderr, "a cable of %.1f m is needed\n", double(longest));
        CHECK(longest > 15.0f && longest < tune::CABLE_LENGTH);
        CHECK(through > 15.0f && through < tune::CABLE_LENGTH);
    }

    void test_climbing_the_scaffold() {   // ASM-09
        Yard y(12);
        const Contract& c = contract_of(y.s());
        const int last = int(c.slots.size()) - 1;
        build(y, 0, last, true);
        build(y, last, last + 1, false);                                  // unfinished, or everybody is sent home
        const std::vector<glm::vec3> modules = scaffold_modules(c);
        const auto walk_to = [&](glm::vec3 to) {
            for (int i = 0; i < 360; i++) {
                const glm::vec3 d = to - y.s().players[0].pos;
                if (glm::length(glm::vec2(d.x, d.z)) < 0.15f) break;
                y.in[0].yaw = std::atan2(d.x, -d.z);
                y.in[0].move_y = 0.8f;
                y.run(1.0f / 60.0f);
            }
            y.in[0].move_y = 0.0f;
            y.run(0.1f);
            const float feet = y.s().players[0].pos.y - tune::RAT_FEET;
            CHECK(std::fabs(feet - to.y) < 0.15f);
        };
        y.stand(modules[0] + glm::vec3(1.4f, 0, 0), 0.0f);
        for (size_t s = 0; s < modules.size(); s++) {
            const glm::vec3 m = modules[s];
            walk_to({m.x + 1.4f, s ? m.y : 0.0f, m.z + 0.3f});
            walk_to(m + glm::vec3(1.4f, 1.1f, 2.7f));
            walk_to(m + glm::vec3(0.46f, 1.1f, 2.7f));
            walk_to(m + glm::vec3(0.46f, 2.2f, 0.0f));
            // in through the door, and through the flat to the far end
            walk_to({c.site.x + PANEL_PITCH, m.y + 2.2f, c.site.z});
            walk_to({c.site.x - PANEL_PITCH, m.y + 2.2f, c.site.z});
            walk_to({c.site.x + PANEL_PITCH, m.y + 2.2f, c.site.z});
            walk_to(m + glm::vec3(0.46f, 2.2f, 0.0f));
        }
        CHECK(y.s().players[0].dead <= 0.0f);
    }

    // Walks a rat in a straight line; false if it does not get there. `floor`: how high its feet have to end up.
    bool walk_onto(Yard& y, glm::vec3 to, float tolerance = 0.12f) {
        for (int i = 0; i < 300; i++) {
            const glm::vec3 d = to - y.s().players[0].pos;
            if (glm::length(glm::vec2(d.x, d.z)) < 0.1f) break;
            y.in[0].yaw = std::atan2(d.x, -d.z);
            y.in[0].move_y = 0.8f;
            y.run(1.0f / 60.0f);
        }
        y.in[0].move_y = 0.0f;
        y.run(0.15f);
        const glm::vec3 d = to - (y.s().players[0].pos - glm::vec3(0, tune::RAT_FEET, 0));
        const bool there = glm::length(glm::vec2(d.x, d.z)) < 0.3f && std::fabs(d.y) < tolerance;
        if (!there) std::printf("  stuck at (%.2f %.2f %.2f) from the target\n", -d.x, -d.y, -d.z);
        return there;
    }

    // ASM-14: from the strip in front of the stairs of a slot up to the strip one storey higher; and back down.
    bool climb(Yard& y, const Slot& stairs, bool up) {
        const auto at = [&](float x, float height, float z) { return stairs.pos + yaw_quat(stairs.yaw) * glm::vec3(x, height - STAIRS_MIDDLE, z); };
        const glm::vec3 way[] = {at(-0.6f, 0, 0.86f), at(-0.6f, LANDING, -0.86f), at(0.6f, LANDING, -0.86f), at(0.6f, STOREY, 0.86f), at(-0.6f, STOREY, 0.86f)};
        for (int i = 0; i < 5; i++) if (!walk_onto(y, way[up ? i : 4 - i])) return false;
        return true;
    }

    void test_stairs() {   // ASM-14, PRD-06
        // the lever goes through all six kinds, the one of a wide mold through its four
        Kind k = Kind::PanelWall;
        std::set<int> seen;
        for (int i = 0; i < PART_KINDS; i++, k = next_cast(k)) { seen.insert(part_index(k)); CHECK(part_kind(part_index(k)) == k && !is_wide(k)); }
        CHECK(k == Kind::PanelWall && int(seen.size()) == PART_KINDS);
        for (int i = 0; i < PANEL_KINDS; i++) CHECK(is_wide(k = next_cast(i ? k : Kind::PanelSlab2)));
        CHECK(k == Kind::PanelSlab2 && widened(Kind::PanelStairs) == Kind::PanelStairs && narrow(Kind::PanelWell) == Kind::PanelWell);

        // the boxes they are pushed around as are the shape of the models
        for (const Kind kind : {Kind::PanelStairs, Kind::PanelWell}) {
            Yard y(16);
            const Contract& c = contract_of(y.s());
            for (int i = 0; i < int(c.slots.size()); i++) {
                if (c.slots[size_t(i)].kind != kind) continue;
                CHECK(sim_place_panel(&y.sim, spawn_panel(y, kind, {0, 3, 0}, 0), i));
                const Slot& slot = c.slots[size_t(i)];
                int off = 0;
                for (float x = -1.28f; x < 1.3f; x += 0.085f)
                    for (float z = -1.28f; z < 1.3f; z += 0.085f) {
                        const glm::vec3 from(x, 1.5f, z);
                        const float box = ray_boxes(prop_shape(kind), from, {0, -1, 0}, 2.4f);
                        physics::RayHit hit{};
                        const bool mesh = physics::world_raycast(&y.sim.world, slot.pos + yaw_quat(slot.yaw) * from, {0, -1, 0}, 2.4f, &hit);
                        off += mesh != (box >= 0.0f) || (mesh && std::fabs(hit.distance - box) > 0.06f);
                    }
                CHECK(off < 45);                                         // of 961: chamfered edges and lifting eyes
            }
        }

        // out of the mold: standing beside it, or on top of it if there is no room; either way it stays on its feet
        for (const bool room : {true, false}) {
            Yard y;
            Mold& m = y.s().molds[0];
            const glm::vec3 tray = find_prop(y.s(), m.prop)->pos;
            if (!room) spawn_panel(y, Kind::PanelSlab, tray + glm::vec3(3.2f, 0.15f, 0), 0.0f);
            m.type = Kind::PanelStairs;
            m.buckets = uint8_t(buckets_for(m));
            m.mix = m.cure = 1.0f;
            y.at_mold(0, MOLD_LEVER);
            y.press(PressUse);
            const uint16_t id = y.first(Kind::PanelStairs);
            CHECK(id && y.s().molds[0].type == Kind::PanelStairs && y.s().molds[0].buckets == 0);
            y.run(3.0f);
            const Prop& p = *find_prop(y.s(), id);
            CHECK((p.rot * glm::vec3(0, 1, 0)).y > 0.99f);
            CHECK(room == (p.pos.y < 1.2f) && room == (glm::length(glm::vec2(p.pos.x - tray.x, p.pos.z - tray.z)) > 2.0f));
        }

        // they only fit the right way round
        for (const Kind kind : {Kind::PanelStairs, Kind::PanelWell}) {
            Yard y(16);
            const Contract& c = contract_of(y.s());
            int at = 0;
            while (c.slots[size_t(at)].kind != kind) at++;
            const Slot& slot = c.slots[size_t(at)];
            if (kind == Kind::PanelWell) {
                for (int i = 0; i < at; i++) {
                    if (c.slots[size_t(i)].kind != Kind::PanelStairs) build(y, i, i + 1, true);
                }
                CHECK(!slot_open(c, y.s().slots, at));                      // the stairs have to be in first
                for (int i = 0; i < at; i++) if (c.slots[size_t(i)].kind == Kind::PanelStairs) build(y, i, i + 1, true);
                CHECK(slot_open(c, y.s().slots, at));
            }
            const uint16_t id = spawn_panel(y, kind, slot.pos + glm::vec3(0.1f, 0.1f, 0.1f), slot.yaw);
            Prop high = *find_prop(y.s(), id);                              // let go on top of the walls around it
            high.pos.y = slot.pos.y + 2.2f;
            CHECK((snap_slot(y.s(), high) == at) == (kind == Kind::PanelStairs));
            high.pos.y = slot.pos.y - 0.7f;
            CHECK(snap_slot(y.s(), high) == -1);
            for (int turn = 0; turn < 4; turn++) {
                Prop p = *find_prop(y.s(), id);
                p.rot = yaw_quat(slot.yaw + float(turn) * glm::half_pi<float>() + 0.1f);
                CHECK((snap_slot(y.s(), p) == at) == (turn == 0));
                p.rot = p.rot * glm::angleAxis(glm::pi<float>(), glm::vec3(0, 0, 1));          // upside down, the front still in front
                CHECK((snap_slot(y.s(), p) == at) == (turn == 0 && kind == Kind::PanelWell));
            }
        }

        // the whole house: every joint can be filled by a rat standing in it, and rats walk up and down inside
        Yard y(16);
        const Contract& c = contract_of(y.s());
        CHECK(has_stairs(c) && scaffold_modules(c).empty());
        const int last = int(c.slots.size()) - 1;
        build(y, 0, last, true);
        int stairs = 0, well = 0;
        for (int i = 0; i < last; i++) {
            if (c.slots[size_t(i)].kind == Kind::PanelStairs) stairs = i;
            if (c.slots[size_t(i)].kind == Kind::PanelWell) well = i;
        }
        const Slot& flight = c.slots[size_t(stairs)];
        const glm::vec3 door = c.site + glm::vec3(-PANEL_PITCH / 2, yard::FOUNDATION_TOP, PANEL_PITCH / 2);
        y.stand(door + glm::vec3(0, 0, 1.0f), 0.0f);
        CHECK(walk_onto(y, door + glm::vec3(0, 0, -PANEL_PITCH / 2)));
        CHECK(climb(y, flight, true));
        CHECK(walk_onto(y, door + glm::vec3(0, STOREY, -PANEL_PITCH / 2)));      // through the door upstairs
        CHECK(climb(y, flight, false));
        y.s().slots[size_t(stairs)] = {y.s().slots[size_t(stairs)].prop, false};
        y.stand(flight.pos + glm::vec3(-0.9f, -STAIRS_MIDDLE, 0.0f), EAST);
        const uint16_t trowel = y.first(Kind::Trowel);
        y.drop(trowel, eye_of(y.s().players[0]) + glm::vec3(0.6f, -0.2f, 0));
        y.grab(trowel);
        y.mortar(joint_points(y.s(), stairs)[0]);
        CHECK(y.s().slots[size_t(stairs)].joints == 1);
        const auto on = [&](float x, float z) { return flight.pos + yaw_quat(flight.yaw) * glm::vec3(x, LANDING - STAIRS_MIDDLE, z); };
        y.stand(on(0.0f, -0.8f), EAST);
        for (int i = 1; i < 3; i++) y.mortar(joint_points(y.s(), stairs)[size_t(i)]);
        CHECK(y.s().slots[size_t(stairs)].mortared);

        // without its stairs a stairwell comes down as well: new ones could not get in under it
        CHECK(slot_stands(c, y.s().slots, well));
        sim_remove_prop(&y.sim, y.s().slots[size_t(stairs)].prop);
        CHECK(!slot_stands(c, y.s().slots, well));
    }

    void test_crane_brings_the_stairs() {   // ASM-14, ASM-04, VEH-02
        Yard y(16);
        const Contract& c = contract_of(y.s());
        int stairs = 0;
        while (c.slots[size_t(stairs)].kind != Kind::PanelStairs) stairs++;
        build(y, 0, stairs, true);
        const Slot& slot = c.slots[size_t(stairs)];
        const uint16_t id = spawn_panel(y, Kind::PanelStairs, {2.5f, 1.05f, -7.0f}, 0.0f);
        y.run(1.0f);
        y.take_crane({7.0f, 0.1f, -8.0f}, EAST);
        y.hook_up(id);
        CHECK((find_prop(y.s(), id)->rot * glm::vec3(0, 1, 0)).y > 0.98f);
        for (int i = 0; i < 4 && glm::dot(glm::angleAxis(-float(mobile_crane(y.s()).hoist.turn) * glm::half_pi<float>(), glm::vec3(0, 1, 0)) * glm::vec3(0, 0, 1), yaw_quat(slot.yaw) * glm::vec3(0, 0, 1)) < 0.9f; i++) y.press(PressRotate);
        const bool quarter = mobile_crane(y.s()).hoist.turn & 1;
        const glm::vec3 hung = yaw_quat(slot.yaw) * lift_points(Kind::PanelStairs)[0];
        y.set_down(slot.pos + glm::vec3(hung.x, 2.1f, hung.z), quarter);      // let go above the walls: they slide down between them
        CHECK(y.s().slots[size_t(stairs)].prop == id);
        CHECK(standing(y) == stairs + 1);
    }

    void test_crane_reaches_the_fifth_floor() {   // VEH-02, ASM-04
        Yard y(11);
        const Contract& c = contract_of(y.s());
        const int roof = int(c.slots.size()) - 1;
        const int wall = roof - 2;                                       // the end wall with the door beside the scaffold
        CHECK(c.slots[size_t(wall)].kind == Kind::PanelDoor && c.slots[size_t(roof)].kind == Kind::PanelSlab);
        build(y, 0, wall, true);
        y.park(int(VehicleKind::Cargo), {15.0f, 0.1f, 15.5f}, EAST);      // it stands where the crane has to go
        const uint16_t door = spawn_panel(y, Kind::PanelDoor, {4.0f, 1.05f, 18.5f}, EAST);
        const uint16_t slab = spawn_panel(y, Kind::PanelSlab, {-4.5f, 0.15f, 12.0f}, 0.0f);
        y.take_crane({0.0f, 0.1f, 15.5f}, EAST);
        y.clearance = 12.8f;
        const auto lift_into = [&](uint16_t id, int slot, bool quarter) {
            y.hook_up(id);
            y.hook_height(14.2f);
            y.set_down(c.slots[size_t(slot)].pos, quarter);
            CHECK(y.s().slots[size_t(slot)].prop == id);
        };
        lift_into(door, wall, true);
        CHECK(sim_place_panel(&y.sim, spawn_panel(y, Kind::PanelSlab, c.slots[size_t(roof) - 1].pos, 0.0f), roof - 1));
        lift_into(slab, roof, false);
        CHECK((y.s().vehicles[0].rot * glm::vec3(0, 1, 0)).y > 0.97f);
        CHECK(standing(y) == int(c.slots.size()));
    }

    // ASM-07: a wall on the crane's hook runs into the shelter's back wall at a given speed.
    void swing_into(Yard& y, int slot, float speed, Kind kind = Kind::PanelWall) {
        const Slot& s = contract_of(y.s()).slots[size_t(slot)];
        const uint16_t load = spawn_panel(y, kind, s.pos + glm::vec3(0, 0.3f, -0.75f), 0.0f);
        Vehicle& crane = mobile_crane(y.s());
        y.park(0, {s.pos.x, 0.1f, s.pos.z - 6.0f}, glm::pi<float>());
        // the tip straight above the load: a slanting cable would pull it along and change its speed
        y.park(0, crane.pos + glm::vec3(0, 0, s.pos.z - 0.75f - boom_tip(crane).z), glm::pi<float>());
        sim_move_prop(&y.sim, load, s.pos + glm::vec3(0, 0.3f, -0.75f));
        crane.hoist.attached = load;
        find_prop(y.s(), load)->flags |= PropOnCrane;
        y.sim.vehicles[0].hoist.grip = lift_points(kind)[0];
        crane.hoist.rope = glm::distance(boom_tip(crane), find_prop(y.s(), load)->pos + y.sim.vehicles[0].hoist.grip);
        physics::body_set_velocity(&y.sim.world, y.sim.bodies[load].handle, {0, 0, speed});
        y.run(0.6f);
    }

    void test_crashes_break_the_building() {   // ASM-05, ASM-06, ASM-07
        const struct { float speed; bool mortar; bool falls; } cases[] = {
            {0.7f, false, false}, {2.2f, false, true}, {2.2f, true, false}, {4.8f, true, true}};
        for (const auto& k : cases) {
            Yard y;
            build(y, 0, 1, k.mortar);
            const uint16_t wall = y.s().slots[0].prop;
            const glm::vec3 at = find_prop(y.s(), wall)->pos;
            swing_into(y, 0, k.speed);
            CHECK((y.s().slots[0].prop == 0) == k.falls);
            y.run(2.5f);
            const Prop* p = find_prop(y.s(), wall);
            if (k.falls) {
                CHECK(!(p->flags & PropSlotted));                        // simulated again, and lying on its face
                CHECK(std::fabs((p->rot * glm::vec3(0, 1, 0)).y) < 0.5f || glm::distance(p->pos, at) > 0.8f);
                CHECK(y.s().slots[0].prop == 0 && !y.s().slots[0].mortared);
            } else {
                CHECK(p->flags & PropSlotted);
                CHECK(y.s().slots[0].mortared == k.mortar);
            }
        }

        // a loose wall under a roof is held by its weight, but not against anything
        for (const float speed : {1.2f, 3.4f}) {
            Yard y;
            build(y, 0, 4, false);
            swing_into(y, 0, speed);
            CHECK((y.s().slots[0].prop == 0) == (speed > 3.0f));
            CHECK(y.s().slots[3].prop != 0);                              // two walls still carry the roof
        }

        // setting a slab down at the full speed of the winch hurts nothing
        Yard gentle;
        build(gentle, 0, 3, false);
        const uint16_t slab = spawn_panel(gentle, Kind::PanelSlab, contract_of(gentle.s()).slots[3].pos + glm::vec3(0.8f, 0.6f, 0.7f), 0.3f);
        for (int i = 0; i < 40; i++) {
            physics::body_set_velocity(&gentle.sim.world, gentle.sim.bodies[slab].handle, {0, -tune::CRANE_LIFT_SPEED, 0});
            gentle.run(1.0f / 60.0f);
        }
        for (int i = 0; i < 3; i++) CHECK(gentle.s().slots[size_t(i)].prop != 0);
    }

    void test_collapse() {   // ASM-08: storeys come down with what carried them
        Yard y(10);
        const Contract& c = contract_of(y.s());
        const int all = int(c.slots.size());
        build(y, 0, all, true);
        y.run(1.0f);
        CHECK(standing(y) == all);
        for (int i = 0; i < all; i++) CHECK(slot_stands(c, y.s().slots, i));
        // one wall gone: the rest holds. Second wall of the same room: its slab and all above it go, not the neighbours
        sim_remove_prop(&y.sim, y.s().slots[0].prop);
        for (int i = 1; i < all; i++) CHECK(slot_stands(c, y.s().slots, i));
        sim_remove_prop(&y.sim, y.s().slots[2].prop);
        CHECK(!slot_stands(c, y.s().slots, 7) && slot_stands(c, y.s().slots, 8));

        // shot at from outside, a real chain of events; nothing explodes and nothing seats itself in mid-air
        Yard z(10);
        build(z, 0, all, false);
        for (const int hit : {0, 2}) {
            const float side = hit ? 1.0f : -1.0f;
            const uint16_t ram = sim_spawn_prop(&z.sim, Kind::PanelWall, c.slots[size_t(hit)].pos + glm::vec3(0, 0.3f, side * 2.4f));
            physics::body_set_velocity(&z.sim.world, z.sim.bodies[ram].handle, {0, 0.5f, -side * 9.0f});
            z.run(0.7f);
            sim_remove_prop(&z.sim, ram);
        }
        z.run(8.0f);
        CHECK(z.s().slots[0].prop == 0 && z.s().slots[7].prop == 0);
        CHECK(standing(z) < all - 8);
        for (int i = 0; i < all; i++) if (z.s().slots[size_t(i)].prop) CHECK(slot_stands(c, z.s().slots, i));
        for (const Prop& p : z.s().props) CHECK(glm::distance(p.pos, c.site) < 45.0f && p.pos.y > -1.0f);
        CHECK(!z.s().contract.done);

        // a fallen part lying in its own opening stays loose until somebody takes hold of it again
        Yard w;
        build(w, 0, 1, false);
        const uint16_t wall = w.s().slots[0].prop;
        swing_into(w, 0, 3.0f);
        CHECK(w.s().slots[0].prop == 0);
        const Slot& home = contract_of(w.s()).slots[0];
        sim_move_prop(&w.sim, wall, home.pos);
        physics::body_set_velocity(&w.sim.world, w.sim.bodies[wall].handle, glm::vec3(0));
        w.run(0.2f);
        CHECK(w.s().slots[0].prop == 0);
        CHECK(sim_place_panel(&w.sim, wall, 0) && w.s().slots[0].prop == wall);
    }

    void test_wide_parts() {   // ASM-10, PRD-14
        const int depot = 13;
        CHECK(contracts()[depot].slots.size() == 9);
        // cast one: twice the concrete, one lever
        Loadout load;
        load.wide = 1;
        Yard y(depot);
        sim_destroy(&y.sim);
        CHECK(sim_create(&y.sim, depot, load));
        sim_add_player(&y.sim, "tester");
        y.run(0.5f);
        CHECK(y.s().loadout.molds == contracts()[depot].molds - 1 && y.s().loadout.wide == 1);
        const int w = y.s().loadout.molds;
        CHECK(y.s().molds[w].type == Kind::PanelSlab2 && find_prop(y.s(), y.s().molds[w].prop)->kind == Kind::MoldWide);
        y.at_mold(w, MOLD_LEVER);
        y.press(PressUse);
        CHECK(y.s().molds[w].type == Kind::PanelWall2);                    // goes round among the wide ones
        const uint16_t bar = sim_spawn_prop(&y.sim, Kind::Rebar, y.mold_point(w, {0, 0.7f, 2.2f}));
        y.run(0.1f);
        CHECK(!find_prop(y.s(), bar) && y.s().molds[w].rebar);             // all of the long tray counts
        for (int i = 0; i < 2 * tune::BUCKETS_PER_PANEL; i++) {
            CHECK(y.s().molds[w].cure == 0.0f);
            const uint16_t b = y.bucket_with(Content::Empty);
            rats::detail::set_content(&y.sim, *find_prop(y.s(), b), Content::Concrete, 1.0f);
            y.drop(b, y.mold_point(w, {0, 0.7f, i % 2 ? 2.0f : -2.0f}));
            y.run(0.1f);
        }
        CHECK(y.s().molds[w].buckets == 2 * tune::BUCKETS_PER_PANEL);
        y.run(tune::CURE_SECONDS + 0.5f);
        y.at_mold(w, MOLD_LEVER);
        y.press(PressUse);
        const uint16_t wall = y.first(Kind::PanelWall2);
        CHECK(wall != 0);
        if (!wall) return;
        y.run(1.0f);
        CHECK((find_prop(y.s(), wall)->rot * glm::vec3(0, 1, 0)).y > 0.95f);   // stands beside the mold

        // it fits where two walls stand in a row, and nowhere else
        const Contract& c = contract_of(y.s());
        const auto between = [&](int a, int b) { return (c.slots[size_t(a)].pos + c.slots[size_t(b)].pos) * 0.5f; };
        Prop probe = *find_prop(y.s(), wall);
        probe.rot = yaw_quat(0.1f);
        probe.pos = between(0, 1) + glm::vec3(0.2f, 0.1f, 0.1f);
        CHECK((snap_slots(y.s(), probe) == std::array<int, 2>{0, 1}));
        probe.rot = yaw_quat(1.5708f);
        CHECK(snap_slot(y.s(), probe) == -1);
        probe.rot = yaw_quat(0.0f);
        probe.pos = between(2, 3);                                        // those are doors
        CHECK(snap_slot(y.s(), probe) == -1);
        probe.pos = c.slots[0].pos;                                       // half a step off
        CHECK(snap_slot(y.s(), probe) == -1);
        const uint16_t half = spawn_panel(y, Kind::PanelWall, {12, 1.1f, 12}, 0.0f);
        CHECK(sim_place_panel(&y.sim, half, 1));
        probe.pos = between(0, 1);
        CHECK(snap_slot(y.s(), probe) == -1 && !sim_place_panel(&y.sim, wall, 0));      // one of the two is taken
        sim_remove_prop(&y.sim, half);
        sim_move_prop(&y.sim, wall, between(0, 1) + glm::vec3(0, 0.05f, 0), yaw_quat(0.0f));
        y.run(0.5f);
        CHECK(y.s().slots[0].prop == wall && y.s().slots[1].prop == wall);
        CHECK(glm::distance(find_prop(y.s(), wall)->pos, between(0, 1)) < 0.01f);

        // it holds once both halves have their mortar
        const uint16_t trowel = y.first(Kind::Trowel);
        y.stand(between(0, 1) * glm::vec3(1, 0, 1) + glm::vec3(0, 0.2f, -1.3f), 3.1416f);
        sim_move_prop(&y.sim, trowel, eye_of(y.s().players[0]) + glm::vec3(0, -0.2f, 0.7f));
        y.grab(trowel);
        CHECK(joint_points(y.s(), 0).size() == 2 && joint_points(y.s(), 1).size() == 2);      // none where it goes on
        y.mortar_slot(0);
        CHECK(!y.s().slots[0].mortared && !y.s().slots[1].mortared);
        y.stand(c.slots[1].pos * glm::vec3(1, 0, 1) + glm::vec3(0, 0.2f, -1.6f), 3.1416f);
        y.mortar_slot(1);
        CHECK(y.s().slots[0].mortared && y.s().slots[1].mortared);

        // the rest of the building in wide parts, where it can be; then it is finished
        CHECK(sim_place_panel(&y.sim, spawn_panel(y, Kind::PanelDoor2, {12, 1.1f, 12}, 0.0f), 2));
        for (int i = 4; i < 7; i++) CHECK(sim_place_panel(&y.sim, spawn_panel(y, c.slots[size_t(i)].kind, c.slots[size_t(i)].pos, c.slots[size_t(i)].yaw), i));
        const uint16_t roof = spawn_panel(y, Kind::PanelSlab2, between(7, 8) + glm::vec3(0.1f, 0.15f, 0), 0.05f);
        y.run(1.0f);
        CHECK(y.s().slots[7].prop == roof && y.s().slots[8].prop == roof);
        CHECK(standing(y) == 9 && !y.s().contract.done);
        for (SlotState& slot : y.s().slots) slot.mortared = true;
        y.run(0.1f);
        CHECK(y.s().contract.done && y.s().contract.stars > 0);

        // knocked out, it leaves both slots; the roof stays as long as more than half of its walls do
        Yard z(depot);
        CHECK(sim_place_panel(&z.sim, spawn_panel(z, Kind::PanelWall2, {12, 1.1f, 12}, 0.0f), 0));
        for (int i = 2; i < 7; i++) CHECK(sim_place_panel(&z.sim, spawn_panel(z, c.slots[size_t(i)].kind, c.slots[size_t(i)].pos, c.slots[size_t(i)].yaw), i));
        CHECK(sim_place_panel(&z.sim, spawn_panel(z, Kind::PanelSlab2, between(7, 8), 0.0f), 7));
        CHECK(standing(z) == 9);
        swing_into(z, 0, 4.0f);
        z.run(1.0f);
        CHECK(z.s().slots[0].prop == 0 && z.s().slots[1].prop == 0);
        CHECK(z.s().slots[7].prop != 0 && z.s().slots[8].prop == z.s().slots[7].prop);
        for (int i : {4, 5, 6}) sim_remove_prop(&z.sim, z.s().slots[size_t(i)].prop);
        spawn_panel(z, Kind::PanelWall, c.slots[2].pos + glm::vec3(0, 0, 6), 0.0f);
        rats::detail::collapse(&z.sim);
        CHECK(z.s().slots[7].prop == 0 && z.s().slots[8].prop == 0);
    }

    void test_loadout() {   // LOAD-01 .. LOAD-04
        const Contract& medium = contracts()[2];
        Ledger book;
        Loadout l = usual_loadout(book, medium);
        CHECK(l.machine[0] == 1 && l.machine[1] == 0 && l.machine[2] == 0 && l.machine[3] == 0);
        CHECK(l.molds == medium.molds && l.wide == 0 && l.buckets == tune::BUCKETS && l.trowels == tune::TROWELS);
        const int crane = machine_of(VehicleKind::Crane, 1), big_crane = machine_of(VehicleKind::Crane, 2), digger = machine_of(VehicleKind::Digger, 1);
        CHECK(!toggle_machine(&l, book, digger) && l.machine[digger] == 0);            // not ours
        CHECK(toggle_machine(&l, book, crane) && l.machine[crane] == 0);
        CHECK(toggle_machine(&l, book, crane) && l.machine[crane] == 1);
        CHECK(!change_machine(&l, book, crane, 1) && l.machine[crane] == 1);           // there is no second one
        CHECK(!toggle_machine(&l, book, -1) && !toggle_machine(&l, book, int(machines().size())));
        CHECK(!change_loadout(&l, medium, LoadMachines, 1) && !change_loadout(&l, medium, LoadSign, 1));
        CHECK(!change_loadout(&l, medium, LoadMolds, 1));
        CHECK(change_loadout(&l, medium, LoadWide, 1) && l.wide == 1 && l.molds == medium.molds - 1);
        CHECK(!change_loadout(&l, medium, LoadWide, 1));
        for (int i = 0; i < 9; i++) for (int row : {LoadMolds, LoadBuckets, LoadTrowels}) change_loadout(&l, medium, row, -1);
        CHECK(l.molds == 1 && l.buckets == 1 && l.trowels == 1);
        book.owned = {0, 1, 0, 0, 1, 1, 1, 1};                            // the best of each kind comes along
        l = usual_loadout(book, medium);
        CHECK(machines_in(l) == 4 && l.machine[1] == 0);
        for (int k = 0; k < 4; k++) CHECK(l.machine[machine_of(VehicleKind(k), 2)] == 1);
        // LOAD-05: any number of any machine, as long as there is a place
        book.owned = {4, 3, 0, 0, 1};
        l = usual_loadout(book, medium);
        CHECK(machines_in(l) == 2 && l.machine[big_crane] == 1 && l.machine[1] == 1);
        for (int i = 0; i < 3; i++) CHECK(change_machine(&l, book, crane, 1) && l.machine[crane] == i + 1);
        CHECK(change_machine(&l, book, 1, 1) && machines_in(l) == tune::VEHICLES);
        CHECK(!change_machine(&l, book, crane, 1) && !change_machine(&l, book, 1, 1));               // full
        CHECK(toggle_machine(&l, book, crane) && l.machine[crane] == 0);                             // Use goes round
        CHECK(toggle_machine(&l, book, crane) && l.machine[crane] == 1);
        CHECK(change_machine(&l, book, crane, -1) && !change_machine(&l, book, crane, -1));
        Loadout heap;
        for (uint8_t& n : heap.machine) n = 200;
        clamp_loadout(&heap, medium);
        CHECK(machines_in(heap) == tune::VEHICLES);

        // only what was packed is there, and the site works without the rest
        Yard y;
        sim_destroy(&y.sim);
        const Loadout few{{0, 1, 0, 0}, 1, 1, 2, 1};
        CHECK(sim_create(&y.sim, 0, few));
        sim_add_player(&y.sim, "tester");
        y.run(1.0f);
        int count[int(Kind::Count)] = {};
        for (const Prop& p : y.s().props) count[int(p.kind)]++;
        CHECK(count[int(Kind::Mold)] == 1 && count[int(Kind::MoldWide)] == 1 && count[int(Kind::Bucket)] == 2 && count[int(Kind::Trowel)] == 1);
        CHECK(!y.s().vehicles[0].model && y.s().vehicles[1].model == 1 && !y.s().vehicles[2].model && !y.s().vehicles[3].model);
        y.stand(vehicle_eye(y.s(), 0) * glm::vec3(1, 0, 1) + base_of(y.s()).parking[0], 0.0f);
        CHECK(find_interaction(y.s(), 0).act != Act::Drive);
        make_panel(y, true, 0, false);
        y.drive(int(VehicleKind::Truck));
        y.in[0].move_y = 1.0f;
        y.run(1.0f);
        CHECK(glm::length(y.s().vehicles[1].vel) > 1.0f);

        // every land has room for the wide mold
        for (int id : {13, 8, 9}) {
            Loadout wide;
            wide.wide = 1;
            Sim sim;
            CHECK(sim_create(&sim, id, wide));
            std::vector<glm::vec3> before;
            for (const Prop& p : sim.state.props) before.push_back(p.pos);
            for (int i = 0; i < 120; i++) sim_step(&sim);
            for (size_t i = 0; i < before.size(); i++) CHECK(glm::distance(sim.state.props[i].pos * glm::vec3(1, 0, 1), before[i] * glm::vec3(1, 0, 1)) < 0.12f);
            sim_destroy(&sim);
        }
    }

    void test_motor_shop() {   // SHOP-01 .. SHOP-04
        CHECK(machines().size() == size_t(tune::MACHINES));
        for (int k = 0; k < tune::VEHICLE_KINDS; k++)
            for (uint8_t m : {1, 2}) CHECK((machine_of(VehicleKind(k), m) >= 0) == (m == 1 || VehicleKind(k) != VehicleKind::Titan));    // the largest has no larger one
        Yard y(BUREAU);
        CHECK(pool_of(y.s().ledger).size() == 1 && shop_list().size() == machines().size());
        y.stand({-1.1f, 0, 0}, WEST);
        y.press(PressUse);
        CHECK(y.s().desk.user == 0);
        const auto down = [&] {
            y.in[0].move_y = -1.0f;
            y.run(0.1f);
            y.in[0].move_y = 0.0f;
            y.run(0.1f);
        };
        down();
        down();
        y.press(PressUse);
        CHECK(y.s().desk.page == DeskPage::Shop);
        down();                                                           // cranes come first, this is the heavy one
        const int first = shop_list()[1], price = machines()[size_t(first)].price;
        CHECK(first == machine_of(VehicleKind::Crane, 2));
        y.s().ledger.bulbles = price - 1;
        y.press(PressUse);
        CHECK(!owns(y.s().ledger, first) && y.s().ledger.bulbles == price - 1);
        // the shop never runs out: as many as one can pay for
        y.s().ledger.bulbles = 3 * price + 5;
        for (int i = 0; i < 4; i++) y.press(PressUse);
        CHECK(owned_of(y.s().ledger, first) == 3 && y.s().ledger.bulbles == 5 && pool_of(y.s().ledger).size() == 2);
        CHECK(y.s().desk.row == 1 && shop_list().size() == machines().size());
        y.s().ledger.bulbles = 1000000;                                   // one more of everything
        const auto right = [&] {
            y.in[0].move_x = 1.0f;
            y.run(0.1f);
            y.in[0].move_x = 0.0f;
            y.run(0.1f);
        };
        std::set<int> seen;
        for (int shelf = 0; shelf < SHELVES; shelf++) {                   // down goes round on a shelf, right leads to the next one
            const int start = y.s().desk.row;
            do {
                const int here = shop_list()[y.s().desk.row];
                CHECK(shelf_of(here) == shelf && seen.insert(here).second);
                y.press(PressUse);
                down();
            } while (y.s().desk.row != start && seen.size() <= machines().size());
            right();
        }
        CHECK(seen.size() == machines().size() && shelf_of(shop_list()[y.s().desk.row]) == 0);
        CHECK(owned_of(y.s().ledger, first) == 4 && owned_of(y.s().ledger, 0) == 2 && pool_of(y.s().ledger).size() == machines().size() && y.s().ledger.bulbles >= 0);
        y.press(PressThrow);
        CHECK(y.s().desk.page == DeskPage::Home && y.s().desk.row == HomeShop);

        // machines have to be worked for: no small contract buys one, however well it is done
        int cheapest = machines()[0].price;
        for (const int m : shop_list()) cheapest = std::min(cheapest, machines()[size_t(m)].price);
        for (const int id : contracts_in(Category::Small)) CHECK(contracts()[size_t(id)].base_pay * 3 / 2 < cheapest);
        for (int k = 0; k < tune::VEHICLE_KINDS; k++) if (machine_of(VehicleKind(k), 2) >= 0) CHECK(machines()[size_t(machine_of(VehicleKind(k), 2))].price >= 2 * machines()[size_t(machine_of(VehicleKind(k), 1))].price);

        // the heavy ones are better at what they do
        Vehicle a, b;
        b.model = 2;
        CHECK(boom_max(b) > boom_max(a) && lift_speed(b) > lift_speed(a) && drum_capacity(b) > drum_capacity(a) && mix_speed(b) > mix_speed(a) && scoops_of(b) > scoops_of(a));
        float way[2] = {};
        for (int m = 0; m < 2; m++) {
            Yard z;
            sim_destroy(&z.sim);
            Loadout l;
            l.machine[machine_of(VehicleKind::Cargo, 1)] = 0;
            l.machine[machine_of(VehicleKind::Cargo, uint8_t(m + 1))] = 1;
            CHECK(sim_create(&z.sim, 0, l));
            sim_add_player(&z.sim, "tester");
            z.run(0.3f);
            z.park(int(VehicleKind::Cargo), {-20, 0.1f, 20.5f}, EAST);
            sim_teleport_player(&z.sim, 0, z.s().vehicles[3].pos + glm::vec3(0, 3, 0));
            rats::detail::vehicle_enter(&z.sim, 0, int(VehicleKind::Cargo));
            z.in[0].move_y = 1.0f;
            z.run(4.2f);
            way[m] = z.s().vehicles[3].pos.x + 20.0f;
        }
        CHECK(way[1] > way[0] * 1.1f);
    }

    // A yard in full swing: things in every state a save has to keep.
    void busy_site(Yard& y) {
        GameState& s = y.s();
        const Contract& c = contract_of(s);
        const uint16_t wall = spawn_panel(y, Kind::PanelWall2, {12, 1.1f, 12}, 0.0f);
        find_prop(s, wall)->quality = 0.8f;
        CHECK(sim_place_panel(&y.sim, wall, 0));
        s.slots[0].mortared = s.slots[1].mortared = true;
        CHECK(sim_place_panel(&y.sim, spawn_panel(y, c.slots[4].kind, c.slots[4].pos, c.slots[4].yaw), 4));
        spawn_panel(y, Kind::PanelDoor, {-3, 0.2f, 16}, 0.4f);
        s.molds[0].rebar = true;
        s.molds[0].buckets = 2;
        s.molds[0].mix = 0.75f;
        s.molds[0].tamp = 0.1f;
        s.molds[0].cure = 0.25f;
        const int wide = s.loadout.molds;
        s.molds[wide].type = Kind::PanelDoor2;
        s.molds[wide].buckets = 3;
        s.molds[wide].mix = 0.6f;
        rats::detail::set_content(&y.sim, *find_prop(s, y.first(Kind::Bucket)), Content::Concrete, 0.7f);
        Mixer& drum = truck(s).mixer;
        drum.count[IngCement] = 2;
        drum.count[IngSand] = 3;
        s.slots[4].joints = 2;
        s.tub.dollops = 5;
        s.tub.cement = s.tub.sand = s.tub.water = 1;
        s.tub.stirred = 0.4f;
        s.vehicles[int(VehicleKind::Digger)].loads = 5;
        s.vehicles[int(VehicleKind::Digger)].load = Kind::Gravel;
        y.park(int(VehicleKind::Cargo), {-14, 0.1f, 18}, 1.2f);
        s.vehicles[int(VehicleKind::Cargo)].beacon = true;
        s.ledger.bulbles = 4321;
        s.ledger.board = 77;
        s.ledger.orders = 5;
        s.ledger.owned = {3, 1, 0, 0, 1, 1, 1, 12};
        s.ledger.stars[2] = 3;
        s.contract.deaths = 2;
        y.run(1.0f);
    }

    void test_saved_cables() {   // SAV-01, SAV-02, ELE
        Yard y(15);
        const Contract& c = contract_of(y.s());
        y.s().ledger.board = 3;
        build(y, 0, int(c.slots.size()), false);
        hang_lamps(y);
        const glm::vec3 lies = power_place(c).drum + glm::vec3(-3, 0.1f, 2);
        const uint16_t plug = sim_spawn_prop(&y.sim, Kind::Plug, lies);
        y.s().power.cables = {{MAINS, 0, 0, {{{1, 1, 1}}, {{2, 1, 3}}}, {}}, {0, 2, 0, {}, {}}, {MAINS, LOOSE, plug, {}, lies}};
        y.s().power.on = true;
        y.run(0.5f);
        CHECK(lamps_lit(y.s()) == 2);
        const std::string text = save_write(y.sim, {"x", 1, 0.0});
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, text, &info));
        const Power& p = again.state.power;
        CHECK(p.on && p.hung == 15 && p.cables.size() == 3 && lamps_lit(again.state) == 2);
        CHECK(p.cables[0].bends.size() == 2 && glm::distance(p.cables[0].bends[1].pos, {2, 1, 3}) < 1e-4f && p.cables[2].plug == plug);
        CHECK(save_write(again, {"x", 1, 0.0}) == text);
        sim_destroy(&again);
        // nonsense is left out or refused, never loaded
        const auto with = [&](const std::string& line) { return std::string(text).insert(text.find("cable "), line); };
        CHECK(save_read(&again, with("cable 1 7 0 0\ncable 3 -2 4242 0\ncable 1 1 0 0\n"), &info) && again.state.power.cables.size() == 3);
        sim_destroy(&again);
        for (const char* bad : {"cable -2 0 0 0\n", "cable 0 1 0 99\n", "cable 0 1 0 1 nan 0 0\n", "cable 0 1 0 2 1 1 1\n", "power 1 70000\n"}) CHECK(!save_read(&again, with(bad), &info));
    }

    void test_saves() {   // SAV-01, SAV-02
        Yard y(13);
        sim_destroy(&y.sim);
        CHECK(sim_create(&y.sim, 13, Loadout{{0, 1, 0, 1, 1, 0, 1, 1}, 2, 1, 3, 2}));
        sim_add_player(&y.sim, "tester");
        y.run(0.5f);
        busy_site(y);
        // something on the hook
        Vehicle& crane = mobile_crane(y.s());
        const uint16_t load = sim_spawn_prop(&y.sim, Kind::PanelSlab, crane.hoist.hook - glm::vec3(0, 0.3f, 0));
        rats::detail::hoist_toggle(&y.sim, 0);
        CHECK(crane.hoist.attached == load);
        y.run(1.0f);

        const std::string text = save_write(y.sim, {"Olga's brigade", 1766900000, 754.0});
        SaveSummary top;
        CHECK(save_peek(text, &top));
        CHECK(top.info.name == "Olga's brigade" && top.info.saved == 1766900000 && top.info.played == 754.0);
        CHECK(top.level == 13 && top.placed == 3 && top.ledger.bulbles == 4321 && top.ledger.stars[2] == 3);

        Sim again;
        Playthrough info;
        CHECK(save_read(&again, text, &info));
        CHECK(info.name == "Olga's brigade");
        const GameState &a = y.s(), &b = again.state;
        const auto same = [&](float room) {
            CHECK(a.props.size() == b.props.size());
            for (const Prop& p : a.props) {
                const Prop* q = find_prop(b, p.id);
                CHECK(q != nullptr);
                if (!q) continue;
                CHECK(q->kind == p.kind && q->content == p.content && std::fabs(q->quality - p.quality) < 1e-4f && q->flags == p.flags);
                if (glm::distance(q->pos, p.pos) >= room) std::fprintf(stderr, "%s moved %.3f m\n", kind_name(p.kind), double(glm::distance(q->pos, p.pos)));
                CHECK(glm::distance(q->pos, p.pos) < room);
            }
        };
        same(0.001f);
        CHECK(b.slots[0].prop == a.slots[0].prop && b.slots[1].prop == a.slots[0].prop && b.slots[0].mortared && b.slots[1].mortared);
        CHECK(b.slots[4].prop == a.slots[4].prop && !b.slots[4].mortared && b.slots[2].prop == 0);
        for (int i = 0; i < tune::MOLDS; i++)
            CHECK(a.molds[i].prop == b.molds[i].prop && a.molds[i].type == b.molds[i].type && a.molds[i].rebar == b.molds[i].rebar && a.molds[i].buckets == b.molds[i].buckets
                  && std::fabs(a.molds[i].cure - b.molds[i].cure) < 1e-4f && std::fabs(a.molds[i].mix - b.molds[i].mix) < 1e-4f);
        for (int i = 0; i < tune::VEHICLE_KINDS; i++)
            CHECK(a.vehicles[i].model == b.vehicles[i].model && a.vehicles[i].kind == b.vehicles[i].kind && a.vehicles[i].beacon == b.vehicles[i].beacon && glm::distance(a.vehicles[i].pos, b.vehicles[i].pos) < 0.001f);
        CHECK(b.slots[4].joints == 2 && b.tub.prop == a.tub.prop && b.tub.dollops == 5 && b.tub.cement == 1 && b.tub.stirred == a.tub.stirred);
        CHECK(b.vehicles[4].model == 1 && b.vehicles[4].kind == VehicleKind::Cargo);
        CHECK(b.vehicles[1].mixer.count[IngSand] == 3 && b.vehicles[2].loads == 5 && b.vehicles[2].load == Kind::Gravel);
        CHECK(b.vehicles[0].hoist.attached == load && b.contract.deaths == 2 && std::fabs(b.contract.time - a.contract.time) < 0.01f);
        CHECK(b.ledger.owned == a.ledger.owned && b.ledger.bulbles == 4321 && b.ledger.board == 77 && b.ledger.orders == 5);
        CHECK(save_write(again, {"Olga's brigade", 1766900000, 754.0}) == text);          // nothing got lost on the way

        // what lay still goes on lying still, even a panel that only leans somewhere
        std::vector<uint16_t> resting;
        for (const Prop& p : a.props)
            if (!(p.flags & (PropSlotted | PropHung | PropOnCrane)) && !physics::body_awake(&y.sim.world, y.sim.bodies[p.id].handle)) resting.push_back(p.id);
        CHECK(!resting.empty());
        for (uint16_t id : resting) CHECK(!physics::body_awake(&again.world, again.bodies[id].handle));

        // both go on, and nothing jumps
        sim_add_player(&again, "tester");
        for (int i = 0; i < 120; i++) { sim_step(&y.sim); sim_step(&again); }
        same(0.1f);
        for (uint16_t id : resting) CHECK(glm::distance(find_prop(a, id)->pos, find_prop(b, id)->pos) < 0.005f);
        CHECK(b.molds[0].cure > 0.25f && b.vehicles[0].hoist.attached == load);
        CHECK(sim_spawn_prop(&again, Kind::Cement, {0, 3, 16}) == sim_spawn_prop(&y.sim, Kind::Cement, {0, 3, 16}));
        sim_destroy(&again);

        // resting is not frozen: a push wakes it
        CHECK(save_read(&again, text, &info));
        const uint16_t sleeper = resting.front();
        physics::body_add_impulse_at(&again.world, again.bodies[sleeper].handle, glm::vec3(0, 400.0f, 0), find_prop(again.state, sleeper)->pos);
        const float height = find_prop(again.state, sleeper)->pos.y;
        for (int i = 0; i < 10; i++) sim_step(&again);
        CHECK(find_prop(again.state, sleeper)->pos.y > height + 0.05f);
        sim_destroy(&again);
        // a save from before there was such a line still loads
        const size_t from = text.find("resting"), to = text.find("drum ");
        CHECK(from < to && to != std::string::npos);
        CHECK(save_read(&again, std::string(text).erase(from, to - from), &info));
        sim_destroy(&again);

        // and so does one from before there was a mortar tub
        const size_t tub = text.find("\ntub ") + 1;
        std::string old = std::string(text).erase(tub, text.find('\n', tub) + 1 - tub);
        const size_t thing = old.rfind('\n', old.find(" mortar_tub ")) + 1;
        CHECK(save_read(&again, old.erase(thing, old.find('\n', thing) + 1 - thing), &info));
        CHECK(find_prop(again.state, again.state.tub.prop) && again.state.tub.dollops == tune::TUB_DOLLOPS);
        sim_destroy(&again);

        // in the bureau there is only the ledger
        Yard office(BUREAU);
        office.s().ledger = a.ledger;
        const std::string small = save_write(office.sim, {"x", 1, 2.0});
        CHECK(save_read(&again, small, &info) && again.state.bureau && again.state.ledger.bulbles == 4321);
        sim_destroy(&again);
    }

    // A save of version 1: one of each machine at most, no small mixer, vehicles known by their kind.
    void test_old_saves() {   // SAV-02
        Yard y(13);
        sim_destroy(&y.sim);
        CHECK(sim_create(&y.sim, 13, Loadout{{0, 1, 0, 0, 1, 0, 1}, 2, 1, 3, 2}));
        sim_add_player(&y.sim, "tester");
        y.run(0.5f);
        y.s().ledger.board = 9;
        y.s().vehicles[1].mixer.count[IngSand] = 3;
        y.s().vehicles[2].loads = 5;
        const uint16_t load = sim_spawn_prop(&y.sim, Kind::PanelSlab, y.s().vehicles[0].hoist.hook - glm::vec3(0, 0.3f, 0));
        rats::detail::hoist_toggle(&y.sim, 0);
        y.run(0.5f);
        std::istringstream now(save_write(y.sim, {"old", 1, 0.0}));
        std::string old, row;
        while (std::getline(now, row)) {
            const auto starts = [&](const char* with) { return row.rfind(with, 0) == 0; };
            if (starts("SovietRats")) row = "SovietRats 1";
            if (starts("owned")) row = "owned 83";                       // 0b01010011
            if (starts("loadout")) row = "loadout 2 1 2 0 2 1 3 2";
            if (starts("machines") || starts("mixer") || row.find(" mixer ") != std::string::npos) continue;
            for (const char* word : {"drum ", "scoop ", "hoist "}) if (starts(word)) row.erase(std::strlen(word), 2);      // no place
            old += row + "\n";
        }
        Sim again;
        Playthrough info;
        CHECK(save_read(&again, old, &info));
        const GameState& b = again.state;
        CHECK(b.ledger.owned == (std::array<uint16_t, tune::MACHINES>{1, 1, 0, 0, 1, 0, 1}));
        for (int i = 0; i < tune::VEHICLES; i++) CHECK(b.vehicles[i].model == y.s().vehicles[i].model && (!b.vehicles[i].model || (b.vehicles[i].kind == VehicleKind(i) && glm::distance(b.vehicles[i].pos, y.s().vehicles[i].pos) < 0.001f)));
        CHECK(b.vehicles[1].mixer.count[IngSand] == 3 && b.vehicles[2].loads == 5 && b.vehicles[0].hoist.attached == load);
        int mixers = 0;
        for (const Prop& p : b.props) mixers += p.kind == Kind::Mixer;
        CHECK(mixers == 1 && find_prop(b, b.mixer.prop) && b.mixer.drum.count[IngSand] == 0);
        sim_destroy(&again);
        // a bureau so old that it never wrote down its machines
        CHECK(save_read(&again, "SovietRats 1\nname x\nlevel -1\nbulbles 5\nend\n", &info));
        CHECK(owned_of(again.state.ledger, 0) == 1 && owned_of(again.state.ledger, 1) == 1 && pool_of(again.state.ledger).size() == 2);
        sim_destroy(&again);
    }

    void test_damaged_saves() {   // SAV-02: refused or repaired, never a crash
        Yard y(13);
        sim_destroy(&y.sim);
        CHECK(sim_create(&y.sim, 13, Loadout{{0, 1, 0, 1, 1, 0, 1, 1}, 2, 1, 3, 2}));
        sim_add_player(&y.sim, "tester");
        y.run(0.3f);
        busy_site(y);
        const std::string text = save_write(y.sim, {"x", 1, 2.0});
        Sim sim;
        Playthrough info;
        SaveSummary top;
        CHECK(!save_read(&sim, "", &info) && !save_peek("SovietRats 99\nend\n", &top) && !save_peek("hello", &top));
        for (size_t cut : {text.size() - 5, text.size() / 2, size_t(20)}) CHECK(!save_peek(text.substr(0, cut), &top));
        CHECK(save_peek("SovietRats 1\nname a\nnew_thing 1 2 3\nend\n", &top));            // from a later version
        const auto with = [&](const std::string& from, const std::string& to) {
            std::string t = text;
            const size_t at = t.find(from);
            CHECK(at != std::string::npos);
            return t.replace(at, from.size(), to);
        };
        CHECK(!save_peek(with("bulbles 4321", "bulbles nan"), &top));
        CHECK(!save_peek(with("level 13", "level 99"), &top));
        CHECK(!save_read(&sim, with("mold 0 ", "mold 1 "), &info) && !sim.world.impl);
        // random damage: whatever is still accepted must run
        uint32_t seed = 12345;
        const auto dice = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
        int accepted = 0;
        for (int round = 0; round < 60; round++) {
            std::string t = text;
            for (int i = 0; i < 3; i++) t[dice(uint32_t(t.size()))] = "0123456789.- "[dice(13)];
            if (!save_read(&sim, t, &info)) { CHECK(!sim.world.impl); continue; }
            accepted++;
            sim_add_player(&sim, "tester");
            for (int i = 0; i < 5; i++) sim_step(&sim);
            sim_destroy(&sim);
        }
        CHECK(accepted > 0);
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
        // the slow ones first, so that every part gets one of them
        T(test_worlds_are_driven), T(test_smoking_too_much), T(test_vehicles_wait_at_the_container), T(test_worlds), T(test_generated_contracts), T(test_full_contract_with_the_crane), T(test_full_fleets), T(test_power_places),
        T(test_a_gigantic_house), T(test_molding), T(test_deaths), T(test_driving), T(test_crane),
        T(test_mixing), T(test_small_mixer), T(test_where_the_mixer_waits), T(test_digger_and_truck), T(test_mobile_crane), T(test_boom_clears_the_cab), T(test_ultra_heavy_crane), T(test_contracts_and_scoring),
        T(test_crane_drags_what_it_hooks_at_one_side), T(test_walk_and_jump), T(test_respawn), T(test_grab_carry_throw),
        T(test_things_hang_from_where_they_are_held), T(test_panel_needs_two), T(test_dispenser_and_scrap), T(test_debris_container), T(test_tool_rack), T(test_cigarettes), T(test_everything_waits_on_the_lot), T(test_site_fence),
        T(test_snap_and_order), T(test_mortar_and_loose_panels), T(test_mortar_tub), T(test_mortar_in_the_face), T(test_joints), T(test_a_lamp_from_crate_to_light), T(test_shocks_and_cables), T(test_pins_and_canals), T(test_where_canals_go), T(test_cable_has_an_end), T(test_cables_reach), T(test_saved_cables), T(test_knockdown), T(test_players_come_and_go),
        T(test_wide_parts), T(test_loadout), T(test_motor_shop), T(test_saves), T(test_old_saves), T(test_damaged_saves), T(test_two_of_a_kind),
        T(test_terrain), T(test_run_over), T(test_seats), T(test_bridge), T(test_site_road), T(test_beacons), T(test_horns), T(test_mold_on_the_truck), T(test_mobile_molds),
        T(test_loading_the_truck_by_paw), T(test_hitboxes_match_the_models),
        T(test_bureau), T(test_back_to_the_bureau), T(test_leaving_the_computer), T(test_categories_and_lands), T(test_climbing_the_scaffold), T(test_stairs), T(test_crane_brings_the_stairs), T(test_old_generated_contracts), T(test_generated_contracts_before_019), T(test_pinned_worlds), T(test_city_and_bog), T(test_contracts_by_hand_elsewhere), T(test_generated_contracts_are_built),
        T(test_crane_reaches_the_fifth_floor), T(test_crashes_break_the_building), T(test_collapse)};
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
