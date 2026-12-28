#include "sim_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>

namespace rats {
    using namespace tune;

    using namespace detail;

    namespace detail {
        constexpr float UNSEAT_SPEED = 3.5f;
        const glm::vec3 Y_AXIS{0.0f, 1.0f, 0.0f};

        void emit(Sim* sim, Sound sound, glm::vec3 pos) {
            GameState& s = sim->state;
            const uint32_t seq = ++s.event_seq;
            s.events[seq % EVENT_HISTORY] = {seq, sound, pos};
        }

        uint32_t make_body(Sim* sim, const Prop& prop, physics::BodyType type) {
            const std::vector<physics::BoxPart> parts = prop_shape(prop.kind);
            physics::BoxBodyDesc d;
            d.parts = parts.data();
            d.part_count = uint32_t(parts.size());
            d.pos = prop.pos;
            d.rot = prop.rot;
            d.type = type;
            d.mass = prop_mass(prop.kind, prop.content);
            d.friction = is_panel(prop.kind) ? 0.6f : 0.8f;
            d.user = type == physics::Static ? STATIC_USER : 0;
            d.continuous = type != physics::Static;   // the ground is a thin mesh
            return physics::body_create(&sim->world, d);
        }

        // Replaces the body: used when a panel is seated or shaken loose, and when a bucket changes weight.
        void rebuild_body(Sim* sim, Prop& prop) {
            Body& b = sim->bodies[prop.id];
            physics::body_destroy(&sim->world, b.handle);
            b.mass = prop_mass(prop.kind, prop.content);
            b.handle = make_body(sim, prop, (prop.flags & PropSlotted) ? physics::Static : physics::Dynamic);
        }

        void set_content(Sim* sim, Prop& prop, Content c, float quality) {
            prop.content = c;
            prop.quality = quality;
            glm::vec3 v;
            physics::body_get_velocity(&sim->world, sim->bodies[prop.id].handle, &v, nullptr);
            rebuild_body(sim, prop);
            physics::body_set_velocity(&sim->world, sim->bodies[prop.id].handle, v);
        }

        int holders(const Sim* sim, uint16_t prop) {
            int n = 0;
            for (const Player& p : sim->state.players) n += p.active && p.held == prop;
            return n;
        }

        void release(Sim* sim, int player, bool thrown) {
            Player& p = sim->state.players[player];
            Prop* prop = find_prop(sim->state, p.held);
            p.held = 0;
            if (!prop) return;
            Body& b = sim->bodies[prop->id];
            if (holders(sim, prop->id) == 0) prop->flags &= uint8_t(~PropHeld);
            if (thrown) {
                const glm::vec3 dir = look_dir(p.yaw, std::min(1.4f, p.pitch + 0.2f));
                // heavy things barely budge
                const float speed = THROW_SPEED * std::min(1.0f, 14.0f / b.mass);
                physics::body_set_velocity(&sim->world, b.handle, glm::normalize(dir) * speed);
                b.thrown_by = uint8_t(player);
                b.thrown_time = 0.5f;
                emit(sim, Sound::Throw, p.pos);
            }
        }

        // The nearest pose with the thing the right way up: panels stand, slabs and bars lie level.
        glm::quat levelled(Kind kind, glm::quat rot) {
            const glm::vec3 axis = rot * (kind == Kind::Rebar ? glm::vec3(1, 0, 0) : Y_AXIS);
            glm::vec3 want = Y_AXIS;
            if (kind == Kind::Rebar) {
                want = {axis.x, 0.0f, axis.z};
                if (glm::length(want) < 0.2f) return rot;
                want = glm::normalize(want);
            } else if (axis.y < 0.0f && (!is_panel(kind) || kind == Kind::PanelSlab)) {
                want = -Y_AXIS;
            }
            const float c = glm::dot(axis, want);
            if (c < -0.99f) return rot;
            const glm::vec3 x = glm::cross(axis, want);
            return glm::normalize(glm::quat(1.0f + c, x.x, x.y, x.z)) * rot;
        }

        void grab(Sim* sim, int player, uint16_t id, glm::vec3 grip) {
            Player& p = sim->state.players[player];
            PlayerRuntime& rt = sim->players[player];
            Prop* prop = find_prop(sim->state, id);
            if (!prop) return;
            p.held = id;
            prop->flags |= PropHeld;
            rt.grip = grip;
            rt.slip = 0.0f;
            const float d = glm::distance(prop->pos + prop->rot * grip, eye_of(p));
            rt.hold = glm::clamp(d, is_panel(prop->kind) ? 0.85f : HOLD_NEAR, HOLD_FAR);
            rt.pose = is_tool(prop->kind) ? glm::quat(1, 0, 0, 0)
                                          : glm::inverse(yaw_quat(p.yaw)) * levelled(prop->kind, prop->rot);
            emit(sim, Sound::Grab, p.pos);
        }

        // Angular velocity that turns `current` towards `wanted`.
        glm::vec3 turn_towards(glm::quat current, glm::quat wanted, float gain, float limit) {
            glm::quat e = wanted * glm::inverse(current);
            if (e.w < 0.0f) e = -e;
            const glm::vec3 axis(e.x, e.y, e.z);
            const float len = glm::length(axis);
            if (len < 1e-5f) return glm::vec3(0.0f);
            const float angle = 2.0f * std::atan2(len, e.w);
            return axis / len * std::min(limit, angle * gain);
        }

        glm::vec3 clamp_length(glm::vec3 v, float limit) {
            const float len = glm::length(v);
            return len > limit ? v * (limit / len) : v;
        }

