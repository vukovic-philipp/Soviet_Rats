// Cables and vehicles (ASM-04, VEH). Every mobile crane has a cable of its own.
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "sim_internal.hpp"

namespace rats::detail {
    using namespace tune;

    namespace {
        float approach(float v, float input, float speed, float lo, float hi) {
            return glm::clamp(v + glm::clamp(input, -1.0f, 1.0f) * speed * DT, lo, hi);
        }
        float held(const PlayerInput& in, Buttons plus, Buttons minus) {
            return ((in.buttons & plus) ? 1.0f : 0.0f) - ((in.buttons & minus) ? 1.0f : 0.0f);
        }
    }

    // --- cables -----------------------------------------------------------------------------------
    void hoist_detach(Sim* sim, int crane) {
        Hoist& h = sim->state.vehicles[crane].hoist;
        Prop* prop = find_prop(sim->state, h.attached);
        h.attached = 0;
        sim->vehicles[crane].hoist.hook_vel = glm::vec3(0.0f);
        if (!prop) return;
        prop->flags &= uint8_t(~PropOnCrane);
        emit(sim, Sound::Click, prop->pos);
        try_snap(sim, *prop);
    }

    void hoist_toggle(Sim* sim, int crane) {
        Hoist& h = sim->state.vehicles[crane].hoist;
        if (h.attached) { hoist_detach(sim, crane); return; }
        Prop* best = nullptr;
        glm::vec3 point(0.0f);
        float best_d = CRANE_GRAB_RADIUS;
        for (Prop& prop : sim->state.props) {
            if ((prop.flags & (PropSlotted | PropOnCrane)) || is_tool(prop.kind) || glm::distance(prop.pos, h.hook) > 5.0f) continue;
            float bias = -0.3f;      // the middle one is what operators usually mean
            for (const glm::vec3& local : lift_points(prop.kind)) {
                const float d = glm::distance(prop.pos + prop.rot * local, h.hook) + bias;
                bias = 0.0f;
                if (d < best_d) { best_d = d; best = &prop; point = local; }
            }
        }
        if (!best) { emit(sim, Sound::Buzzer, h.hook); return; }
        h.attached = best->id;
        best->flags |= PropOnCrane;
        sim->vehicles[crane].hoist.grip = point;
        h.rope = glm::clamp(glm::distance(h.tip, best->pos + best->rot * point), ROPE_MIN, rope_max(sim->state.vehicles[crane]));
        const glm::vec3 side = best->rot * glm::vec3(1, 0, 0);
        h.turn = uint8_t(int(std::lround(std::atan2(side.z, side.x) / glm::half_pi<float>())) & 3);
        emit(sim, Sound::Clunk, h.hook);
    }

    void hoist_before_step(Sim* sim, int crane) {
        Hoist& h = sim->state.vehicles[crane].hoist;
        HoistRuntime& rt = sim->vehicles[crane].hoist;
        h.tip = boom_tip(sim->state.vehicles[crane]);

        Prop* load = find_prop(sim->state, h.attached);
        if (!load) {
            h.attached = 0;
            // the empty hook: a weight on a string
            rt.hook_vel += glm::vec3(0, -9.81f * DT, 0);
            rt.hook_vel *= 1.0f - 1.2f * DT;
            h.hook += rt.hook_vel * DT;
            const glm::vec3 d = h.hook - h.tip;
            const float dist = glm::length(d);
            if (dist > h.rope) {
                const glm::vec3 fixed = h.tip + d * (h.rope / dist);
                rt.hook_vel += (fixed - h.hook) / DT;
                h.hook = fixed;
                rt.hook_vel = clamp_length(rt.hook_vel, 12.0f);
            }
            const float floor = ground_at(sim, h.hook.x, h.hook.z) + 0.15f;
            if (h.hook.y < floor) { h.hook.y = floor; rt.hook_vel *= 0.8f; }
            return;
        }
        const uint32_t body = sim->bodies[load->id].handle;
        if (glm::distance(load->pos + load->rot * rt.grip, h.tip) > h.rope + 3.0f) { hoist_detach(sim, crane); return; }

        // air drag calms the swing; a tag line turns whatever hangs level to the wanted quarter turn
        glm::vec3 v, w;
        physics::body_get_velocity(&sim->world, body, &v, &w);
        const float calm = 1.0f - 0.5f * DT;
        physics::body_set_velocity(&sim->world, body, {v.x * calm, v.y, v.z * calm});
        w *= 1.0f - 1.5f * DT;
        const glm::vec3 side = load->rot * glm::vec3(1, 0, 0);
        const bool guided = load->flags & PropHeld;      // rats steer it by paw
        if (std::fabs(side.y) < 0.5f && !guided) {
            const float same = has_front(load->kind) ? glm::two_pi<float>() : glm::pi<float>();    // the others fit a slot either way round
            float error = float(h.turn) * glm::half_pi<float>() - std::atan2(side.z, side.x);
            error -= same * std::round(error / same);
            const float wanted = glm::clamp(-error * 1.5f, -0.9f, 0.9f);
            w.y += glm::clamp(wanted - w.y, -2.0f * DT, 2.0f * DT);
        }
        physics::body_set_angular_velocity(&sim->world, body, w);
    }

