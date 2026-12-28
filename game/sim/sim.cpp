#include "sim.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>

namespace rats {
    using namespace tune;

    namespace {
        constexpr float DT = physics::DPTS;
        constexpr float KNOCK_SPEED = 5.5f;
        constexpr float KNOCK_TIME = 1.5f;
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
                const float aim = p.pitch - LEVEL_PITCH;
                const glm::vec3 dir(std::sin(p.yaw) * std::cos(aim), std::sin(aim) + 0.25f,
                                    -std::cos(p.yaw) * std::cos(aim));
                // heavy things barely budge
                const float speed = THROW_SPEED * std::min(1.0f, 14.0f / b.mass);
                physics::body_set_velocity(&sim->world, b.handle, glm::normalize(dir) * speed);
                b.thrown_by = uint8_t(player);
                b.thrown_time = 0.5f;
                emit(sim, Sound::Throw, p.pos);
            }
        }

        void grab(Sim* sim, int player, uint16_t id) {
            Player& p = sim->state.players[player];
            PlayerRuntime& rt = sim->players[player];
            Prop* prop = find_prop(sim->state, id);
            if (!prop) return;
            p.held = id;
            prop->flags |= PropHeld;
            rt.turn = 0;
            rt.grip = glm::vec3(0.0f);
            if (is_panel(prop->kind)) {
                const glm::vec3 local = glm::inverse(prop->rot) * (p.pos - prop->pos);
                if (prop->kind == Kind::PanelSlab) rt.grip = {glm::clamp(local.x, -1.0f, 1.0f), 0.0f, glm::clamp(local.z, -1.0f, 1.0f)};
                else rt.grip = {glm::clamp(local.x, -1.0f, 1.0f), -0.5f, 0.0f};
                // keep the panel facing the way it already does, in quarter turns relative to the rat
                const glm::vec3 side = prop->rot * glm::vec3(1, 0, 0);
                const float panel_yaw = std::atan2(side.z, side.x);
                rt.turn = int(std::lround((panel_yaw - p.yaw) / glm::half_pi<float>())) & 3;
            }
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

        // Every holder pulls with a limited force (MOV-04): light things fly to the paws, a panel needs friends.
        void apply_carry(Sim* sim) {
            for (Prop& prop : sim->state.props) {
                if (!(prop.flags & PropHeld)) continue;
                const Body& b = sim->bodies[prop.id];
                const int n = holders(sim, prop.id);
                if (n == 0) { prop.flags &= uint8_t(~PropHeld); continue; }
                const float share = b.mass / float(n);
                bool first = true;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = sim->state.players[i];
                    PlayerRuntime& rt = sim->players[i];
                    if (!p.active || p.held != prop.id) continue;
                    const glm::vec3 half = prop_half_extents(prop.kind);
                    const float away = is_panel(prop.kind) ? 0.9f : 0.45f + std::min(half.x, half.z);
                    const float lift = glm::clamp(std::sin(p.pitch - LEVEL_PITCH) * 1.6f, -0.45f, 1.0f);
                    const glm::vec3 target = p.pos + forward_of(p.yaw) * away + glm::vec3(0, 0.35f + lift, 0);
                    const glm::vec3 grip = prop.pos + prop.rot * rt.grip;
                    if (glm::distance(grip, p.pos) > 3.2f) { release(sim, i, false); continue; }

                    const glm::vec3 wanted = clamp_length((target - grip) * 8.0f, 5.0f);
                    const glm::vec3 actual = physics::body_point_velocity(&sim->world, b.handle, grip);
                    glm::vec3 force = (wanted - actual) * share * 12.0f + glm::vec3(0, share * 9.81f, 0);
                    force = clamp_length(force, RAT_CARRY_FORCE);
                    physics::body_add_force_at(&sim->world, b.handle, force, prop.pos);

                    if (first) {
                        first = false;
                        glm::quat rot = yaw_quat(p.yaw + float(rt.turn) * glm::half_pi<float>());
                        const float strength = std::min(1.0f, float(n) * RAT_CARRY_FORCE / (b.mass * 9.81f));
                        physics::body_set_angular_velocity(&sim->world, b.handle,
                                                           turn_towards(prop.rot, rot, 7.0f, 7.0f) * strength);
                    }
                }
            }
        }

        // Seats a panel if it is free and lined up with an open slot (ASM-02).
        bool try_snap(Sim* sim, Prop& prop) {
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

        void detach_crane(Sim* sim) {
            Crane& c = sim->state.crane;
            Prop* prop = find_prop(sim->state, c.attached);
            c.attached = 0;
            if (!prop) return;
            prop->flags &= uint8_t(~PropOnCrane);
            physics::body_set_velocity(&sim->world, sim->bodies[prop->id].handle, glm::vec3(0.0f));
            physics::body_set_angular_velocity(&sim->world, sim->bodies[prop->id].handle, glm::vec3(0.0f));
            emit(sim, Sound::Click, prop->pos);
            try_snap(sim, *prop);
        }

        void crane_grab(Sim* sim) {
            Crane& c = sim->state.crane;
            uint16_t best = 0;
            float best_d = CRANE_GRAB_RADIUS;
            for (const Prop& prop : sim->state.props) {
                if (!is_panel(prop.kind) || (prop.flags & PropSlotted)) continue;
                const float d = glm::distance(closest_point(prop, c.hook), c.hook);
                if (d < best_d) { best_d = d; best = prop.id; }
            }
            Prop* prop = find_prop(sim->state, best);
            if (!prop) { emit(sim, Sound::Buzzer, c.hook); return; }
            for (int i = 0; i < MAX_PLAYERS; i++)
                if (sim->state.players[i].held == best) release(sim, i, false);
            c.attached = best;
            prop->flags |= PropOnCrane;
            const glm::vec3 side = prop->rot * glm::vec3(1, 0, 0);
            c.turn = uint8_t(int(std::lround(std::atan2(side.z, side.x) / glm::half_pi<float>())) & 3);
            emit(sim, Sound::Clunk, c.hook);
        }

        void operate_crane(Sim* sim, const PlayerInput& in) {
            Crane& c = sim->state.crane;
            const glm::vec3 fwd = forward_of(in.yaw);
            const glm::vec3 right(std::cos(in.yaw), 0.0f, std::sin(in.yaw));
            c.hook += (fwd * glm::clamp(in.move_y, -1.0f, 1.0f) + right * glm::clamp(in.move_x, -1.0f, 1.0f)) * CRANE_SPEED * DT;
            if (in.buttons & BtnJump) c.hook.y += CRANE_LIFT_SPEED * DT;
            if (in.buttons & BtnDown) c.hook.y -= CRANE_LIFT_SPEED * DT;
            c.hook.x = glm::clamp(c.hook.x, yard::CRANE.x - yard::CRANE_HALF_X, yard::CRANE.x + yard::CRANE_HALF_X);
            c.hook.z = glm::clamp(c.hook.z, yard::CRANE.z - yard::CRANE_HALF_Z, yard::CRANE.z + yard::CRANE_HALF_Z);
            c.hook.y = glm::clamp(c.hook.y, CRANE_HOOK_MIN, CRANE_HOOK_MAX);
        }

        void drive_crane_load(Sim* sim) {
            Crane& c = sim->state.crane;
            Prop* prop = find_prop(sim->state, c.attached);
            if (!prop) { c.attached = 0; return; }
            const Body& b = sim->bodies[prop->id];
            const float below = prop_half_extents(prop->kind).y + 0.25f;
            const glm::vec3 target = c.hook - glm::vec3(0, below, 0);
            if (glm::distance(target, prop->pos) > 3.5f) { detach_crane(sim); return; }
            glm::vec3 v = clamp_length((target - prop->pos) * 6.0f, 4.0f);
            v.y += 9.81f * DT;
            physics::body_set_velocity(&sim->world, b.handle, v);
            const glm::quat wanted = yaw_quat(float(c.turn) * glm::half_pi<float>());
            physics::body_set_angular_velocity(&sim->world, b.handle, turn_towards(prop->rot, wanted, 5.0f, 4.0f));
        }

        void leave_crane(Sim* sim, int player) {
            sim->state.crane.operator_player = NOBODY;
            sim->state.players[player].flags &= uint8_t(~PlayerCrane);
        }

        void respawn(Sim* sim, int player) {
            release(sim, player, false);
            if (sim->state.crane.operator_player == player) leave_crane(sim, player);
            const glm::vec3 at = yard::SPAWN + glm::vec3(float(player) * 1.0f - 1.5f, 0.0f, 0.0f);
            sim_teleport_player(sim, player, at, 0.0f);
            sim->state.players[player].knocked = 0.0f;
        }

        int count_kind(const Sim* sim, Kind k) {
            int n = 0;
            for (const Prop& p : sim->state.props) n += p.kind == k;
            return n;
        }

        void dispense(Sim* sim, int player, Kind kind) {
            Player& p = sim->state.players[player];
            if (count_kind(sim, kind) >= ITEMS_PER_KIND) { emit(sim, Sound::Buzzer, p.pos); return; }
            const uint16_t id = sim_spawn_prop(sim, kind, p.pos + forward_of(p.yaw) * 0.8f + glm::vec3(0, 0.6f, 0),
                                               yaw_quat(p.yaw));
            grab(sim, player, id);
        }

        void fill_concrete(Sim* sim, Prop& bucket) {
            Mixer& m = sim->state.mixer;
            set_content(sim, bucket, Content::Concrete, m.quality);
            emit(sim, Sound::Pour, yard::SPOUT);
            if (--m.buckets_left == 0) m = Mixer{};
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
                case Act::StartMixer:
                    sim->state.mixer.state = MixerState::Mixing;
                    sim->state.mixer.progress = 0.0f;
                    emit(sim, Sound::Clunk, yard::LEVER);
                    break;
                case Act::FillConcrete: fill_concrete(sim, *find_prop(sim->state, p.held)); break;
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
                if (prop.flags & (PropSlotted | PropOnCrane)) continue;
                const bool held = prop.flags & PropHeld;
                const Body& b = sim->bodies[prop.id];

                if (std::fabs(prop.pos.x) > YARD_HALF + 1 || std::fabs(prop.pos.z) > YARD_HALF + 1 || prop.pos.y < -3.0f) {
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

                // PRD-01 mixer intake
                Mixer& mix = sim->state.mixer;
                int total = 0;
                for (int k = 0; k < IngCount; k++) total += mix.count[k];
                if (mix.state == MixerState::Loading && total < MIXER_CAPACITY && in_zone(prop, yard::MIXER, 0.95f, 0.6f, 2.8f)) {
                    int ing = -1;
                    if (prop.kind == Kind::Cement) ing = IngCement;
                    else if (prop.kind == Kind::Sand) ing = IngSand;
                    else if (prop.kind == Kind::Gravel) ing = IngGravel;
                    else if (prop.kind == Kind::Bucket && prop.content == Content::Water) ing = IngWater;
                    if (ing >= 0) {
                        mix.count[ing]++;
                        emit(sim, Sound::Splash, yard::MIXER);
                        if (prop.kind == Kind::Bucket) set_content(sim, prop, Content::Empty, 0.0f);
                        else gone.push_back(prop.id);
                        continue;
                    }
                }
                if (mix.state == MixerState::Ready && prop.kind == Kind::Bucket && prop.content == Content::Empty
                    && in_zone(prop, yard::SPOUT, 0.55f, 0.0f, 1.8f)) {
                    fill_concrete(sim, prop);
                    continue;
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
                    if (prop.kind == Kind::Bucket && prop.content == Content::Concrete && mold.buckets < BUCKETS_PER_PANEL) {
                        mold.mix = (mold.mix * float(mold.buckets) + prop.quality) / float(mold.buckets + 1);
                        mold.buckets++;
                        emit(sim, Sound::Pour, yard::MOLD[m]);
                        set_content(sim, prop, Content::Empty, 0.0f);
                        break;
                    }
                }
            }
            for (uint16_t id : gone) sim_remove_prop(sim, id);
        }

        // Flying things flatten rats (MOV-06) and shake unmortared panels out of their slots (ASM-05).
        void impacts(Sim* sim) {
            struct Missile { uint16_t id; glm::vec3 vel; };
            std::vector<Missile> missiles;
            for (const Prop& prop : sim->state.props) {
                if (prop.flags & (PropSlotted | PropHeld)) continue;
                Body& b = sim->bodies[prop.id];
                b.thrown_time = std::max(0.0f, b.thrown_time - DT);
                glm::vec3 v;
                physics::body_get_velocity(&sim->world, b.handle, &v, nullptr);
                const float speed = glm::length(v);
                if (speed < UNSEAT_SPEED || b.mass < 4.0f) continue;
                missiles.push_back({prop.id, v});
                if (speed < KNOCK_SPEED) continue;
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    Player& p = sim->state.players[i];
                    if (!p.active || p.knocked > 0.0f || (b.thrown_time > 0.0f && b.thrown_by == i)) continue;
                    if (glm::distance(closest_point(prop, p.pos), p.pos) > 0.5f) continue;
                    release(sim, i, false);
                    if (sim->state.crane.operator_player == i) leave_crane(sim, i);
                    p.knocked = KNOCK_TIME;
                    emit(sim, Sound::Squeak, p.pos);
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

            Mixer& mix = s.mixer;
            if (mix.state == MixerState::Mixing) {
                mix.progress += DT / MIX_SECONDS * (cranking ? 2.0f : 1.0f);
                if (mix.progress >= 1.0f) {
                    int total = 0;
                    for (int k = 0; k < IngCount; k++) total += mix.count[k];
                    const float recipe[IngCount] = {1.0f, 2.0f, 2.0f, 1.0f};
                    float error = 0.0f;
                    for (int k = 0; k < IngCount; k++)
                        error += std::fabs(float(mix.count[k]) / float(total) - recipe[k] / float(RECIPE_ITEMS));
                    mix.quality = glm::clamp(1.0f - error * 0.75f, 0.0f, 1.0f);
                    mix.buckets_left = uint8_t(glm::clamp(total * BUCKETS_PER_BATCH / RECIPE_ITEMS, 1, BUCKETS_PER_BATCH));
                    mix.state = MixerState::Ready;
                    mix.progress = 1.0f;
                    emit(sim, Sound::Ding, yard::MIXER);
                }
            }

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
        sim->state = GameState{};
        sim->state.contract.id = uint8_t(glm::clamp(contract, 0, int(contracts().size()) - 1));
        sim->state.slots.assign(contracts()[sim->state.contract.id].slots.size(), SlotState{});
        sim->state.molds[1].type = Kind::PanelSlab;

        for (int i = 0; i < 4; i++)
            sim_spawn_prop(sim, Kind::Bucket, yard::BUCKETS + glm::vec3(float(i) * 0.45f - 0.7f, 0.3f, 0.0f));
        for (int i = 0; i < 2; i++)
            sim_spawn_prop(sim, Kind::Trowel, yard::TROWELS + glm::vec3(float(i) * 0.6f, 0.2f, 0.0f));
        return true;
    }

    void sim_destroy(Sim* sim) {
        if (!sim->world.impl) return;
        for (int i = 0; i < MAX_PLAYERS; i++) physics::character_destroy(&sim->world, &sim->players[i].character);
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
        release(sim, player, false);
        if (sim->state.crane.operator_player == player) leave_crane(sim, player);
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
            if (pressed[PressRespawn] || p.pos.y < -5.0f) respawn(sim, i);

            const bool operating = s.crane.operator_player == i;
            if (p.knocked <= 0.0f) {
                if (operating) {
                    if (pressed[PressGrab]) { if (s.crane.attached) detach_crane(sim); else crane_grab(sim); }
                    if (pressed[PressRotate]) s.crane.turn = uint8_t((s.crane.turn + 1) & 3);
                    if (pressed[PressUse]) use(sim, i);
                    operate_crane(sim, in);
                } else {
                    if (pressed[PressGrab]) {
                        if (p.held) {
                            const uint16_t id = p.held;
                            release(sim, i, false);
                            Prop* prop = find_prop(s, id);
                            if (prop && !(prop->flags & PropHeld)) try_snap(sim, *prop);
                        } else if (const uint16_t id = find_grab_target(s, i)) {
                            grab(sim, i, id);
                        }
                    }
                    if (pressed[PressThrow] && p.held) release(sim, i, true);
                    if (pressed[PressRotate] && p.held) rt.turn = (rt.turn + 1) & 3;
                    if (pressed[PressUse]) use(sim, i);
                }
            }

            const Prop* held = find_prop(s, p.held);
            const float speed = held && is_panel(held->kind) ? 0.55f : 1.0f;
            const bool frozen = p.knocked > 0.0f || s.crane.operator_player == i;
            const uint32_t ignore = held ? sim->bodies[held->id].handle : physics::INVALID_BODY;
            const bool landed = rat_move(&sim->world, &rt.character, &rt.motion, in, frozen, speed, DT, ignore, &p.vel);
            p.pos = physics::character_position(&sim->world, &rt.character);
            if (physics::character_grounded(&rt.character)) p.flags |= PlayerGrounded;
            else p.flags &= uint8_t(~PlayerGrounded);
            if (landed) tamp(sim, p.pos);
        }

        apply_carry(sim);
        if (s.crane.attached) drive_crane_load(sim);
        physics::world_step(&sim->world, DT);
        sync_props(sim);

        stations(sim);
        zones(sim);
        impacts(sim);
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
        if (sim->state.crane.attached == id) sim->state.crane.attached = 0;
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
        if (sim->state.crane.attached == id) sim->state.crane.attached = 0;
        prop->flags = PropSlotted;
        prop->pos = c.slots[size_t(slot)].pos;
        prop->rot = yaw_quat(c.slots[size_t(slot)].yaw);
        rebuild_body(sim, *prop);
        sim->state.slots[size_t(slot)] = {id, false};
        emit(sim, Sound::Clunk, prop->pos);
        return true;
    }
}