        // Everything that pulls on a thing at one point: a rat's paws or a crane cable.
        struct Pull {
            glm::vec3 at{0.0f};          // world point on the thing
            glm::vec3 target{0.0f};      // paws: wanted velocity of that point. cable: its other end
            glm::vec3 vel{0.0f};         // cable: velocity of the other end
            float rope = -1.0f;          // cable length, < 0 for paws
            float limit = 0.0f;          // impulse per step
            glm::vec3 total{0.0f};
            int hoist = -1;
        };

        // MOV-03/04, ASM-04: pulls act where the thing was grabbed and have limited force, so a bar held
        // at one end trails its other end over the ground and a panel needs friends. Solved together,
        // a few rounds of one after the other (they are all impulses on the same body).
        void apply_pulls(Sim* sim) {
            GameState& s = sim->state;
            const glm::vec3 fall(0.0f, -9.81f * DT, 0.0f);
            for (Prop& prop : s.props) {
                if (prop.flags & PropSlotted) continue;
                if (!(prop.flags & (PropHeld | PropOnCrane))) continue;
                const Body& b = sim->bodies[prop.id];
                const int n = holders(sim, prop.id);
                if (n == 0) prop.flags &= uint8_t(~PropHeld);

                Pull pulls[MAX_PLAYERS + 2];
                int count = 0;
                float wrist = 0.0f;
                glm::quat pose = prop.rot;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = s.players[i];
                    PlayerRuntime& rt = sim->players[i];
                    if (!p.active || p.held != prop.id) continue;
                    Pull& pull = pulls[count];
                    pull.at = prop.pos + prop.rot * rt.grip;
                    glm::vec3 target = eye_of(p) + look_dir(p.yaw, p.pitch) * rt.hold;
                    if (!is_panel(prop.kind)) target.y -= 0.18f;      // below the line of sight
                    target.y = std::max(target.y, ground_height(target.x, target.z) + 0.1f);
                    const glm::vec3 d = target - pull.at;
                    const float gap = glm::length(d);
                    // a quick turn may leave it behind for a moment
                    rt.slip = gap > GRIP_BREAK ? rt.slip + DT : 0.0f;
                    if (rt.slip > 0.5f || gap > GRIP_BREAK * 2.0f) { release(sim, i, false); continue; }

                    const float share = b.mass / float(n) * ((prop.flags & PropOnCrane) ? 0.3f : 1.0f);
                    const float drag = glm::clamp(share / 150.0f + std::max(0.0f, gap - 0.45f) * 0.6f, 0.0f, 1.0f);
                    p.drag += (drag - p.drag) * 0.15f;
                    // the heavier, the lazier it follows
                    const float gain = 14.0f / (1.0f + share / 25.0f);
                    pull.target = clamp_length(d * gain, 5.0f) + p.vel * (share < 40.0f ? 0.9f : 0.5f);
                    pull.limit = RAT_CARRY_FORCE * DT;
                    if (wrist == 0.0f) pose = yaw_quat(p.yaw) * rt.pose;
                    wrist += is_panel(prop.kind) ? RAT_WRIST_PANEL : RAT_WRIST;
                    count++;
                }
                for (int h = 0; h < 2; h++) {
                    const Hoist& hoist = hoist_of(sim, h);
                    if (hoist.attached != prop.id) continue;
                    Pull& pull = pulls[count++];
                    pull.at = prop.pos + prop.rot * sim->hoists[h].grip;
                    pull.target = hoist.tip;
                    pull.vel = (hoist.tip - sim->hoists[h].last_tip) / DT;
                    pull.rope = hoist.rope;
                    pull.limit = CABLE_FORCE * DT;
                    pull.hoist = h;
                }

                for (int round = 0; round < 6; round++) {
                    for (int k = 0; k < count; k++) {
                        Pull& pull = pulls[k];
                        const glm::mat3 inv_mass = physics::body_inverse_mass_at(&sim->world, b.handle, pull.at);
                        const glm::vec3 v = physics::body_point_velocity(&sim->world, b.handle, pull.at) + fall;
                        glm::vec3 total;
                        if (pull.rope < 0.0f) {
                            total = clamp_length(pull.total + glm::inverse(inv_mass) * (pull.target - v), pull.limit);
                        } else {
                            const glm::vec3 line = pull.target - pull.at;
                            const float dist = std::max(0.01f, glm::length(line));
                            const glm::vec3 dir = line / dist;
                            const float stretch = dist - pull.rope;
                            const float wanted = stretch > 0.0f ? std::min(3.0f, stretch * 0.2f / DT) : stretch / DT;
                            const float push = (wanted - glm::dot(v - pull.vel, dir)) / std::max(1e-6f, glm::dot(dir, inv_mass * dir));
                            total = dir * glm::clamp(glm::dot(pull.total, dir) + push, 0.0f, pull.limit);
                        }
                        physics::body_add_impulse_at(&sim->world, b.handle, total - pull.total, pull.at);
                        pull.total = total;
                    }
                    if (wrist > 0.0f) {
                        // paws also resist tipping and spinning, up to a point
                        glm::vec3 spin;
                        physics::body_get_velocity(&sim->world, b.handle, nullptr, &spin);
                        const float limit = is_panel(prop.kind) ? 1.8f : 8.0f;
                        const glm::vec3 change = turn_towards(prop.rot, pose, 7.0f, limit) - spin;
                        const glm::mat3 inertia = glm::inverse(physics::body_inverse_inertia(&sim->world, b.handle));
                        physics::body_add_angular_impulse(&sim->world, b.handle, clamp_length(inertia * change, wrist * DT / 6.0f));
                    }
                }
                // the mobile crane feels its load
                for (int k = 0; k < count; k++)
                    if (pulls[k].hoist == 1)
                        physics::body_add_impulse_at(&sim->world, sim->vehicles[int(VehicleKind::Crane)].body.body,
                                                     -pulls[k].total, pulls[k].target);
            }
            for (Player& p : s.players)
                if (!p.held) p.drag = 0.0f;
        }