    void hoist_after_step(Sim* sim, int crane) {
        Hoist& h = sim->state.vehicles[crane].hoist;
        HoistRuntime& rt = sim->vehicles[crane].hoist;
        rt.last_tip = h.tip;
        if (const Prop* load = find_prop(sim->state, h.attached)) h.hook = load->pos + load->rot * rt.grip;
    }

    int crane_holding(const Sim* sim, uint16_t prop) {
        for (int k = 0; k < VEHICLES; k++) if (const Vehicle& v = sim->state.vehicles[k]; prop && v.model && v.hoist.attached == prop) return k;
        return -1;
    }

    // An empty hook hanging straight down.
    void hoist_rest(Sim* sim, int crane) {
        Vehicle& v = sim->state.vehicles[crane];
        HoistRuntime& rt = sim->vehicles[crane].hoist;
        v.hoist.tip = rt.last_tip = boom_tip(v);
        v.hoist.hook = v.hoist.tip - glm::vec3(0, v.hoist.rope, 0);
        rt.hook_vel = glm::vec3(0.0f);
    }

    // --- vehicles ---------------------------------------------------------------------------------
    void vehicles_create(Sim* sim) {
        const Base& base = base_of(sim->state);
        const std::array<int, VEHICLES> row = line_up(sim->state.loadout);
        for (int i = 0; i < VEHICLES; i++) {
            Vehicle& v = sim->state.vehicles[i];
            VehicleRuntime& rt = sim->vehicles[i];
            rt = VehicleRuntime{};
            v = Vehicle{};
            if (row[size_t(i)] < 0) continue;             // nothing stands here
            v.model = machines()[size_t(row[size_t(i)])].model;
            v.kind = machines()[size_t(row[size_t(i)])].kind;
            v.pos = parking_spot(base, i, v.kind) + glm::vec3(0, 0.1f, 0);
            v.rot = yaw_quat(base.parking_yaw[i]);
            rest_arm(v);
            const std::vector<physics::BoxPart> parts = vehicle_shape(v.kind);
            const std::vector<physics::WheelDesc> wheels = vehicle_wheels(v.kind);
            const bool digger = v.kind == VehicleKind::Digger;
            physics::VehicleDesc d;
            d.chassis.parts = parts.data();
            d.chassis.part_count = uint32_t(parts.size());
            d.chassis.pos = v.pos;
            d.chassis.rot = v.rot;
            const bool titan = v.kind == VehicleKind::Titan;
            d.chassis.mass = titan ? TITAN_MASS : v.kind == VehicleKind::Crane ? 3200.0f : digger ? 1800.0f : v.kind == VehicleKind::Cargo ? 3000.0f : 2400.0f;
            d.chassis.friction = 0.5f;
            d.chassis.com_offset = {0.0f, titan ? -0.95f : v.kind == VehicleKind::Crane ? -0.75f : -0.55f, 0.0f};   // the crane's house is tall but its weight is not
            d.wheels = wheels.data();
            d.wheel_count = uint32_t(wheels.size());
            d.torque = titan ? 9000.0f : (digger ? 350.0f : 650.0f) * (top_speed(v) > (digger ? DIGGER_SPEED : DRIVE_SPEED) ? 1.15f : 1.0f);
            if (titan) { d.brake = 8000.0f; d.max_steer = 0.8f; }      // long, but it gets round the same bends
            d.tracked = digger;
            physics::vehicle_create(&sim->world, &rt.body, d);
            if (digger) {
                physics::MeshBodyDesc s;
                s.mesh = model_mesh("digger_bucket");
                s.pos = bucket_at(v);
                s.rot = v.rot * yaw_quat(v.swing);
                s.type = physics::Kinematic;
                rt.scoop = physics::body_create_mesh(&sim->world, s);
            }
            if (is_crane(v.kind)) hoist_rest(sim, i);
        }
    }

