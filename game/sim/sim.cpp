#include "sim_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>

namespace rats {
    using namespace tune;

    using namespace detail;

    namespace detail {
        const glm::vec3 Y_AXIS{0.0f, 1.0f, 0.0f};

        void emit(Sim* sim, Sound sound, glm::vec3 pos) {
            GameState& s = sim->state;
            const uint32_t seq = ++s.event_seq;
            s.events[seq % EVENT_HISTORY] = {seq, sound, pos};
        }

        // Replaces the body: used when a panel is seated or shaken loose, and when a bucket changes weight.
        void rebuild_body(Sim* sim, Prop& prop) {
            Body& b = sim->bodies[prop.id];
            physics::body_destroy(&sim->world, b.handle);
            b.mass = prop_mass(prop.kind, prop.content);
            b.handle = make_prop_body(&sim->world, prop, physics::Dynamic);
        }

        void set_content(Sim* sim, Prop& prop, Content c, float quality) {
            prop.content = c;
            prop.quality = quality;
            glm::vec3 v;
            physics::body_get_velocity(&sim->world, sim->bodies[prop.id].handle, &v, nullptr);
            rebuild_body(sim, prop);
            physics::body_set_velocity(&sim->world, sim->bodies[prop.id].handle, v);
        }

        void add_prop(Sim* sim, const Prop& prop, glm::vec3 home) {
            Body b;
            b.mass = prop_mass(prop.kind, prop.content);
            b.home = home;
            b.handle = make_prop_body(&sim->world, prop, physics::Dynamic);
            sim->bodies[prop.id] = b;
            sim->state.props.push_back(prop);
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
            if (holders(sim, prop->id) == 0) {
                prop->flags &= uint8_t(~PropHeld);
                if (rolls(prop->kind)) physics::body_set_friction(&sim->world, b.handle, MOLD_BRAKED);
            }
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
            } else if (axis.y < 0.0f && kind != Kind::Mixer && (!is_panel(kind) || is_slab(kind))) {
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
            if (prop->flags & PropHung) {                     // off the hook
                prop->flags &= uint8_t(~PropHung);
                rebuild_body(sim, *prop);
            }
            rt.grip = grip;
            rt.slip = 0.0f;
            rt.arm = 1.0f;
            const float d = glm::distance(prop->pos + prop->rot * grip, eye_of(p));
            rt.hold = is_heavy(prop->kind) || prop->kind == Kind::Rebar ? glm::clamp(d, is_heavy(prop->kind) ? 0.85f : HOLD_NEAR, HOLD_FAR) : HOLD_LIGHT;
            rt.pose = is_tool(prop->kind) || prop->kind == Kind::Lamp || prop->kind == Kind::Plug ? glm::quat(1, 0, 0, 0)
                                          : glm::inverse(yaw_quat(p.yaw)) * levelled(prop->kind, prop->rot);
            emit(sim, Sound::Grab, p.pos);
        }

        // SIT-01: puts a trowel on a free hook within `reach`. False if there is none.
        bool hang(Sim* sim, Prop& prop, float reach) {
            if (prop.kind != Kind::Trowel || (prop.flags & (PropHeld | PropHung))) return false;
            const Base& base = base_of(sim->state);
            int best = -1;
            for (int i = 0; i < HOOKS; i++) {
                const glm::vec3 at = hook_at(base, i);
                const float d = glm::distance(prop.pos, at);
                bool taken = false;
                for (const Prop& other : sim->state.props) taken = taken || ((other.flags & PropHung) && glm::distance(other.pos, at) < 0.1f);
                if (!taken && d <= reach) { best = i; reach = d; }
            }
            if (best < 0) return false;
            prop.pos = hook_at(base, best);
            prop.rot = hook_pose();
            prop.flags |= PropHung;
            rebuild_body(sim, prop);
            return true;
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
            float speed = 3.0f;          // cable: how fast it draws the thing in at most
            int crane = -1;              // the vehicle it hangs from
            glm::vec3 total{0.0f};
        };