        // Seats a panel if it is free and lined up with an open slot (ASM-02).
        bool try_snap(Sim* sim, Prop& prop) {
            if (prop.flags & (PropHeld | PropOnCrane)) return false;
            const int slot = snap_slot(sim->state, prop);
            return slot >= 0 && sim_place_panel(sim, prop.id, slot);
        }

        bool supports_something(const Sim* sim, int slot) {
            const Contract& c = contracts()[sim->state.contract.id];
            for (int i = 0; i < int(c.slots.size()); i++) {
                if (!sim->state.slots[size_t(i)].prop) continue;
                for (int s : c.slots[size_t(i)].supports)
                    if (s == slot) return true;
            }
            return false;
        }

        void operate_gantry(Sim* sim, const PlayerInput& in) {
            Hoist& h = sim->state.crane.hoist;
            glm::vec3& speed = sim->hoists[0].trolley;
            const glm::vec3 fwd = forward_of(in.yaw);
            const glm::vec3 right(std::cos(in.yaw), 0.0f, std::sin(in.yaw));
            const glm::vec3 wanted = (fwd * glm::clamp(in.move_y, -1.0f, 1.0f) + right * glm::clamp(in.move_x, -1.0f, 1.0f)) * CRANE_SPEED;
            speed += (wanted - speed) * std::min(1.0f, DT * 4.0f);
            h.tip += speed * DT;
            if (in.buttons & BtnJump) h.rope -= CRANE_LIFT_SPEED * DT;
            if (in.buttons & BtnDown) h.rope += CRANE_LIFT_SPEED * DT;
            h.tip.x = glm::clamp(h.tip.x, yard::CRANE_MIN_X, yard::CRANE_MAX_X);
            h.tip.z = glm::clamp(h.tip.z, yard::CRANE.z - yard::CRANE_HALF_Z, yard::CRANE.z + yard::CRANE_HALF_Z);
            h.rope = glm::clamp(h.rope, ROPE_MIN, CRANE_TIP - 0.2f);
        }

        void leave_crane(Sim* sim, int player) {
            sim->state.crane.operator_player = NOBODY;
            sim->state.players[player].flags &= uint8_t(~PlayerCrane);
        }

        // Lets go of everything: paws, levers, steering wheels.
        void drop_all(Sim* sim, int player) {
            release(sim, player, false);
            if (sim->state.crane.operator_player == player) leave_crane(sim, player);
            if (sim->state.players[player].vehicle != NOBODY) vehicle_leave(sim, player);
        }

        void respawn(Sim* sim, int player) {
            drop_all(sim, player);
            const glm::vec3 at = yard::SPAWN + glm::vec3(float(player) * 1.0f - 1.5f, 0.0f, 0.0f);
            sim_teleport_player(sim, player, at, 0.0f);
            Player& p = sim->state.players[player];
            p.knocked = 0.0f;
            p.dead = 0.0f;
            p.breath = 1.0f;
        }

        void knock(Sim* sim, int player) {
            Player& p = sim->state.players[player];
            if (!p.active || p.knocked > 0.0f || p.dead > 0.0f) return;
            drop_all(sim, player);
            p.knocked = KNOCK_TIME;
            emit(sim, Sound::Squeak, p.pos);
        }

        // DTH: the state regrets the loss and sends another rat.
        void kill(Sim* sim, int player, Death cause) {
            Player& p = sim->state.players[player];
            if (!p.active || p.dead > 0.0f) return;
            drop_all(sim, player);
            p.dead = RESPAWN_SECONDS;
            p.cause = cause;
            p.knocked = 0.0f;
            if (!sim->state.contract.done && sim->state.contract.deaths < 255) sim->state.contract.deaths++;
            emit(sim, cause == Death::Drowned || cause == Death::Mixed ? Sound::Splash : Sound::Splat, p.pos);
            emit(sim, Sound::Squeak, p.pos);
        }

        int count_kind(const Sim* sim, Kind k) {
            int n = 0;
            for (const Prop& p : sim->state.props) n += p.kind == k;
            return n;
        }

        void dispense(Sim* sim, int player, Kind kind) {
            Player& p = sim->state.players[player];
            if (count_kind(sim, kind) >= ITEMS_PER_KIND) { emit(sim, Sound::Buzzer, p.pos); return; }
            const uint16_t id = sim_spawn_prop(sim, kind, eye_of(p) + forward_of(p.yaw) * 0.8f,
                                               yaw_quat(p.yaw));
            grab(sim, player, id, glm::vec3(0.0f));
        }

        bool mixer_add(Sim* sim, Mixer& m, int capacity, Kind kind, glm::vec3 at) {
            int total = 0;
            for (uint8_t c : m.count) total += c;
            if (m.state != MixerState::Loading || total >= capacity) return false;
            const int ing = kind == Kind::Cement ? IngCement : kind == Kind::Sand ? IngSand : kind == Kind::Gravel ? IngGravel
                          : kind == Kind::Bucket ? IngWater : -1;
            if (ing < 0) return false;
            m.count[ing]++;
            emit(sim, Sound::Splash, at);
            return true;
        }