    void vehicles_destroy(Sim* sim) {
        for (VehicleRuntime& rt : sim->vehicles) {
            if (rt.body.impl) physics::vehicle_destroy(&sim->world, &rt.body);
            if (rt.scoop != physics::INVALID_BODY) physics::body_destroy(&sim->world, rt.scoop);
            rt.scoop = physics::INVALID_BODY;
        }
    }

    void vehicle_enter(Sim* sim, int player, int vehicle) {
        Vehicle& v = sim->state.vehicles[vehicle];
        if (v.driver != NOBODY || !v.model) return;
        v.driver = uint8_t(player);
        v.working = false;
        sim->state.players[player].vehicle = uint8_t(vehicle);
        sim->state.players[player].vel = glm::vec3(0.0f);
        emit(sim, Sound::Engine, v.pos);
    }

    void vehicle_leave(Sim* sim, int player) {
        Player& p = sim->state.players[player];
        const int k = p.vehicle;
        if (k >= VEHICLES) return;
        p.vehicle = NOBODY;
        Vehicle& v = sim->state.vehicles[k];
        v.driver = NOBODY;
        VehicleRuntime& rt = sim->vehicles[k];
        rt.throttle = rt.turn = rt.slew = 0.0f;
        rt.brake = 1.0f;
        // out through the left door, or the right one if something is in the way there
        const glm::vec3 eye = vehicle_eye(sim->state, k);
        const glm::vec3 right = v.rot * glm::vec3(1, 0, 0);
        glm::vec3 out = eye - right * 1.7f;
        physics::RayHit hit{};
        if (physics::world_raycast(&sim->world, eye, -right, 2.1f, &hit, rt.body.body)) out = eye + right * 2.6f;
        const World& world = world_of(sim->state);
        const float ground = world.river && out.y > BRIDGE_TOP && std::fabs(out.z - world.bridge.z) < BRIDGE_WIDTH && std::fabs(out.x - world.bridge.x) < BRIDGE_HALF
                           ? std::max(BRIDGE_TOP, ground_at(sim, out.x, out.z)) : ground_at(sim, out.x, out.z);
        sim_teleport_player(sim, player, {out.x, ground + 0.55f, out.z}, p.yaw);
    }

    void vehicle_home(Sim* sim, int k) {
        Vehicle& v = sim->state.vehicles[k];
        VehicleRuntime& rt = sim->vehicles[k];
        if (v.hoist.attached) hoist_detach(sim, k);
        rest_arm(v);
        rt.lost = 0.0f;
        const Base& base = base_of(sim->state);
        v.pos = parking_spot(base, k, v.kind) + glm::vec3(0, 0.2f, 0);
        v.rot = yaw_quat(base.parking_yaw[k]);
        v.vel = glm::vec3(0.0f);
        physics::body_set_transform(&sim->world, rt.body.body, v.pos, v.rot);
        physics::body_set_velocity(&sim->world, rt.body.body, glm::vec3(0.0f));
        physics::body_set_angular_velocity(&sim->world, rt.body.body, glm::vec3(0.0f));
        if (is_crane(v.kind)) hoist_rest(sim, k);
        emit(sim, Sound::Clunk, v.pos);
    }

    namespace {
        void dig(Sim* sim, Vehicle& v) {
            GameState& s = sim->state;
            const glm::vec3 at = bucket_at(v);
            if (v.loads == 0) {
                for (const Heap& heap : base_of(s).heaps) {
                    if (glm::length(glm::vec2(at.x - heap.pos.x, at.z - heap.pos.z)) > 1.6f || at.y - heap.pos.y > 1.3f) continue;
                    v.load = heap.kind;
                    v.loads = uint8_t(scoops_of(v));
                    emit(sim, Sound::Dig, at);
                    return;
                }
                emit(sim, Sound::Buzzer, at);
                return;
            }
            // straight into a drum if one is below, onto the ground otherwise
            const auto over = [&](glm::vec3 p, float near) { return glm::length(glm::vec2(at.x - p.x, at.z - p.z)) < near && at.y > p.y; };
            Vehicle* lorry = nullptr;
            for (Vehicle& t : s.vehicles) if (t.model && t.kind == VehicleKind::Truck && over(hopper(t) - glm::vec3(0, 0.6f, 0), 1.2f)) lorry = &t;
            const Prop* small = find_prop(s, s.mixer.prop);
            const bool into_small = small && over(mixer_mouth(*small), 0.8f);
            while (v.loads > 0) {
                const bool taken = (lorry && mixer_add(sim, lorry->mixer, drum_capacity(*lorry), v.load, at))
                                || (into_small && mixer_add(sim, s.mixer.drum, MIXER_CAPACITY, v.load, at));
                if (!taken) {
                    if (count_kind(sim, v.load) >= ITEMS_PER_KIND) { emit(sim, Sound::Buzzer, at); return; }
                    const float a = float(v.loads) * 1.7f;
                    sim_spawn_prop(sim, v.load, at + glm::vec3(std::cos(a) * 0.28f, -0.5f - 0.05f * float(v.loads), std::sin(a) * 0.28f));
                }
                v.loads--;
            }
            emit(sim, Sound::Dig, at);
        }