        // MOV-03/04, ASM-04: pulls act where the thing was grabbed and have limited force, so a bar held
        // at one end trails its other end over the ground and a panel needs friends. Solved together,
        // a few rounds of one after the other (they are all impulses on the same body).
        void apply_pulls(Sim* sim) {
            GameState& s = sim->state;
            const glm::vec3 fall(0.0f, -9.81f * DT, 0.0f);
            for (Prop& prop : s.props) {
                if (prop.flags & PropSlotted) continue;
                glm::vec3 anchor;
                float length = 0.0f;
                const bool taut = prop.kind == Kind::Plug && cable_pull(sim, prop, &anchor, &length);
                if (!taut && !(prop.flags & (PropHeld | PropOnCrane))) continue;
                const Body& b = sim->bodies[prop.id];
                const int n = holders(sim, prop.id);
                if (n == 0) prop.flags &= uint8_t(~PropHeld);
                if (rolls(prop.kind))                             // casters roll while somebody pushes, then brake
                    physics::body_set_friction(&sim->world, b.handle, n ? MOLD_ROLLING : MOLD_BRAKED);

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
                    glm::vec3 target = eye_of(p) + look_dir(p.yaw, p.pitch) * rt.hold * rt.arm;
                    if (!is_heavy(prop.kind)) target.y -= prop.kind == Kind::Trowel ? glm::clamp(0.36f + p.pitch, 0.18f, 0.36f) : 0.18f;   // below the line of sight; one aims over a trowel
                    target.y = std::max(target.y, ground_at(sim, target.x, target.z) + 0.1f);
                    const glm::vec3 d = target - pull.at;
                    const float gap = glm::length(d);
                    // ELE-04: a plug caught behind a door post is drawn in, then held out again
                    if (prop.kind == Kind::Plug || prop.kind == Kind::Lamp) rt.arm = glm::clamp(rt.arm + (gap > 0.45f ? -4.0f : 1.5f) * DT, 0.2f, 1.0f);
                    // a quick turn may leave it behind for a moment
                    rt.slip = gap > GRIP_BREAK ? rt.slip + DT : 0.0f;
                    if (rt.slip > 0.5f || gap > GRIP_BREAK * 2.0f) { release(sim, i, false); continue; }

                    const float share = b.mass / float(n) * ((prop.flags & PropOnCrane) ? 0.3f : rolls(prop.kind) ? 0.4f : 1.0f);
                    const float drag = glm::clamp(share / 150.0f + std::max(0.0f, gap - 0.45f) * 0.6f, 0.0f, 1.0f);
                    p.drag += (drag - p.drag) * 0.15f;
                    // the heavier, the lazier it follows
                    const float gain = 14.0f / (1.0f + share / 25.0f);
                    pull.target = clamp_length(d * gain, 5.0f) + p.vel * (share < 40.0f ? 0.9f : 0.5f);
                    pull.limit = RAT_CARRY_FORCE * DT;
                    if (wrist == 0.0f) pose = yaw_quat(p.yaw) * (prop.kind == Kind::Drill ? glm::angleAxis(p.pitch, glm::vec3(1, 0, 0)) : glm::quat(1, 0, 0, 0)) * rt.pose;
                    wrist += is_heavy(prop.kind) ? RAT_WRIST_PANEL : RAT_WRIST;
                    count++;
                }
                if (const int crane = crane_holding(sim, prop.id); crane >= 0) {
                    const Hoist& hoist = s.vehicles[crane].hoist;
                    const HoistRuntime& rt = sim->vehicles[crane].hoist;
                    Pull& pull = pulls[count++];
                    pull.at = prop.pos + prop.rot * rt.grip;
                    pull.target = hoist.tip;
                    pull.vel = (hoist.tip - rt.last_tip) / DT;
                    pull.rope = hoist.rope;
                    pull.limit = cable_force(s.vehicles[crane]) * DT;
                    pull.speed = std::max(pull.speed, 1.3f * lift_speed(s.vehicles[crane]));      // a fast winch must not outrun its load
                    pull.crane = crane;
                }
                if (taut) {                                       // ELE-04: the end of the cable
                    Pull& pull = pulls[count++];
                    pull.at = prop.pos + prop.rot * PLUG_TAIL;
                    pull.target = anchor;
                    pull.rope = length;
                    pull.limit = CABLE_PULL * DT;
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
                            const float wanted = stretch > 0.0f ? std::min(pull.speed, stretch * 0.2f / DT) : stretch / DT;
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
                        const float limit = is_heavy(prop.kind) ? 1.8f : 8.0f;
                        const glm::vec3 change = turn_towards(prop.rot, pose, 7.0f, limit) - spin;
                        const glm::mat3 inertia = glm::inverse(physics::body_inverse_inertia(&sim->world, b.handle));
                        physics::body_add_angular_impulse(&sim->world, b.handle, clamp_length(inertia * change, wrist * DT / 6.0f));
                    }
                }
                // the mobile crane feels its load
                for (int k = 0; k < count; k++)
                    if (pulls[k].crane >= 0)
                        physics::body_add_impulse_at(&sim->world, sim->vehicles[pulls[k].crane].body.body,
                                                     -pulls[k].total, pulls[k].target);
            }
            for (Player& p : s.players)
                if (!p.held) p.drag = 0.0f;
        }

        // Seats a panel if it is free and lined up with an open slot (ASM-02).
        bool try_snap(Sim* sim, Prop& prop) {
            if (prop.flags & (PropHeld | PropOnCrane)) return false;
            const std::array<int, 2> slots = snap_slots(sim->state, prop);
            return slots[0] >= 0 && sim_place_panel(sim, prop.id, slots[0], slots[1]);
        }

        // Lets go of everything: paws, levers, steering wheels.
        void drop_all(Sim* sim, int player) {
            release(sim, player, false);
            if (sim->state.players[player].vehicle != NOBODY) vehicle_leave(sim, player);
            if (sim->state.desk.user == player && sim->state.desk.signing <= 0.0f) {
                const int32_t contract = sim->state.desk.contract;
                sim->state.desk = Desk{};
                sim->state.desk.contract = contract;
            }
        }

        void respawn(Sim* sim, int player) {
            drop_all(sim, player);
            sim_teleport_player(sim, player, spawn_point(sim->state, player), 0.0f);
            Player& p = sim->state.players[player];
            p.knocked = 0.0f;
            p.dead = 0.0f;
            p.breath = 1.0f;
            p.smokes = Brand::None;
            p.sick = p.muddy = sim->players[player].smoked = 0.0f;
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
            p.smokes = Brand::None;
            p.sick = 0.0f;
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
            const uint16_t id = sim_spawn_prop(sim, kind, eye_of(p) + forward_of(p.yaw) * (kind == Kind::Lamp ? 0.3f : 0.8f),     // not inside the crate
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

        void mixer_place(Sim* sim) {
            sim->state.mixer = HandMixer{};
            sim->state.mixer.prop = sim_spawn_prop(sim, Kind::Mixer, base_of(sim->state).mixer + glm::vec3(0, 0.02f, 0));
        }

        void mixer_pour(Sim* sim, Mixer& m, glm::vec3 at) {
            emit(sim, Sound::Pour, at);
            if (--m.buckets_left == 0) m = Mixer{};
        }

        void fill_concrete(Sim* sim, Prop& bucket, Mixer& m, glm::vec3 at) {
            set_content(sim, bucket, Content::Concrete, m.quality);
            mixer_pour(sim, m, at);
        }

        glm::vec3 mold_at(const Sim* sim, int index) {
            const Prop* p = find_prop(sim->state, sim->state.molds[index].prop);
            return p ? p->pos : glm::vec3(0.0f);
        }

        bool mold_pour(Sim* sim, int index, float quality) {
            Mold& mold = sim->state.molds[index];
            if (mold.buckets >= buckets_for(mold) || mold.cure >= 1.0f) return false;
            mold.mix = (mold.mix * float(mold.buckets) + quality) / float(mold.buckets + 1);
            mold.buckets++;
            emit(sim, Sound::Pour, mold_at(sim, index));
            return true;
        }

        void demold(Sim* sim, int index) {
            Mold& m = sim->state.molds[index];
            int panels = 0;
            for (const Prop& p : sim->state.props) panels += is_panel(p.kind) && !(p.flags & PropSlotted);
            if (panels >= MAX_PANELS) { emit(sim, Sound::Buzzer, mold_at(sim, index)); return; }

            const Kind kind = m.type;
            const float quality = glm::clamp(m.mix * 0.8f + m.tamp - (m.rebar ? 0.0f : REBAR_PENALTY), 0.0f, 1.0f);
            // The tipping table stands walls up beside the mold. Slabs, and walls that have no room there
            // (the mold is on a truck, or something is in the way), come out lying flat above it. Stairs always stand.
            const Prop base = *find_prop(sim->state, m.prop);
            const bool stairs = kind == Kind::PanelStairs;
            const glm::vec3 beside = base.pos + base.rot * glm::vec3(stairs ? 2.75f : 1.75f, 0.0f, 0.0f);
            const float ground = ground_at(sim, beside.x, beside.z);
            const glm::vec3 along = base.rot * glm::vec3(0, 0, is_wide(kind) ? PANEL_PITCH / 2 : 0.0f);
            bool room = !is_slab(kind) && std::fabs(base.pos.y - ground) < 0.4f && (base.rot * Y_AXIS).y > 0.95f;
            for (float t : {-1.0f, 0.0f, 1.0f}) {
                const glm::vec3 at = beside + along * t;
                for (int k = 0; k < VEHICLES; k++) {
                    if (!sim->state.vehicles[k].model) continue;
                    const glm::vec3 near = vehicle_closest(sim->state.vehicles[k], at + glm::vec3(0, 1, 0));
                    room = room && glm::length(glm::vec2(near.x - at.x, near.z - at.z)) > (stairs ? 1.8f : 1.3f);
                }
                for (const Prop& p : sim->state.props)
                    if (is_heavy(p.kind) && p.id != base.id) room = room && glm::distance(p.pos, at) > (is_wide(p.kind) ? 3.0f : 1.8f) + (stairs ? 0.8f : 0.0f);
            }
            const float yaw = std::atan2((base.rot * glm::vec3(0, 0, 1)).z, (base.rot * glm::vec3(0, 0, 1)).x);
            const glm::vec3 pos = room ? glm::vec3(beside.x, ground + PANEL_H / 2 + 0.03f, beside.z)
                                       : base.pos + base.rot * glm::vec3(0, stairs ? 0.45f + STAIRS_MIDDLE : 0.62f, 0);
            const uint16_t id = sim_spawn_prop(sim, kind, pos, room ? yaw_quat(yaw) : base.rot * cast_pose(kind));
            find_prop(sim->state, id)->quality = quality;
            const Kind type = m.type;
            m = Mold{};
            m.type = type;
            m.prop = base.id;
            emit(sim, Sound::Clunk, pos);
        }

        void use(Sim* sim, int player) {
            Player& p = sim->state.players[player];
            const Interaction it = find_interaction(sim->state, player);
            switch (it.act) {
                case Act::TakeCement: dispense(sim, player, Kind::Cement); break;
                case Act::TakeSand: dispense(sim, player, Kind::Sand); break;
                case Act::TakeGravel: dispense(sim, player, Kind::Gravel); break;
                case Act::TakeRebar: dispense(sim, player, Kind::Rebar); break;
                case Act::FillWater:
                    set_content(sim, *find_prop(sim->state, p.held), Content::Water, 0.0f);
                    emit(sim, Sound::Splash, base_of(sim->state).tap);
                    break;
                case Act::StartMixer: {
                    Mixer& m = drum_of(sim->state, it.index);
                    m.state = MixerState::Mixing;
                    m.progress = 0.0f;
                    emit(sim, Sound::Clunk, p.pos);
                    break;
                }
                case Act::FillConcrete:
                    fill_concrete(sim, *find_prop(sim->state, p.held), drum_of(sim->state, it.index), p.pos);
                    break;
                case Act::Drive: vehicle_enter(sim, player, it.index); break;
                case Act::MoldType: {
                    Mold& m = sim->state.molds[it.index];
                    m.type = next_cast(m.type);
                    emit(sim, Sound::Click, mold_at(sim, it.index));
                    break;
                }
                case Act::Computer: desk_sit(sim, player); break;
                case Act::LockedDoor: emit(sim, Sound::Buzzer, BUREAU_DOOR); break;
                case Act::Demold: demold(sim, it.index); break;
                case Act::Scoop: scoop(sim, player); break;
                case Act::TakeLamp: dispense(sim, player, Kind::Lamp); break;
                case Act::TakeCable: cable_take(sim, player, it.index); break;
                case Act::PlugIn:
                case Act::WindUp: cable_use(sim, player, it.index); break;
                case Act::MainSwitch: power_switch(sim); break;
                case Act::Feed: cable_feed(sim, player, it.index); break;
                case Act::Drill: break;              // held, see stations()
                case Act::Cigarette:
                    p.smokes = Brand(it.index);
                    p.burns = CIGARETTE_SECONDS;
                    emit(sim, Sound::Clunk, p.pos);
                    sim->players[player].smoked += 1.0f;
                    if (sim->players[player].smoked > SMOKE_LIMIT && p.sick <= 0.0f) p.sick = SICK_SECONDS;
                    break;
                case Act::Steam:
                case Act::None: break;
            }
        }

        // PRD-12: inside the debris container, whose far end slopes outwards. Panels do not fit: being laid on it
        // or against it is enough.
        bool in_container(const Prop& p, glm::vec3 scrap) {
            const glm::vec3 d = p.pos - scrap;
            if (is_panel(p.kind)) return std::fabs(d.x) < 2.3f && std::fabs(d.z) < 1.6f && d.y < 2.7f;
            return d.x > -1.5f && d.x < 1.05f + 0.56f * d.y && std::fabs(d.z) < 0.82f && d.y > 0.0f && d.y < 1.3f;
        }

        bool comes_home(Kind k) { return is_tool(k) || rolls(k); }

        // Things that end up in a drum, a mold or the scrap bin, or that leave the yard.
        void zones(Sim* sim) {
            std::vector<uint16_t> gone;
            const glm::vec3 scrap = base_of(sim->state).scrap;
            for (size_t i = 0; i < sim->state.props.size(); i++) {
                Prop& prop = sim->state.props[i];
                if (prop.flags & PropSlotted) continue;
                const bool held = prop.flags & PropHeld;
                const Body& b = sim->bodies[prop.id];

                // out of the world or at the bottom of the river
                const float ground = ground_at(sim, prop.pos.x, prop.pos.z);
                const bool sunk = prop.pos.y < WATER_LEVEL - 0.4f && ground < WATER_LEVEL;
                if (std::fabs(prop.pos.x) > WORLD_HALF || std::fabs(prop.pos.z) > WORLD_HALF || prop.pos.y < ground - 1.0f || (sunk && !held)) {
                    if (prop.kind == Kind::Mixer) sim->state.mixer.drum = Mixer{};
                    if (comes_home(prop.kind)) { if (!hang(sim, prop, 1e9f)) sim_move_prop(sim, prop.id, b.home); }
                    else gone.push_back(prop.id);
                    continue;
                }
                if (!held && !rolls(prop.kind) && in_container(prop, scrap)) {
                    emit(sim, Sound::Clunk, scrap);
                    if (is_tool(prop.kind)) {
                        if (prop.content != Content::Empty) set_content(sim, prop, Content::Empty, 0.0f);
                        if (!hang(sim, prop, 1e9f)) sim_move_prop(sim, prop.id, b.home);
                    } else {
                        gone.push_back(prop.id);
                    }
                    continue;
                }

                // VEH-03: the hopper of a cement truck
                bool consumed = false, taken = false;
                for (Vehicle& v : sim->state.vehicles)
                    taken = taken || (v.model && v.kind == VehicleKind::Truck && glm::distance(prop.pos, hopper(v)) < HOPPER_RADIUS && mixer_take(sim, v.mixer, drum_capacity(v), prop, hopper(v), &consumed));
                if (taken) {
                    if (consumed) gone.push_back(prop.id);
                    continue;
                }
                const Prop* small = find_prop(sim->state, sim->state.mixer.prop);       // PRD-17
                if (small && glm::distance(prop.pos, mixer_mouth(*small)) < MIXER_RADIUS && mixer_take(sim, sim->state.mixer.drum, MIXER_CAPACITY, prop, mixer_mouth(*small), &consumed)) {
                    if (consumed) gone.push_back(prop.id);
                    continue;
                }
                if (tub_take(sim, prop, &consumed)) {           // ASM-11
                    if (consumed) gone.push_back(prop.id);
                    continue;
                }
                // PRD-07 / PRD-08 molds
                for (int m = 0; m < MOLDS; m++) {
                    Mold& mold = sim->state.molds[m];
                    const Prop* tray = find_prop(sim->state, mold.prop);
                    if (!tray || mold.cure >= 1.0f || !over_mold(*tray, prop.pos, 1.3f)) continue;
                    if (prop.kind == Kind::Rebar && !mold.rebar && mold.buckets == 0) {
                        mold.rebar = true;
                        emit(sim, Sound::Clunk, mold_at(sim, m));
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

        // Heavy things kill (DTH-01/02), light ones flatten rats (MOV-06).
        void impacts(Sim* sim) {
            GameState& s = sim->state;
            for (const Prop& prop : s.props) {
                if (prop.flags & PropSlotted) continue;
                Body& b = sim->bodies[prop.id];
                b.thrown_time = std::max(0.0f, b.thrown_time - DT);
                glm::vec3 v, w;
                physics::body_get_velocity(&sim->world, b.handle, &v, &w);
                const float speed = glm::length(v);
                if (b.mass < 4.0f || speed + glm::length(w) * 1.5f < KILL_SPEED) continue;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = s.players[i];
                    if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY || p.held == prop.id) continue;
                    if (glm::distance(p.pos, prop.pos) > (is_wide(prop.kind) ? 4.2f : 2.8f) || (b.thrown_time > 0.0f && b.thrown_by == i)) continue;
                    const glm::vec3 at = closest_point(prop, p.pos);
                    const float hit = hit_speed(sim, i, at, physics::body_point_velocity(&sim->world, b.handle, at));
                    if ((b.mass >= KILL_MASS && hit > KILL_SPEED * ((prop.flags & PropHeld) ? 1.5f : 1.0f)) || (b.mass >= KILL_LIGHT_MASS && hit > KILL_LIGHT_SPEED))
                        kill(sim, i, Death::Crushed);
                    else if (hit > KNOCK_SPEED) knock(sim, i);
                }
            }
            for (int k = 0; k < VEHICLES; k++) {
                const Vehicle& v = s.vehicles[k];
                if (!v.model) continue;
                const uint32_t body = sim->vehicles[k].body.body;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = s.players[i];
                    if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY || glm::distance(p.pos, v.pos) > 5.5f) continue;
                    const glm::vec3 at = vehicle_closest(v, p.pos);
                    if (hit_speed(sim, i, at, physics::body_point_velocity(&sim->world, body, at)) > KILL_SPEED) kill(sim, i, Death::RunOver);
                    else if (v.kind == VehicleKind::Digger && v.driver != NOBODY) {
                        const glm::vec3 scoop = bucket_at(v);
                        const glm::vec3 edge = scoop + clamp_length(p.pos - scoop, 0.4f);
                        if (hit_speed(sim, i, edge, sim->vehicles[k].scoop_vel) > KILL_SPEED) kill(sim, i, Death::Crushed);
                    }
                }
            }
        }

        void stations(Sim* sim) {
            GameState& s = sim->state;
            std::fill(std::begin(s.steam), std::end(s.steam), false);
            for (int i = 0; i < MAX_PLAYERS; i++) {
                Player& p = s.players[i];
                p.flags &= uint8_t(~PlayerUsing);
                Prop* drill = p.active ? find_prop(s, p.held) : nullptr;
                if (drill && drill->kind != Kind::Drill) drill = nullptr;
                if (drill && !(sim->players[i].input.buttons & BtnUse)) drill->quality = 0.0f;
                if (!p.active || !(sim->players[i].input.buttons & BtnUse)) continue;
                const Interaction it = find_interaction(s, i);
                if (it.act == Act::Steam) { s.steam[it.index] = true; p.flags |= PlayerUsing; }
                if (it.act == Act::Drill && drill_run(sim, i)) p.flags |= PlayerUsing;
            }

            if (const Prop* small = find_prop(s, s.mixer.prop)) {
                Mixer& drum = s.mixer.drum;
                int inside = drum.buckets_left;
                for (uint8_t n : drum.count) inside += n;
                if (inside && (small->rot * Y_AXIS).y < MOLD_SPILL) {          // knocked over: it all runs out
                    drum = Mixer{};
                    emit(sim, Sound::Splash, small->pos);
                }
                mixer_turn(sim, drum, MIXER_SPEED, small->pos);
            }
            for (int m = 0; m < MOLDS; m++) {
                Mold& mold = s.molds[m];
                const Prop* tray = find_prop(s, mold.prop);
                if (tray && mold.buckets > 0 && mold.cure < 1.0f && (tray->rot * Y_AXIS).y < MOLD_SPILL) {
                    // PRD-13: tipped over while wet
                    const Kind type = mold.type;
                    mold = Mold{};
                    mold.type = type;
                    mold.prop = tray->id;
                    emit(sim, Sound::Splash, tray->pos);
                }
                if (mold.buckets < buckets_for(mold) || mold.cure >= 1.0f) continue;
                mold.cure += DT / CURE_SECONDS * (s.steam[m] ? STEAM_MULTIPLIER : 1.0f);
                if (mold.cure >= 1.0f) {
                    mold.cure = 1.0f;
                    emit(sim, Sound::Ding, mold_at(sim, m));
                }
            }
        }

        void tamp(Sim* sim, glm::vec3 at) {
            for (int m = 0; m < MOLDS; m++) {
                Mold& mold = sim->state.molds[m];
                const Prop* tray = find_prop(sim->state, mold.prop);
                if (!tray || !over_mold(*tray, at, 1.35f)) continue;
                if (mold.buckets == 0 || mold.cure >= 1.0f || mold.mix < MIX_MIN_QUALITY) continue;
                mold.tamp = std::min(TAMP_MAX, mold.tamp + TAMP_PER_JUMP);
                emit(sim, Sound::Tamp, at);
            }
        }

        // Water and the running drum (DTH-04, DTH-05).
        void hazards(Sim* sim) {
            for (int i = 0; i < MAX_PLAYERS; i++) {
                Player& p = sim->state.players[i];
                if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY) continue;
                const bool under = eye_of(p).y < WATER_LEVEL && ground_at(sim, p.pos.x, p.pos.z) < WATER_LEVEL;
                p.breath = glm::clamp(p.breath + (under ? -DT / DROWN_SECONDS : DT), 0.0f, 1.0f);
                if (p.breath <= 0.0f) kill(sim, i, Death::Drowned);
                for (const Vehicle& v : sim->state.vehicles) {
                    if (!v.model || v.kind != VehicleKind::Truck || v.mixer.state != MixerState::Mixing) continue;
                    const glm::vec3 d = p.pos - hopper(v);
                    if (std::fabs(d.x) < 0.45f && std::fabs(d.z) < 0.45f && std::fabs(d.y) < 0.9f) kill(sim, i, Death::Mixed);
                }
            }
        }

        void contract_tick(Sim* sim) {
            ContractState& st = sim->state.contract;
            const Contract& c = contract_of(sim->state);
            if (st.done) { st.home = std::max(0.0f, st.home - DT); return; }
            if (st.time < 4096.0f) st.time += DT;
            else if ((sim->clock += DT) >= 0.25f) { st.time += 0.25f; sim->clock -= 0.25f; }      // hours later a float has no room for a sixtieth of a second
            int placed = 0;
            bool complete = !c.slots.empty();
            float quality = 0.0f;
            for (const SlotState& slot : sim->state.slots) complete = complete && slot.prop && slot.mortared;
            for (const Prop& p : sim->state.props) {
                if (!(p.flags & PropSlotted)) continue;
                const int fills = is_wide(p.kind) ? 2 : 1;
                quality += p.quality * float(fills);
                placed += fills;
            }
            complete = complete && lamps_lit(sim->state) == int(c.lamps.size());        // ELE-06
            st.quality = placed ? quality / float(placed) : 0.0f;
            if (complete && c.deadline > 0.0f) {
                st.done = true;
                score(c, &st);
                st.home = RETURN_SECONDS;
                Ledger& book = sim->state.ledger;
                book.bulbles += st.pay;
                if (is_generated(st.id)) book.orders++;
                else { uint8_t& best = book.stars[by_hand(st.id)]; best = std::max(best, uint8_t(st.stars + 1)); }
                book.board = next_board(book.board);           // CON-09: new telegrams wait in the bureau
                emit(sim, Sound::Fanfare, c.site);
            }
        }

        void sync_props(Sim* sim) {
            for (Prop& prop : sim->state.props) {
                if (prop.flags & PropSlotted) continue;
                physics::body_get_transform(&sim->world, sim->bodies[prop.id].handle, &prop.pos, &prop.rot);
            }
        }
    }

    namespace {
        void place_player(Sim* sim, int i) {
            PlayerRuntime& rt = sim->players[i];
            Player& p = sim->state.players[i];
            p.pos = spawn_point(sim->state, i);
            physics::character_create(&sim->world, &rt.character, p.pos, RAT_RADIUS, RAT_HEIGHT);
            physics::character_set_strength(&rt.character, 120.0f);
        }

        constexpr int WIDE_PLACE = 1;
    }

    namespace detail {
        bool level_open(Sim* sim, int level) {
            if (!physics::world_create(&sim->world, physics::WorldConfig{{0.0f, -9.81f, 0.0f}, 4096})) return false;
            GameState& s = sim->state;
            if (level >= 0 && !contract_exists(level)) level = 0;
            s.bureau = level < 0;
            s.contract.id = std::max(0, level);
            build_level(&sim->world, level_of(s));
            if (s.bureau) {
                // the cursor stays on the last contract if that is still on offer
                const std::vector<int> list = offers_in(s.ledger, contract_at(s.desk.contract).category);
                const int same = by_hand(s.desk.contract);
                if (std::find(list.begin(), list.end(), s.desk.contract) == list.end()) {
                    // one written by hand is still there, but in another world now
                    const auto moved = std::find_if(list.begin(), list.end(), [&](int id) { return same >= 0 && by_hand(id) == same; });
                    s.desk.contract = moved == list.end() ? list.front() : *moved;
                }
                return true;
            }

            physics::world_set_impact_speed(&sim->world, BREAK_MIN_SPEED);
            const Contract& c = contract_of(s);
            const Base& base = base_of(s);
            s.slots.assign(c.slots.size(), SlotState{});
            clamp_loadout(&s.loadout, c);
            const Kind types[MOLDS] = {Kind::PanelWall, Kind::PanelSlab, Kind::PanelWindow, Kind::PanelDoor};
            for (int i = 0; i < s.loadout.molds; i++) {
                // the wide mold needs the second place, which has room on both sides (LOAD-04)
                const int home = s.loadout.wide && i >= WIDE_PLACE ? i + 1 : i;
                s.molds[i].type = types[i];
                s.molds[i].prop = sim_spawn_prop(sim, Kind::Mold, base.mold_home[home] + glm::vec3(0, 0.02f, 0));
            }
            if (s.loadout.wide) {
                Mold& m = s.molds[s.loadout.molds];
                m.type = Kind::PanelSlab2;
                m.prop = sim_spawn_prop(sim, Kind::MoldWide, base.mold_home[WIDE_PLACE] + glm::vec3(0, 0.02f, 0));
            }
            vehicles_create(sim);
            mixer_place(sim);
            for (int i = 0; i < s.loadout.buckets; i++)
                sim_spawn_prop(sim, Kind::Bucket, bucket_spot(base, i));
            for (int i = 0; i < s.loadout.trowels; i++)
                hang(sim, *find_prop(sim->state, sim_spawn_prop(sim, Kind::Trowel, hook_at(base, i))), 0.1f);
            tub_fill(sim);
            if (!c.lamps.empty()) sim_spawn_prop(sim, Kind::Drill, drill_spot(c), yaw_quat(power_place(c).yaw));
            return true;
        }

    }

    namespace {
        void level_close(Sim* sim) {
            if (!sim->world.impl) return;
            for (int i = 0; i < MAX_PLAYERS; i++) physics::character_destroy(&sim->world, &sim->players[i].character);
            vehicles_destroy(sim);
            physics::world_destroy(&sim->world);
            sim->bodies.clear();
        }
    }

    bool sim_create(Sim* sim, int level, const Loadout& loadout) {
        sim->state = GameState{};
        sim->state.loadout = loadout;
        return level_open(sim, level);
    }

    void sim_destroy(Sim* sim) {
        level_close(sim);
        sim->state = GameState{};
        sim->next_id = 1;
    }

    bool sim_load(Sim* sim, int level) {
        level_close(sim);
        GameState fresh;
        fresh.ledger = sim->state.ledger;
        if (level != BUREAU) fresh.loadout = sim->state.loadout;
        // sounds and thing numbers count on: clients tell old from new by them
        fresh.event_seq = sim->state.event_seq;
        std::copy(std::begin(sim->state.events), std::end(sim->state.events), fresh.events);
        fresh.desk.contract = sim->state.bureau ? sim->state.desk.contract : sim->state.contract.id;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            const Player& old = sim->state.players[i];
            Player& p = fresh.players[i];
            p.active = old.active;
            std::copy(std::begin(old.name), std::end(old.name), p.name);
            p.yaw = old.yaw;
        }
        sim->state = std::move(fresh);
        if (!level_open(sim, level)) return false;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            PlayerRuntime& rt = sim->players[i];
            PlayerRuntime kept;
            kept.input = rt.input;
            std::copy(std::begin(rt.seen), std::end(rt.seen), kept.seen);
            rt = kept;
            if (sim->state.players[i].active) place_player(sim, i);
        }
        return true;
    }

    int sim_add_player(Sim* sim, const char* name) {
        for (int i = 0; i < MAX_PLAYERS; i++) {
            Player& p = sim->state.players[i];
            if (p.active) continue;
            p = Player{};
            p.active = true;
            std::snprintf(p.name, sizeof(p.name), "%s", name && name[0] ? name : "Comrade");
            sim->players[i] = PlayerRuntime{};
            place_player(sim, i);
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
            p.muddy = std::max(0.0f, p.muddy - DT);
            rt.flung = std::max(0.0f, rt.flung - DT);
            p.burns = p.smokes == Brand::None ? 0.0f : std::max(0.0f, p.burns - DT);
            if (p.burns <= 0.0f || p.breath < 1.0f) p.smokes = Brand::None;       // burnt down, or under water
            rt.smoked = std::max(0.0f, rt.smoked - DT / SMOKE_FADE);
            if (p.sick > 0.0f) {                                                  // SIT-03: coughs at once, then again and again
                const float before = SICK_SECONDS - p.sick;
                if (std::floor(before / COUGH_EVERY) != std::floor((before - DT) / COUGH_EVERY)) emit(sim, Sound::Cough, p.pos);
                p.sick = std::max(0.0f, p.sick - DT);
            }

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

            if (p.knocked <= 0.0f && p.dead <= 0.0f) {
                if (p.vehicle != NOBODY) {
                    vehicle_operate(sim, i, in, pressed);
                } else if (s.desk.user == i) {
                    desk_operate(sim, i, in, pressed);
                } else {
                    if (pressed[PressGrab]) {
                        if (p.held) {
                            const uint16_t id = p.held;
                            release(sim, i, false);
                            Prop* prop = find_prop(s, id);
                            if (prop && !(prop->flags & PropHeld) && !try_snap(sim, *prop) && hang(sim, *prop, HOOK_REACH)) emit(sim, Sound::Clunk, prop->pos);
                        } else {
                            glm::vec3 grip;
                            if (const uint16_t id = find_grab_target(s, i, &grip)) grab(sim, i, id, grip);
                        }
                    }
                    const bool plug = p.held && cable_of(s, p.held);               // ELE-09
                    if (pressed[PressThrow] && plug) cable_pin(sim, i);
                    else if (pressed[PressThrow] && p.held && !fling(sim, i)) release(sim, i, true);
                    if (pressed[PressRotate] && plug) cable_unpin(sim, i);
                    else if (pressed[PressRotate] && !p.held) {
                        if (const Interaction at = find_interaction(s, i); at.act == Act::TakeCable && at.index >= 0) cable_unplug(sim, i, at.index);
                    } else if (pressed[PressRotate] && p.held) rt.pose = glm::angleAxis(glm::half_pi<float>(), Y_AXIS) * rt.pose;
                    if (pressed[PressUse]) use(sim, i);
                }
            }

            if (p.vehicle != NOBODY) continue;                     // sits in a cab
            const Prop* held = find_prop(s, p.held);
            const float speed = carry_speed(p);
            const bool frozen = p.dead > 0.0f || p.knocked > 0.0f || s.desk.user == i;
            const uint32_t ignore = held ? sim->bodies[held->id].handle : physics::INVALID_BODY;
            const bool landed = rat_move(&sim->world, &rt.character, &rt.motion, world_of(sim->state), in, frozen, speed, DT, ignore, &p.vel);
            p.pos = physics::character_position(&sim->world, &rt.character);
            if (physics::character_grounded(&rt.character)) p.flags |= PlayerGrounded;
            else p.flags &= uint8_t(~PlayerGrounded);
            if (landed) {
                tamp(sim, p.pos);
                if (rt.motion.impact > FALL_KILL) kill(sim, i, Death::Fell);
            }
        }

        if (s.bureau) {
            for (int i = 0; i < MAX_PLAYERS; i++) {
                if (s.desk.user == i) s.players[i].flags |= PlayerUsing;       // types
                else s.players[i].flags &= uint8_t(~PlayerUsing);
            }
            if (const int next = bureau_tick(sim); next != NO_LEVEL) sim_load(sim, next);
            return;
        }

        vehicles_before_step(sim);
        const auto cranes = [&](void (*step)(Sim*, int)) {
            for (int k = 0; k < VEHICLES; k++) if (s.vehicles[k].model && is_crane(s.vehicles[k].kind)) step(sim, k);
        };
        cranes(hoist_before_step);
        apply_pulls(sim);
        physics::world_step(&sim->world, DT);
        sync_props(sim);
        vehicles_after_step(sim);
        cranes(hoist_after_step);

        stations(sim);
        zones(sim);
        mortar_tick(sim);
        damage(sim);
        power_tick(sim);
        impacts(sim);
        hazards(sim);
        // panels that come to rest inside their slot seat themselves
        for (Prop& prop : s.props) {
            if (!is_panel(prop.kind) || (prop.flags & (PropSlotted | PropHeld | PropOnCrane)) || sim->bodies[prop.id].fallen) continue;
            glm::vec3 v;
            physics::body_get_velocity(&sim->world, sim->bodies[prop.id].handle, &v, nullptr);
            if (glm::length(v) < 0.4f) try_snap(sim, prop);
        }
        contract_tick(sim);
        if (s.contract.done && s.contract.home <= 0.0f) sim_load(sim, BUREAU);      // CON-08
    }

    uint16_t sim_spawn_prop(Sim* sim, Kind kind, glm::vec3 pos, glm::quat rot) {
        Prop prop;
        do { prop.id = sim->next_id++; } while (prop.id == 0 || sim->bodies.contains(prop.id));
        prop.kind = kind;
        prop.pos = pos;
        prop.rot = rot;
        add_prop(sim, prop, pos);
        return prop.id;
    }

    void sim_move_prop(Sim* sim, uint16_t id, glm::vec3 pos, glm::quat rot) {
        Prop* prop = find_prop(sim->state, id);
        if (!prop) return;
        prop->pos = pos;
        prop->rot = rot;
        if (prop->flags & PropHung) {
            prop->flags &= uint8_t(~PropHung);
            rebuild_body(sim, *prop);
        }
        const uint32_t h = sim->bodies[id].handle;
        physics::body_set_transform(&sim->world, h, pos, rot);
        physics::body_set_velocity(&sim->world, h, glm::vec3(0.0f));
        physics::body_set_angular_velocity(&sim->world, h, glm::vec3(0.0f));
    }

    void sim_remove_prop(Sim* sim, uint16_t id) {
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (sim->state.players[i].held == id) sim->state.players[i].held = 0;
        if (const int crane = crane_holding(sim, id); crane >= 0) sim->state.vehicles[crane].hoist.attached = 0;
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

    bool sim_place_panel(Sim* sim, uint16_t id, int slot, int second) {
        Prop* prop = find_prop(sim->state, id);
        const Contract& c = contract_of(sim->state);
        const auto free = [&](int i) { return i >= 0 && i < int(c.slots.size()) && !sim->state.slots[size_t(i)].prop; };
        if (!prop || !free(slot)) return false;
        if (c.slots[size_t(slot)].kind != narrow(prop->kind)) return false;
        const glm::vec3 axis = yaw_quat(c.slots[size_t(slot)].yaw) * glm::vec3(1, 0, 0);
        if (is_wide(prop->kind)) {
            if (second < 0) second = next_slot(c, slot, axis);
            if (!free(second) || second == slot || c.slots[size_t(second)].kind != c.slots[size_t(slot)].kind) return false;
        }
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (sim->state.players[i].held == id) sim->state.players[i].held = 0;
        if (const int crane = crane_holding(sim, id); crane >= 0) sim->state.vehicles[crane].hoist.attached = 0;
        prop->flags = PropSlotted;
        if (!is_wide(prop->kind)) second = -1;
        const Seat seat = seat_of(c, slot, second);
        prop->pos = seat.pos;
        prop->rot = seat.rot;
        if (second >= 0) sim->state.slots[size_t(second)] = {id, false};
        rebuild_body(sim, *prop);
        sim->state.slots[size_t(slot)] = {id, false};
        emit(sim, Sound::Clunk, prop->pos);
        return true;
    }
}