        bool mixer_take(Sim* sim, Mixer& m, int capacity, Prop& prop, glm::vec3 at, bool* consumed) {
            if (prop.kind == Kind::Bucket && prop.content != Content::Water) return false;
            if (!mixer_add(sim, m, capacity, prop.kind, at)) return false;
            *consumed = prop.kind != Kind::Bucket;
            if (!*consumed) set_content(sim, prop, Content::Empty, 0.0f);
            return true;
        }

        void mixer_turn(Sim* sim, Mixer& m, float speed, glm::vec3 at) {
            if (m.state != MixerState::Mixing) return;
            m.progress += DT / MIX_SECONDS * speed;
            if (m.progress < 1.0f) return;
            int total = 0;
            for (uint8_t c : m.count) total += c;
            const float recipe[IngCount] = {1.0f, 2.0f, 2.0f, 1.0f};
            float error = 0.0f;
            for (int k = 0; k < IngCount; k++)
                error += std::fabs(float(m.count[k]) / float(std::max(1, total)) - recipe[k] / float(RECIPE_ITEMS));
            m.quality = glm::clamp(1.0f - error * 0.75f, 0.0f, 1.0f);
            m.buckets_left = uint8_t(std::max(1, total * BUCKETS_PER_BATCH / RECIPE_ITEMS));
            m.state = MixerState::Ready;
            m.progress = 1.0f;
            emit(sim, Sound::Ding, at);
        }

        void mixer_pour(Sim* sim, Mixer& m, glm::vec3 at) {
            emit(sim, Sound::Pour, at);
            if (--m.buckets_left == 0) m = Mixer{};
        }

        void fill_concrete(Sim* sim, Prop& bucket, Mixer& m, glm::vec3 at) {
            set_content(sim, bucket, Content::Concrete, m.quality);
            mixer_pour(sim, m, at);
        }

        bool mold_pour(Sim* sim, int index, float quality) {
            Mold& mold = sim->state.molds[index];
            if (mold.buckets >= BUCKETS_PER_PANEL || mold.cure >= 1.0f) return false;
            mold.mix = (mold.mix * float(mold.buckets) + quality) / float(mold.buckets + 1);
            mold.buckets++;
            emit(sim, Sound::Pour, yard::MOLD[index]);
            return true;
        }

        void demold(Sim* sim, int index) {
            Mold& m = sim->state.molds[index];
            int panels = 0;
            for (const Prop& p : sim->state.props) panels += is_panel(p.kind);
            if (panels >= MAX_PANELS) { emit(sim, Sound::Buzzer, yard::MOLD[index]); return; }

            const Kind kind = m.type;
            const float quality = glm::clamp(m.mix * 0.8f + m.tamp - (m.rebar ? 0.0f : REBAR_PENALTY), 0.0f, 1.0f);
            // the tipping table stands walls up beside the mold; slabs stay flat above it
            const bool slab = kind == Kind::PanelSlab;
            const glm::vec3 pos = yard::MOLD[index] + (slab ? glm::vec3(0, 0.45f, 0) : glm::vec3(2.3f, PANEL_H / 2 + 0.05f, 0));
            const uint16_t id = sim_spawn_prop(sim, kind, pos, slab ? glm::quat(1, 0, 0, 0) : yaw_quat(glm::half_pi<float>()));
            find_prop(sim->state, id)->quality = quality;
            const Kind type = m.type;
            m = Mold{};
            m.type = type;
            emit(sim, Sound::Clunk, pos);
        }

        void use(Sim* sim, int player) {
            Player& p = sim->state.players[player];
            if (sim->state.crane.operator_player == player) { leave_crane(sim, player); return; }
            const Interaction it = find_interaction(sim->state, player);
            switch (it.act) {
                case Act::TakeCement: dispense(sim, player, Kind::Cement); break;
                case Act::TakeSand: dispense(sim, player, Kind::Sand); break;
                case Act::TakeGravel: dispense(sim, player, Kind::Gravel); break;
                case Act::TakeRebar: dispense(sim, player, Kind::Rebar); break;
                case Act::FillWater:
                    set_content(sim, *find_prop(sim->state, p.held), Content::Water, 0.0f);
                    emit(sim, Sound::Splash, yard::TAP);
                    break;
                case Act::StartMixer: {
                    Mixer& m = it.index ? truck(sim->state).mixer : sim->state.mixer;
                    m.state = MixerState::Mixing;
                    m.progress = 0.0f;
                    emit(sim, Sound::Clunk, it.index ? truck(sim->state).pos : yard::LEVER);
                    break;
                }
                case Act::FillConcrete:
                    if (it.index) fill_concrete(sim, *find_prop(sim->state, p.held), truck(sim->state).mixer, chute_tip(truck(sim->state)));
                    else fill_concrete(sim, *find_prop(sim->state, p.held), sim->state.mixer, yard::SPOUT);
                    break;
                case Act::Drive: vehicle_enter(sim, player, it.index); break;
                case Act::MoldType: {
                    Mold& m = sim->state.molds[it.index];
                    m.type = m.type == Kind::PanelSlab ? Kind::PanelWall : Kind(int(m.type) + 1);
                    emit(sim, Sound::Click, yard::MOLD[it.index]);
                    break;
                }
                case Act::Demold: demold(sim, it.index); break;
                case Act::UseCrane:
                    sim->state.crane.operator_player = uint8_t(player);
                    p.flags |= PlayerCrane;
                    emit(sim, Sound::Click, yard::CONSOLE);
                    break;
                case Act::Mortar:
                    sim->state.slots[size_t(it.index)].mortared = true;
                    emit(sim, Sound::Tamp, p.pos);
                    break;
                case Act::Crank:
                case Act::Steam:
                case Act::None: break;
            }
        }