        void pour(Sim* sim, Vehicle& v, VehicleRuntime& rt) {
            rt.pour -= DT;
            if (rt.pour > 0.0f) return;
            rt.pour = POUR_SECONDS;
            const glm::vec3 tip = chute_tip(v);
            if (v.mixer.state != MixerState::Ready) { emit(sim, Sound::Buzzer, tip); return; }
            for (int m = 0; m < MOLDS; m++) {
                const Prop* tray = find_prop(sim->state, sim->state.molds[m].prop);
                if (!tray || !over_mold(*tray, tip, 1.5f)) continue;
                if (mold_pour(sim, m, v.mixer.quality)) { mixer_pour(sim, v.mixer, tip); return; }
            }
            for (Prop& prop : sim->state.props) {
                if (prop.kind != Kind::Bucket || prop.content != Content::Empty) continue;
                if (glm::length(glm::vec2(prop.pos.x - tip.x, prop.pos.z - tip.z)) > 0.7f || prop.pos.y > tip.y + 0.3f) continue;
                set_content(sim, prop, Content::Concrete, v.mixer.quality);
                mixer_pour(sim, v.mixer, tip);
                return;
            }
            emit(sim, Sound::Buzzer, tip);         // nothing below: the driver thinks twice
        }
    }

    void vehicle_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed) {
        const int k = sim->state.players[player].vehicle;
        Vehicle& v = sim->state.vehicles[k];
        VehicleRuntime& rt = sim->vehicles[k];
        if (pressed[PressUse]) { vehicle_leave(sim, player); return; }
        if (pressed[PressThrow] && v.kind != VehicleKind::Cargo) { v.working = !v.working; emit(sim, Sound::Click, v.pos); }
        if (pressed[PressBeacon]) { v.beacon = !v.beacon; emit(sim, Sound::Click, v.pos); }
        if (pressed[PressHorn]) emit(sim, Sound::Horn, v.pos);

        rt.throttle = rt.turn = 0.0f;
        rt.brake = 1.0f;
        if (!v.working) {
            const float speed = glm::dot(v.vel, v.rot * glm::vec3(0, 0, -1));
            const float top = top_speed(v);
            rt.throttle = std::fabs(speed) > top && speed * in.move_y > 0.0f ? 0.0f : glm::clamp(in.move_y, -1.0f, 1.0f);
            rt.turn = glm::clamp(in.move_x, -1.0f, 1.0f);
            const bool against = in.move_y * speed < -0.5f;             // braking before going the other way
            const bool idle = std::fabs(in.move_y) < 0.05f && std::fabs(in.move_x) < 0.05f;
            rt.brake = (in.buttons & BtnJump) || against ? 1.0f : idle ? 0.35f : 0.0f;
            if (against) rt.throttle = 0.0f;
        }

        switch (v.kind) {
            case VehicleKind::Crane:
            case VehicleKind::Titan:
                rt.slew += glm::clamp((v.working ? in.move_x * std::min(BOOM_SLEW, BOOM_TIP_SPEED / v.reach) : 0.0f) - rt.slew, -BOOM_SLEW_ACCEL * DT, BOOM_SLEW_ACCEL * DT);
                v.swing += rt.slew * DT;
                if (v.working) {
                    const bool telescope = in.buttons & BtnSprint;
                    if (telescope) v.reach = approach(v.reach, in.move_y, telescope_speed(v), boom_min(v), boom_max(v));
                    else v.lift = approach(v.lift, -in.move_y, BOOM_LUFF, BOOM_LOW, BOOM_HIGH);
                }
                v.hoist.rope = approach(v.hoist.rope, v.working ? held(in, BtnDown, BtnJump) : 0.0f, lift_speed(v), ROPE_MIN, rope_max(v));
                if (pressed[PressGrab]) hoist_toggle(sim, k);
                if (pressed[PressRotate]) v.hoist.turn = uint8_t((v.hoist.turn + 1) & 3);
                break;
            case VehicleKind::Truck:
                if (v.working) {
                    v.swing = approach(v.swing, -in.move_x, DIG_SWING, -1.2f, 1.2f);
                    if (in.buttons & BtnJump) pour(sim, v, rt);
                    else rt.pour = 0.0f;
                }
                if (pressed[PressRotate] && v.mixer.state == MixerState::Loading) {
                    if (v.mixer.count[IngCement] > 0) {
                        v.mixer.state = MixerState::Mixing;
                        v.mixer.progress = 0.0f;
                        emit(sim, Sound::Clunk, v.pos);
                    } else {
                        emit(sim, Sound::Buzzer, v.pos);
                    }
                }
                break;
            case VehicleKind::Cargo:
                break;
            case VehicleKind::Digger:
                if (v.working) {
                    v.swing += in.move_x * DIG_SWING * DT;
                    v.reach = approach(v.reach, in.move_y, DIG_SPEED, DIG_REACH_MIN, DIG_REACH_MAX);
                    v.lift = approach(v.lift, held(in, BtnJump, BtnDown), DIG_SPEED, DIG_LOW, DIG_HIGH);
                    if (pressed[PressGrab]) dig(sim, v);
                }
                break;
        }
        v.swing = std::remainder(v.swing, glm::two_pi<float>());
    }

    void vehicles_before_step(Sim* sim) {
        for (int k = 0; k < VEHICLES; k++) {
            Vehicle& v = sim->state.vehicles[k];
            VehicleRuntime& rt = sim->vehicles[k];
            if (!v.model) continue;
            v.steer += glm::clamp(rt.turn - v.steer, -3.0f * DT, 3.0f * DT);
            const bool digger = v.kind == VehicleKind::Digger;
            physics::vehicle_drive(&sim->world, &rt.body, rt.throttle, digger ? rt.turn : v.steer, rt.brake);
            if (digger) physics::body_move_kinematic(&sim->world, rt.scoop, bucket_at(v), v.rot * yaw_quat(v.swing), DT);
        }
    }

    void vehicles_after_step(Sim* sim) {
        for (int k = 0; k < VEHICLES; k++) {
            Vehicle& v = sim->state.vehicles[k];
            VehicleRuntime& rt = sim->vehicles[k];
            if (!v.model) continue;
            physics::body_get_transform(&sim->world, rt.body.body, &v.pos, &v.rot);
            physics::body_get_velocity(&sim->world, rt.body.body, &v.vel, nullptr);
            v.wheel_drop = 0.0f;
            const uint32_t wheels = uint32_t(vehicle_wheels(v.kind).size());
            for (uint32_t i = 0; i < wheels; i++) v.wheel_drop += physics::vehicle_wheel_drop(&rt.body, i) / float(wheels);
            if (v.kind == VehicleKind::Digger) {
                physics::body_get_velocity(&sim->world, rt.scoop, &rt.scoop_vel, nullptr);
            }
            if (v.kind == VehicleKind::Truck) mixer_turn(sim, v.mixer, (glm::length(v.vel) > 1.0f ? 1.5f : 1.0f) * mix_speed(v), v.pos);

            // VEH-06: sunk or overturned vehicles are towed home, so a contract cannot get stuck
            const bool sunk = v.pos.y < WATER_LEVEL - 0.7f && ground_at(sim, v.pos.x, v.pos.z) < WATER_LEVEL;
            const bool over = (v.rot * glm::vec3(0, 1, 0)).y < 0.3f;
            rt.lost = sunk || over || v.pos.y < -20.0f ? rt.lost + DT : 0.0f;
            if (rt.lost > VEHICLE_LOST_SECONDS) {
                if (v.driver != NOBODY) vehicle_leave(sim, v.driver);
                vehicle_home(sim, k);
            }
            if (v.driver != NOBODY) {
                Player& p = sim->state.players[v.driver];
                p.pos = vehicle_eye(sim->state, k) - glm::vec3(0, RAT_EYE, 0);
                p.vel = glm::vec3(0.0f);
                p.flags |= PlayerGrounded;
            }
        }
    }
}