        bool in_zone(const Prop& p, glm::vec3 at, float radius, float lo, float hi) {
            return std::fabs(p.pos.x - at.x) <= radius && std::fabs(p.pos.z - at.z) <= radius
                && p.pos.y >= lo && p.pos.y <= hi;
        }

        // Things that end up in the mixer, a mold or the scrap bin, or that leave the yard.
        void zones(Sim* sim) {
            std::vector<uint16_t> gone;
            for (size_t i = 0; i < sim->state.props.size(); i++) {
                Prop& prop = sim->state.props[i];
                if (prop.flags & PropSlotted) continue;
                const bool held = prop.flags & PropHeld;
                const Body& b = sim->bodies[prop.id];

                // out of the world or at the bottom of the river
                const float ground = ground_height(prop.pos.x, prop.pos.z);
                const bool sunk = prop.pos.y < WATER_LEVEL - 0.4f && ground < WATER_LEVEL;
                if (std::fabs(prop.pos.x) > WORLD_HALF || std::fabs(prop.pos.z) > WORLD_HALF || prop.pos.y < ground - 1.0f || (sunk && !held)) {
                    if (is_tool(prop.kind)) sim_move_prop(sim, prop.id, b.home);
                    else gone.push_back(prop.id);
                    continue;
                }
                if (!held && in_zone(prop, yard::SCRAP, is_panel(prop.kind) ? 1.5f : 0.75f, -0.5f, is_panel(prop.kind) ? 2.3f : 1.0f)) {
                    emit(sim, Sound::Clunk, yard::SCRAP);
                    if (is_tool(prop.kind)) {
                        if (prop.content != Content::Empty) set_content(sim, prop, Content::Empty, 0.0f);
                        sim_move_prop(sim, prop.id, b.home);
                    } else {
                        gone.push_back(prop.id);
                    }
                    continue;
                }

                // PRD-01 mixer intake, VEH-03 truck hopper
                bool consumed = false;
                Mixer& mix = sim->state.mixer;
                Vehicle& lorry = truck(sim->state);
                if ((in_zone(prop, yard::MIXER, 0.95f, 0.6f, 2.8f) && mixer_take(sim, mix, MIXER_CAPACITY, prop, yard::MIXER, &consumed))
                    || (glm::distance(prop.pos, hopper(lorry)) < 0.95f && mixer_take(sim, lorry.mixer, TRUCK_CAPACITY, prop, hopper(lorry), &consumed))) {
                    if (consumed) gone.push_back(prop.id);
                    continue;
                }
                if (prop.kind == Kind::Bucket && prop.content == Content::Empty) {
                    if (mix.state == MixerState::Ready && in_zone(prop, yard::SPOUT, 0.55f, 0.0f, 1.8f)) {
                        fill_concrete(sim, prop, mix, yard::SPOUT);
                        continue;
                    }
                }

                // PRD-07 / PRD-08 molds
                for (int m = 0; m < 2; m++) {
                    Mold& mold = sim->state.molds[m];
                    if (!in_zone(prop, yard::MOLD[m], 1.3f, 0.0f, 1.8f) || mold.cure >= 1.0f) continue;
                    if (prop.kind == Kind::Rebar && !mold.rebar && mold.buckets == 0) {
                        mold.rebar = true;
                        emit(sim, Sound::Clunk, yard::MOLD[m]);
                        gone.push_back(prop.id);
                        break;
                    }
                    if (prop.kind == Kind::Bucket && prop.content == Content::Concrete && mold_pour(sim, m, prop.quality)) {
                        set_content(sim, prop, Content::Empty, 0.0f);
                        break;
                    }
                }
            }
            for (uint16_t id : gone) sim_remove_prop(sim, id);
        }

        // Something at `at` moving with `vel` against a rat: how hard does it hit (0 = not at all)?
        float hit_speed(Sim* sim, int player, glm::vec3 at, glm::vec3 vel) {
            const Player& p = sim->state.players[player];
            glm::vec3 body = p.pos;
            body.y = glm::clamp(at.y, p.pos.y - 0.2f, p.pos.y + 0.35f);
            const glm::vec3 to = body - at;
            const float d = glm::length(to);
            if (d > 0.42f) return 0.0f;
            // Riding along on something that moves is not a hit, and neither is walking into something at
            // rest. The rat's own velocity does not count: a falling wall pushes it along before it lands.
            vel -= physics::character_ground_velocity(&sim->players[player].character);
            const float speed = glm::length(vel);
            if (d < 0.02f) return speed;
            const float towards = glm::dot(vel, to / d);
            if (towards <= 0.0f) return 0.0f;
            return d < RAT_RADIUS ? std::max(towards, 0.85f * speed) : towards;
        }

        // Heavy things kill (DTH-01/02), light ones flatten rats (MOV-06) and shake loose panels out (ASM-05).
        void impacts(Sim* sim) {
            struct Missile { uint16_t id; glm::vec3 vel; };
            std::vector<Missile> missiles;
            GameState& s = sim->state;
            for (const Prop& prop : s.props) {
                if (prop.flags & PropSlotted) continue;
                Body& b = sim->bodies[prop.id];
                b.thrown_time = std::max(0.0f, b.thrown_time - DT);
                glm::vec3 v, w;
                physics::body_get_velocity(&sim->world, b.handle, &v, &w);
                const float speed = glm::length(v);
                if (b.mass < 4.0f || speed + glm::length(w) * 1.5f < KILL_SPEED) continue;
                if (speed > UNSEAT_SPEED && !(prop.flags & PropHeld)) missiles.push_back({prop.id, v});
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = s.players[i];
                    if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY || p.held == prop.id) continue;
                    if (glm::distance(p.pos, prop.pos) > 2.8f || (b.thrown_time > 0.0f && b.thrown_by == i)) continue;
                    const glm::vec3 at = closest_point(prop, p.pos);
                    const float hit = hit_speed(sim, i, at, physics::body_point_velocity(&sim->world, b.handle, at));
                    if ((b.mass >= KILL_MASS && hit > KILL_SPEED * ((prop.flags & PropHeld) ? 1.5f : 1.0f)) || (b.mass >= KILL_LIGHT_MASS && hit > KILL_LIGHT_SPEED))
                        kill(sim, i, Death::Crushed);
                    else if (hit > KNOCK_SPEED) knock(sim, i);
                }
            }
            for (int k = 0; k < VEHICLES; k++) {
                const Vehicle& v = s.vehicles[k];
                const uint32_t body = sim->vehicles[k].body.body;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = s.players[i];
                    if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY || glm::distance(p.pos, v.pos) > 5.5f) continue;
                    const glm::vec3 at = vehicle_closest(v, k, p.pos);
                    if (hit_speed(sim, i, at, physics::body_point_velocity(&sim->world, body, at)) > KILL_SPEED) kill(sim, i, Death::RunOver);
                    else if (VehicleKind(k) == VehicleKind::Digger && v.driver != NOBODY) {
                        const glm::vec3 scoop = bucket_at(v);
                        const glm::vec3 edge = scoop + clamp_length(p.pos - scoop, 0.4f);
                        if (hit_speed(sim, i, edge, sim->vehicles[k].scoop_vel) > KILL_SPEED) kill(sim, i, Death::Crushed);
                    }
                }
            }
            for (const Missile& m : missiles) {
                const Prop* missile = find_prop(sim->state, m.id);
                if (!missile) continue;
                const glm::vec3 nose = missile->pos;
                for (int i = 0; i < int(sim->state.slots.size()); i++) {
                    SlotState& slot = sim->state.slots[size_t(i)];
                    Prop* panel = slot.mortared ? nullptr : find_prop(sim->state, slot.prop);
                    if (!panel || supports_something(sim, i)) continue;
                    if (glm::distance(closest_point(*panel, nose), nose) > 0.45f) continue;
                    slot.prop = 0;
                    panel->flags &= uint8_t(~PropSlotted);
                    rebuild_body(sim, *panel);
                    physics::body_set_velocity(&sim->world, sim->bodies[panel->id].handle, m.vel * 0.4f);
                    emit(sim, Sound::Thud, panel->pos);
                }
            }
        }

        void stations(Sim* sim) {
            GameState& s = sim->state;
            bool cranking = false;
            s.steam[0] = s.steam[1] = false;
            for (int i = 0; i < MAX_PLAYERS; i++) {
                Player& p = s.players[i];
                p.flags &= uint8_t(~PlayerUsing);
                if (!p.active || !(sim->players[i].input.buttons & BtnUse)) continue;
                const Interaction it = find_interaction(s, i);
                if (it.act == Act::Crank) { cranking = true; p.flags |= PlayerUsing; }
                if (it.act == Act::Steam) { s.steam[it.index] = true; p.flags |= PlayerUsing; }
            }

            mixer_turn(sim, s.mixer, cranking ? 2.0f : 1.0f, yard::MIXER);

            for (int m = 0; m < 2; m++) {
                Mold& mold = s.molds[m];
                if (mold.buckets < BUCKETS_PER_PANEL || mold.cure >= 1.0f) continue;
                mold.cure += DT / CURE_SECONDS * (s.steam[m] ? STEAM_MULTIPLIER : 1.0f);
                if (mold.cure >= 1.0f) {
                    mold.cure = 1.0f;
                    emit(sim, Sound::Ding, yard::MOLD[m]);
                }
            }
        }

        void tamp(Sim* sim, glm::vec3 at) {
            for (int m = 0; m < 2; m++) {
                Mold& mold = sim->state.molds[m];
                if (std::fabs(at.x - yard::MOLD[m].x) > 1.35f || std::fabs(at.z - yard::MOLD[m].z) > 1.35f) continue;
                if (mold.buckets == 0 || mold.cure >= 1.0f || mold.mix < MIX_MIN_QUALITY) continue;
                mold.tamp = std::min(TAMP_MAX, mold.tamp + TAMP_PER_JUMP);
                emit(sim, Sound::Tamp, at);
            }
        }

        // Water and the running mixer (DTH-04, DTH-05).
        void hazards(Sim* sim) {
            for (int i = 0; i < MAX_PLAYERS; i++) {
                Player& p = sim->state.players[i];
                if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY) continue;
                const bool under = eye_of(p).y < WATER_LEVEL && ground_height(p.pos.x, p.pos.z) < WATER_LEVEL;
                p.breath = glm::clamp(p.breath + (under ? -DT / DROWN_SECONDS : DT), 0.0f, 1.0f);
                if (p.breath <= 0.0f) kill(sim, i, Death::Drowned);
                const glm::vec3 d = p.pos - yard::MIXER;
                if (sim->state.mixer.state == MixerState::Mixing && std::fabs(d.x) < 0.6f && std::fabs(d.z) < 0.6f && d.y > 1.2f)
                    kill(sim, i, Death::Mixed);
            }
        }

        void contract_tick(Sim* sim) {
            ContractState& st = sim->state.contract;
            const Contract& c = contracts()[st.id];
            if (st.done) return;
            st.time += DT;
            int placed = 0;
            bool complete = !c.slots.empty();
            float quality = 0.0f;
            for (const SlotState& slot : sim->state.slots) {
                const Prop* panel = find_prop(sim->state, slot.prop);
                if (panel) { quality += panel->quality; placed++; }
                complete = complete && panel && slot.mortared;
            }
            st.quality = placed ? quality / float(placed) : 0.0f;
            if (complete && c.deadline > 0.0f) {
                st.done = true;
                score(c, &st);
                emit(sim, Sound::Fanfare, yard::FOUNDATION);
            }
        }

        void sync_props(Sim* sim) {
            for (Prop& prop : sim->state.props) {
                if (prop.flags & PropSlotted) continue;
                physics::body_get_transform(&sim->world, sim->bodies[prop.id].handle, &prop.pos, &prop.rot);
            }
        }
    }

    bool sim_create(Sim* sim, int contract) {
        if (!physics::world_create(&sim->world, physics::WorldConfig{{0.0f, -9.81f, 0.0f}, 4096})) return false;
        build_level(&sim->world);
        for (HoistRuntime& h : sim->hoists) h = HoistRuntime{};
        sim->state = GameState{};
        sim->state.contract.id = uint8_t(glm::clamp(contract, 0, int(contracts().size()) - 1));
        sim->state.slots.assign(contracts()[sim->state.contract.id].slots.size(), SlotState{});
        sim->state.molds[1].type = Kind::PanelSlab;
        sim->hoists[0].last_tip = sim->state.crane.hoist.tip;
        vehicles_create(sim);

        for (int i = 0; i < 4; i++)
            sim_spawn_prop(sim, Kind::Bucket, yard::BUCKETS + glm::vec3(float(i) * 0.45f - 0.7f, 0.3f, 0.0f));
        for (int i = 0; i < 2; i++)
            sim_spawn_prop(sim, Kind::Trowel, yard::TROWELS + glm::vec3(float(i) * 0.6f, 0.2f, 0.0f));
        return true;
    }

    void sim_destroy(Sim* sim) {
        if (!sim->world.impl) return;
        for (int i = 0; i < MAX_PLAYERS; i++) physics::character_destroy(&sim->world, &sim->players[i].character);
        vehicles_destroy(sim);
        physics::world_destroy(&sim->world);
        sim->bodies.clear();
        sim->state = GameState{};
        sim->next_id = 1;
    }

    int sim_add_player(Sim* sim, const char* name) {
        for (int i = 0; i < MAX_PLAYERS; i++) {
            Player& p = sim->state.players[i];
            if (p.active) continue;
            p = Player{};
            p.active = true;
            std::snprintf(p.name, sizeof(p.name), "%s", name && name[0] ? name : "Comrade");
            PlayerRuntime& rt = sim->players[i];
            rt = PlayerRuntime{};
            p.pos = yard::SPAWN + glm::vec3(float(i) * 1.0f - 1.5f, 0.0f, 0.0f);
            physics::character_create(&sim->world, &rt.character, p.pos, RAT_RADIUS, RAT_HEIGHT);
            physics::character_set_strength(&rt.character, 120.0f);
            return i;
        }
        return -1;
    }

    void sim_remove_player(Sim* sim, int player) {
        if (player < 0 || player >= MAX_PLAYERS || !sim->state.players[player].active) return;
        drop_all(sim, player);
        physics::character_destroy(&sim->world, &sim->players[player].character);
        sim->state.players[player] = Player{};
    }

    void sim_set_input(Sim* sim, int player, const PlayerInput& in) {
        if (player >= 0 && player < MAX_PLAYERS) sim->players[player].input = in;
    }

    void sim_step(Sim* sim) {
        GameState& s = sim->state;

        for (int i = 0; i < MAX_PLAYERS; i++) {
            Player& p = s.players[i];
            if (!p.active) continue;
            PlayerRuntime& rt = sim->players[i];
            const PlayerInput& in = rt.input;
            p.yaw = in.yaw;
            p.pitch = glm::clamp(in.pitch, -1.5f, 1.5f);
            p.knocked = std::max(0.0f, p.knocked - DT);

            bool pressed[PressCount];
            for (int k = 0; k < PressCount; k++) {
                pressed[k] = in.presses[k] != rt.seen[k];
                rt.seen[k] = in.presses[k];
            }
            if (p.dead > 0.0f) {
                p.dead -= DT;
                if (p.dead <= 0.0f) respawn(sim, i);
            } else if (pressed[PressRespawn]) {
                if (p.vehicle != NOBODY) vehicle_home(sim, p.vehicle);     // tow truck
                else respawn(sim, i);
            } else if (p.pos.y < -6.0f) {
                respawn(sim, i);
            }

            const bool operating = s.crane.operator_player == i;
            if (p.knocked <= 0.0f && p.dead <= 0.0f) {
                if (p.vehicle != NOBODY) {
                    vehicle_operate(sim, i, in, pressed);
                } else if (operating) {
                    if (pressed[PressGrab]) hoist_toggle(sim, 0);
                    if (pressed[PressRotate]) s.crane.hoist.turn = uint8_t((s.crane.hoist.turn + 1) & 3);
                    if (pressed[PressUse]) use(sim, i);
                    operate_gantry(sim, in);
                } else {
                    if (pressed[PressGrab]) {
                        if (p.held) {
                            const uint16_t id = p.held;
                            release(sim, i, false);
                            Prop* prop = find_prop(s, id);
                            if (prop && !(prop->flags & PropHeld)) try_snap(sim, *prop);
                        } else {
                            glm::vec3 grip;
                            if (const uint16_t id = find_grab_target(s, i, &grip)) grab(sim, i, id, grip);
                        }
                    }
                    if (pressed[PressThrow] && p.held) release(sim, i, true);
                    if (pressed[PressRotate] && p.held) rt.pose = glm::angleAxis(glm::half_pi<float>(), Y_AXIS) * rt.pose;
                    if (pressed[PressUse]) use(sim, i);
                }
            }

            if (p.vehicle != NOBODY) continue;                     // sits in a cab
            const Prop* held = find_prop(s, p.held);
            const float speed = carry_speed(p);
            const bool frozen = p.dead > 0.0f || p.knocked > 0.0f || s.crane.operator_player == i;
            const uint32_t ignore = held ? sim->bodies[held->id].handle : physics::INVALID_BODY;
            const bool landed = rat_move(&sim->world, &rt.character, &rt.motion, in, frozen, speed, DT, ignore, &p.vel);
            p.pos = physics::character_position(&sim->world, &rt.character);
            if (physics::character_grounded(&rt.character)) p.flags |= PlayerGrounded;
            else p.flags &= uint8_t(~PlayerGrounded);
            if (landed) {
                tamp(sim, p.pos);
                if (rt.motion.impact > FALL_KILL) kill(sim, i, Death::Fell);
                else if (rt.motion.impact > FALL_KNOCK) knock(sim, i);
            }
        }

        vehicles_before_step(sim);
        hoists_before_step(sim);
        apply_pulls(sim);
        physics::world_step(&sim->world, DT);
        sync_props(sim);
        vehicles_after_step(sim);
        hoists_after_step(sim);

        stations(sim);
        zones(sim);
        impacts(sim);
        hazards(sim);
        // panels that come to rest inside their slot seat themselves
        for (Prop& prop : s.props) {
            if (!is_panel(prop.kind) || (prop.flags & (PropSlotted | PropHeld | PropOnCrane))) continue;
            glm::vec3 v;
            physics::body_get_velocity(&sim->world, sim->bodies[prop.id].handle, &v, nullptr);
            if (glm::length(v) < 0.4f) try_snap(sim, prop);
        }
        contract_tick(sim);
    }

    uint16_t sim_spawn_prop(Sim* sim, Kind kind, glm::vec3 pos, glm::quat rot) {
        Prop prop;
        do { prop.id = sim->next_id++; } while (prop.id == 0 || sim->bodies.contains(prop.id));
        prop.kind = kind;
        prop.pos = pos;
        prop.rot = rot;
        Body b;
        b.mass = prop_mass(kind, prop.content);
        b.home = pos;
        b.handle = make_body(sim, prop, physics::Dynamic);
        sim->bodies[prop.id] = b;
        sim->state.props.push_back(prop);
        return prop.id;
    }

    void sim_move_prop(Sim* sim, uint16_t id, glm::vec3 pos, glm::quat rot) {
        Prop* prop = find_prop(sim->state, id);
        if (!prop) return;
        prop->pos = pos;
        prop->rot = rot;
        const uint32_t h = sim->bodies[id].handle;
        physics::body_set_transform(&sim->world, h, pos, rot);
        physics::body_set_velocity(&sim->world, h, glm::vec3(0.0f));
        physics::body_set_angular_velocity(&sim->world, h, glm::vec3(0.0f));
    }

    void sim_remove_prop(Sim* sim, uint16_t id) {
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (sim->state.players[i].held == id) sim->state.players[i].held = 0;
        for (int h = 0; h < 2; h++) if (hoist_of(sim, h).attached == id) hoist_of(sim, h).attached = 0;
        for (SlotState& slot : sim->state.slots)
            if (slot.prop == id) slot = SlotState{};
        const auto it = sim->bodies.find(id);
        if (it != sim->bodies.end()) {
            physics::body_destroy(&sim->world, it->second.handle);
            sim->bodies.erase(it);
        }
        std::erase_if(sim->state.props, [id](const Prop& p) { return p.id == id; });
    }

    void sim_teleport_player(Sim* sim, int player, glm::vec3 pos, float yaw) {
        Player& p = sim->state.players[player];
        if (!p.active) return;
        p.pos = pos;
        p.yaw = yaw;
        sim->players[player].input.yaw = yaw;
        sim->players[player].motion = RatMotion{};
        physics::character_set_position(&sim->world, &sim->players[player].character, pos);
    }

    bool sim_place_panel(Sim* sim, uint16_t id, int slot) {
        Prop* prop = find_prop(sim->state, id);
        const Contract& c = contracts()[sim->state.contract.id];
        if (!prop || slot < 0 || slot >= int(c.slots.size()) || sim->state.slots[size_t(slot)].prop) return false;
        if (c.slots[size_t(slot)].kind != prop->kind) return false;
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (sim->state.players[i].held == id) sim->state.players[i].held = 0;
        for (int h = 0; h < 2; h++) if (hoist_of(sim, h).attached == id) hoist_of(sim, h).attached = 0;
        prop->flags = PropSlotted;
        prop->pos = c.slots[size_t(slot)].pos;
        prop->rot = yaw_quat(c.slots[size_t(slot)].yaw);
        rebuild_body(sim, *prop);
        sim->state.slots[size_t(slot)] = {id, false};
        emit(sim, Sound::Clunk, prop->pos);
        return true;
    }
}
