// Loads the models and sounds and turns a GameState into renderables.
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "app.hpp"

namespace rats::client {
    namespace {
        const char* const MODELS[] = {
            "rat_body", "rat_head", "rat_hat", "rat_arm", "rat_leg", "rat_tail",
            "sack", "sand", "gravel", "bucket", "bucket_water", "bucket_concrete", "rebar", "trowel",
            "panel_wall", "panel_door", "panel_window", "panel_slab", "mortar_post",
            "mixer_base", "mixer_drum", "lever", "lever_base",
            "pile_cement", "pile_sand", "pile_gravel", "rebar_rack", "tap", "bucket_stand",
            "mold", "rebar_grid", "concrete_fill", "steam_pipe", "valve_wheel",
            "crane_runway", "crane_bridge", "crane_trolley", "crane_cable", "crane_hook", "crane_console",
            "foundation", "fence", "scrap_bin", "banner", "hut", "block",
            "truck_body", "truck_chute", "crane_body", "crane_house", "boom_outer", "boom_inner",
            "digger_tracks", "digger_house", "digger_boom", "digger_stick", "digger_bucket", "wheel",
            "pine", "birch", "bush", "rock", "grass", "bridge",
        };
        const char* const SOUNDS[] = {   // same order as rats::Sound
            "grab", "throw", "thud", "splash", "pour", "ding", "clunk", "squeak", "click", "jump", "tamp", "buzzer", "fanfare",
            "splat", "dig", "engine",
        };

        const glm::vec4 HAT_COLOURS[tune::MAX_PLAYERS] = {
            {0.86f, 0.22f, 0.18f, 1}, {0.96f, 0.76f, 0.12f, 1}, {0.2f, 0.45f, 0.85f, 1}, {0.3f, 0.68f, 0.3f, 1}};

        glm::quat about(glm::vec3 axis, float angle) { return glm::angleAxis(angle, axis); }
        const glm::vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

        struct Painter {
            App* app;
            spaghetti::engine::Engine* e;

            renderer::Renderable* draw(const char* model, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0)) {
                Scene& s = app->scene;
                if (s.used == s.pool.size()) {
                    s.pool.push_back(std::make_unique<renderer::Renderable>());
                    renderer::renderer_add_renderable(&e->renderer, s.pool.back().get());
                }
                renderer::Renderable* r = s.pool[s.used++].get();
                r->model = renderer::assets_find_model(&e->assets, model);
                r->position = r->prev_position = pos;
                r->rotation = r->prev_rotation = rot;
                r->scale = 1.0f;
                r->stretch = glm::vec3(1.0f);
                r->tint = glm::vec4(1.0f);
                r->visible = true;
                r->outline = true;
                return r;
            }
        };

        const char* prop_model(Kind k) {
            static const char* names[] = {"sack", "sand", "gravel", "rebar", "bucket", "trowel",
                                          "panel_wall", "panel_window", "panel_door", "panel_slab"};
            return names[int(k)];
        }

        glm::quat aim(glm::vec3 d) {      // turns -Z to d
            d = glm::normalize(d);
            return yaw_quat(std::atan2(d.x, -d.z)) * about(X, std::asin(glm::clamp(d.y, -1.0f, 1.0f)));
        }

        // First person: only our own arms, stretched to whatever we hold.
        void draw_own_arms(Painter& p, const Player& me, const Prop* held) {
            if (!held) return;
            const glm::quat facing = yaw_quat(me.yaw);
            const glm::vec3 eye = eye_of(me);
            const glm::vec3 grip = held->kind == Kind::Bucket ? held->pos + held->rot * glm::vec3(0, 0.27f, 0)
                                                               : closest_point(*held, eye + look_dir(me.yaw, me.pitch) * 0.6f - glm::vec3(0, 0.2f, 0));
            for (float side : {-1.0f, 1.0f}) {
                const glm::vec3 shoulder = eye + facing * glm::vec3(side * 0.24f, -0.3f, 0.05f);
                const glm::vec3 paw = grip + facing * glm::vec3(side * (held->kind == Kind::Bucket ? 0.03f : 0.13f), 0, 0.03f);
                const glm::vec3 d = paw - shoulder;
                if (glm::length(d) < 0.05f) continue;
                renderer::Renderable* arm = p.draw("rat_arm", shoulder, aim(d) * about(X, glm::half_pi<float>()));
                arm->stretch = {1.0f, glm::length(d) / 0.25f, 1.0f};      // the model hangs down -Y
                arm->outline = false;
            }
        }

        void draw_rat(Painter& p, int index, const Player& player, const Prop* held, float dt) {
            RatAnim& a = p.app->anim[index];
            const float speed = glm::length(glm::vec2(player.vel.x, player.vel.z));
            a.phase += dt * (2.0f + speed * 3.2f);
            const float target = std::min(1.0f, speed / 4.0f);
            a.swing += (target - a.swing) * std::min(1.0f, dt * 10.0f);

            const bool grounded = player.flags & PlayerGrounded;
            const float bob = grounded ? std::fabs(std::sin(a.phase)) * 0.05f * a.swing : 0.0f;
            glm::vec3 root = player.pos - glm::vec3(0, tune::RAT_FEET, 0);
            glm::quat facing = yaw_quat(player.yaw);
            if (player.knocked > 0.0f) {
                facing = facing * about(X, glm::half_pi<float>());
                root.y += 0.25f;
            }
            const bool flat = player.dead > 0.0f && (player.cause == Death::Crushed || player.cause == Death::RunOver);
            if (flat) {
                // a pancake with a hat on
                for (const char* part : {"rat_body", "rat_head"}) {
                    renderer::Renderable* r = p.draw(part, root + facing * glm::vec3(0, 0.02f, part[4] == 'h' ? -0.5f : 0.1f), facing);
                    r->stretch = {1.7f, 0.1f, 1.7f};
                }
                p.draw("rat_hat", root + facing * glm::vec3(0.3f, -0.25f, -0.9f), facing * about(Z, 0.25f))->tint = HAT_COLOURS[index];
                return;
            }
            if (player.dead > 0.0f) {
                facing = facing * about(X, glm::half_pi<float>());
                root.y += player.cause == Death::Drowned ? std::max(0.25f, tune::WATER_LEVEL - root.y) : 0.25f;
            }
            const auto at = [&](glm::vec3 local) { return root + facing * (local + glm::vec3(0, bob, 0)); };

            const float walk = std::sin(a.phase) * 0.8f * a.swing;
            p.draw("rat_body", at({0, 0, 0}), facing * about(Z, std::sin(a.phase) * 0.06f * a.swing));
            const float nod = glm::clamp(player.pitch, -0.7f, 0.7f);
            const glm::quat head = facing * about(X, nod);
            p.draw("rat_head", at({0, 0.6f, -0.01f}), head);
            p.draw("rat_hat", at({0, 0.6f, -0.01f}), head)->tint = HAT_COLOURS[index];

            const bool cranking = player.flags & PlayerUsing;
            const bool operating = player.flags & PlayerCrane;
            for (int side : {-1, 1}) {
                float arm = -walk * float(side);
                if (held || player.vehicle != NOBODY) arm = 1.55f + (held ? player.pitch * 0.6f : 0.0f);
                else if (cranking) arm = 1.2f + std::sin(a.phase * 4.0f + float(side)) * 0.5f;
                else if (operating) arm = 1.1f;
                else if (!grounded) arm = 2.4f;
                p.draw("rat_arm", at({float(side) * 0.24f, 0.53f, -0.02f}),
                       facing * about(X, arm) * about(Z, float(side) * 0.15f));
                const float leg = player.vehicle != NOBODY ? 1.4f : grounded ? walk * float(side) : 0.5f;
                p.draw("rat_leg", at({float(side) * 0.11f, 0.19f, 0.02f}), facing * about(X, leg));
            }

            // tail: a chain of segments with a lazy wave
            glm::vec3 joint(0, 0.2f, 0.19f);
            float droop = 0.45f;
            for (int i = 0; i < 7; i++) {
                const float wave = std::sin(a.phase * 0.8f - float(i) * 0.7f) * (0.25f + 0.25f * a.swing);
                const glm::quat q = about(Y, wave) * about(X, droop);
                renderer::Renderable* r = p.draw("rat_tail", at(joint), facing * q);
                r->scale = 1.0f - float(i) * 0.07f;
                joint += q * glm::vec3(0, 0, 0.15f * r->scale);
                droop = std::max(-0.35f, droop - 0.16f);
            }
        }

        void draw_backdrop(Painter& p) {
            p.draw("terrain", glm::vec3(0.0f))->outline = false;
            renderer::Renderable* water = p.draw("water", {0, tune::WATER_LEVEL + std::sin(float(p.app->clock) * 0.8f) * 0.03f, 0});
            water->tint = {1, 1, 1, 0.78f};
            water->outline = false;
            static const char* const names[] = {"pine", "birch", "bush", "rock", "grass", "block", "fence", "banner"};
            for (const Placed& d : scenery()) {
                if (d.kind == Decor::Grass && glm::distance(d.pos, p.app->camera) > 55.0f) continue;
                renderer::Renderable* r = p.draw(names[int(d.kind)], d.pos, about(Y, d.yaw));
                r->scale = d.scale;
                if (d.kind == Decor::Grass) r->outline = false;
            }
            p.draw("hut", yard::HUT);
            p.draw("bridge", bridge_centre());
        }

        void draw_cable(Painter& p, const Hoist& h) {
            const glm::vec3 d = h.hook + glm::vec3(0, 0.15f, 0) - h.tip;
            if (glm::length(d) < 0.05f) return;
            renderer::Renderable* cable = p.draw("crane_cable", h.tip, aim(d) * about(X, glm::half_pi<float>()));
            cable->stretch = {1.0f, glm::length(d), 1.0f};
            cable->outline = false;
            p.draw("crane_hook", h.hook);
        }

        // Chains from the hook to a load that hangs level.
        void draw_sling(Painter& p, const GameState& s, const Hoist& h) {
            const Prop* load = find_prop(s, h.attached);
            if (!load || glm::distance(load->pos + load->rot * lift_points(load->kind)[0], h.hook) > 0.25f) return;
            const glm::vec3 half = prop_half_extents(load->kind);
            const float z = load->kind == Kind::PanelSlab ? half.z * 0.75f : 0.0f;
            for (float a : {-1.0f, 1.0f})
                for (float b : {-1.0f, 1.0f}) {
                    if (z == 0.0f && b > 0.0f) continue;
                    const glm::vec3 d = load->pos + load->rot * glm::vec3(a * half.x * 0.75f, half.y, b * z) - h.hook;
                    renderer::Renderable* chain = p.draw("crane_cable", h.hook, aim(d) * about(X, glm::half_pi<float>()));
                    chain->stretch = {0.8f, glm::length(d), 0.8f};
                    chain->outline = false;
                }
        }

        void draw_vehicles(Painter& p, const GameState& s, float dt) {
            App& app = *p.app;
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                const auto at = [&](glm::vec3 local) { return v.pos + v.rot * local; };
                const glm::quat house = v.rot * yaw_quat(v.swing);
                app.wheel_spin[i] = std::fmod(app.wheel_spin[i] + glm::dot(v.vel, v.rot * glm::vec3(0, 0, -1)) * dt / 0.42f, glm::two_pi<float>());
                if (VehicleKind(i) != VehicleKind::Digger) {
                    for (const physics::WheelDesc& w : vehicle_wheels(i)) {
                        renderer::Renderable* r = p.draw("wheel", at(w.pos - glm::vec3(0, v.wheel_drop, 0)),
                                                         v.rot * about(Y, w.steer ? -v.steer * 0.6f : 0.0f) * about(X, -app.wheel_spin[i]));
                        r->scale = w.radius;
                    }
                }
                switch (VehicleKind(i)) {
                    case VehicleKind::Crane: {
                        p.draw("crane_body", v.pos, v.rot);
                        p.draw("crane_house", at({BOOM_PIVOT.x, 0, BOOM_PIVOT.z}), house);
                        const glm::quat boom = house * about(X, v.lift);
                        p.draw("boom_outer", at(BOOM_PIVOT), boom);
                        p.draw("boom_inner", boom_tip(v), boom);
                        draw_cable(p, v.hoist);
                        draw_sling(p, s, v.hoist);
                        break;
                    }
                    case VehicleKind::Truck: {
                        p.draw("truck_body", v.pos, v.rot);
                        if (v.mixer.state == MixerState::Mixing) app.truck_drum += dt * 4.0f;
                        else if (v.driver != NOBODY) app.truck_drum += dt * 0.8f;
                        renderer::Renderable* drum = p.draw("mixer_drum", at({0, 1.62f, 0.35f}), v.rot * about(X, 1.3f) * about(Y, app.truck_drum));
                        drum->stretch = {1.2f, 2.3f, 1.2f};
                        p.draw("truck_chute", at(CHUTE_PIVOT), house);
                        if (v.working && v.mixer.state == MixerState::Ready) {
                            const glm::vec3 tip = chute_tip(v);
                            renderer::Renderable* mark = p.draw("concrete_fill", {tip.x, ground_height(tip.x, tip.z) + 0.2f, tip.z});
                            mark->stretch = {0.3f, 0.02f, 0.3f};
                            mark->tint = {0.3f, 0.1f, 0.1f, 0.6f};
                        }
                        break;
                    }
                    case VehicleKind::Digger: {
                        p.draw("digger_tracks", v.pos, v.rot);
                        p.draw("digger_house", v.pos, house);
                        // two-bone arm in the plane of the house
                        constexpr float L1 = 2.3f, L2 = 2.0f;
                        const glm::vec3 root = ARM_PIVOT, wrist(0.0f, v.lift + 0.3f, -v.reach + 0.1f);
                        const glm::vec3 to = wrist - root;
                        const float d = glm::clamp(glm::length(to), 0.4f, L1 + L2 - 0.02f);
                        const float up = std::atan2(to.y, -to.z);
                        const float bend = std::acos(glm::clamp((L1 * L1 + d * d - L2 * L2) / (2.0f * L1 * d), -1.0f, 1.0f));
                        const glm::vec3 elbow = root + glm::vec3(0, std::sin(up + bend) * L1, -std::cos(up + bend) * L1);
                        p.draw("digger_boom", v.pos + house * root, house * about(X, up + bend));
                        p.draw("digger_stick", v.pos + house * elbow, house * aim(wrist - elbow));
                        const glm::vec3 scoop = bucket_at(v);
                        p.draw("digger_bucket", scoop, house);
                        if (v.loads) p.draw(v.load == Kind::Sand ? "sand" : "gravel", scoop + glm::vec3(0, 0.05f, 0), house)->stretch = {1.5f, 1.1f, 1.2f};
                        break;
                    }
                }
            }
        }

        void draw_stations(Painter& p, const GameState& s, float dt) {
            App& app = *p.app;
            p.draw("pile_cement", yard::CEMENT);
            p.draw("pile_sand", yard::SAND);
            p.draw("pile_gravel", yard::GRAVEL);
            p.draw("rebar_rack", yard::REBAR);
            p.draw("tap", yard::TAP);
            p.draw("bucket_stand", yard::BUCKETS);
            p.draw("scrap_bin", yard::SCRAP);
            for (const glm::vec3& site : {yard::FOUNDATION, yard::DACHA}) p.draw("foundation", site);
            p.draw("pile_sand", HEAPS[2].pos)->scale = 2.0f;
            p.draw("pile_gravel", HEAPS[3].pos)->scale = 2.0f;

            // mixer
            if (s.mixer.state == MixerState::Mixing) app.drum_angle += dt * 4.0f;
            p.draw("mixer_base", yard::MIXER);
            const float tilt = s.mixer.state == MixerState::Ready ? -0.75f : -0.25f;
            p.draw("mixer_drum", yard::MIXER + glm::vec3(0, 1.05f, 0), about(X, tilt) * about(Y, app.drum_angle));
            p.draw("lever_base", yard::LEVER);
            p.draw("lever", yard::LEVER + glm::vec3(0, 0.1f, 0),
                   about(Z, s.mixer.state == MixerState::Loading ? 0.5f : -0.5f));
            p.draw("lever_base", yard::CRANK);
            p.draw("valve_wheel", yard::CRANK + glm::vec3(-0.1f, 0.7f, 0),
                   about(Z, glm::half_pi<float>()) * about(Y, app.drum_angle * 2.0f));

            for (int i = 0; i < 2; i++) {
                const Mold& m = s.molds[i];
                const glm::vec3 at = yard::MOLD[i];
                p.draw("mold", at);
                if (m.rebar) p.draw("rebar_grid", at + glm::vec3(0, 0.11f, 0));
                if (m.buckets > 0) {
                    const float depth = 0.07f * float(std::min<int>(m.buckets, 2));
                    renderer::Renderable* fill = p.draw("concrete_fill", at + glm::vec3(0, 0.08f + depth / 2, 0));
                    fill->stretch = {2.68f, depth, 2.68f};
                    fill->outline = false;
                    const float dry = 1.0f + m.cure * 0.45f;
                    fill->tint = {dry, dry, dry, 1.0f};
                }
                // a faint preview of what the mold is set to
                if (m.buckets == 0) {
                    const bool slab = m.type == Kind::PanelSlab;
                    renderer::Renderable* ghost = p.draw(prop_model(m.type), at + glm::vec3(0, 0.22f, 0),
                                                         slab ? glm::quat(1, 0, 0, 0) : about(X, -glm::half_pi<float>()));
                    ghost->tint = {1.0f, 0.85f, 0.45f, 0.28f};
                }
                p.draw("lever_base", yard::MOLD_PANEL[i]);
                p.draw("lever", yard::MOLD_PANEL[i] + glm::vec3(0, 0.1f, 0), about(Z, m.cure >= 1.0f ? -0.5f : 0.5f));
                if (s.steam[i]) app.wheel_angle[i] += dt * 6.0f;
                p.draw("steam_pipe", yard::VALVE[i], about(Y, i == 0 ? -glm::half_pi<float>() : glm::half_pi<float>()));
                p.draw("valve_wheel", yard::VALVE[i] + glm::vec3(0, 0.9f, 0), about(Y, app.wheel_angle[i]));
                if (s.steam[i]) {
                    for (int k = 0; k < 6; k++) {
                        const float t = std::fmod(float(app.clock) * 1.4f + float(k) / 6.0f, 1.0f);
                        const glm::vec3 puff = glm::mix(yard::VALVE[i], at, t * 0.6f) + glm::vec3(std::sin(float(k) * 2.4f) * 0.3f, 0.6f + t, 0);
                        renderer::Renderable* r = p.draw("sand", puff);
                        r->tint = {1.6f, 1.7f, 1.9f, 0.45f * (1.0f - t)};
                        r->scale = 0.5f + t;
                    }
                }
            }

            // gantry crane
            const Hoist& gantry = s.crane.hoist;
            const glm::vec3 hook = gantry.hook;
            p.draw("crane_runway", yard::CRANE);
            p.draw("crane_bridge", {gantry.tip.x, tune::CRANE_HEIGHT + 0.2f, yard::CRANE.z});
            p.draw("crane_trolley", {gantry.tip.x, tune::CRANE_HEIGHT - 0.05f, gantry.tip.z});
            draw_cable(p, gantry);
            draw_sling(p, s, gantry);
            p.draw("crane_console", yard::CONSOLE);
            // where the load would come down
            const auto spot = [&](glm::vec3 at) {
                renderer::Renderable* shadow = p.draw("concrete_fill", {at.x, ground_height(at.x, at.z) + 0.23f, at.z});
                shadow->stretch = {0.35f, 0.02f, 0.35f};
                shadow->tint = {0.3f, 0.1f, 0.1f, 0.6f};
            };
            if (s.crane.operator_player != NOBODY) spot(hook);
            const Vehicle& lifter = s.vehicles[int(VehicleKind::Crane)];
            if (lifter.driver != NOBODY && lifter.working) spot(lifter.hoist.hook);
        }

        void draw_slots(Painter& p, const GameState& s, int local) {
            const Contract& c = contracts()[s.contract.id];
            if (s.slots.size() != c.slots.size()) return;
            // the slot the panel in our paws (or on our crane) would snap into
            int target = -1;
            const Player& me = s.players[local];
            const uint16_t carried = (me.flags & PlayerCrane) ? s.crane.hoist.attached
                                   : me.vehicle == uint8_t(VehicleKind::Crane) ? s.vehicles[0].hoist.attached : me.held;
            if (const Prop* prop = find_prop(s, carried)) target = snap_slot(s, *prop);

            for (int i = 0; i < int(c.slots.size()); i++) {
                const Slot& slot = c.slots[size_t(i)];
                if (s.slots[size_t(i)].prop) continue;
                const bool open = slot_open(c, s.slots, i);
                // upper floors only show once they can be built, to keep the site readable
                if (!open && slot.storey > 0) continue;
                renderer::Renderable* ghost = p.draw(prop_model(slot.kind), slot.pos, yaw_quat(slot.yaw));
                ghost->tint = i == target ? glm::vec4(0.3f, 1.8f, 0.4f, 0.65f)
                            : open ? glm::vec4(0.6f, 1.1f, 1.8f, 0.26f) : glm::vec4(0.6f, 1.1f, 1.8f, 0.08f);
            }
            // mortar fills the corner between two finished walls
            for (size_t a = 0; a < c.slots.size(); a++) {
                for (size_t b = a + 1; b < c.slots.size(); b++) {
                    const Slot &u = c.slots[a], &v = c.slots[b];
                    if (u.kind == Kind::PanelSlab || v.kind == Kind::PanelSlab || u.storey != v.storey) continue;
                    if (std::fabs(u.yaw - v.yaw) < 0.1f || !s.slots[a].mortared || !s.slots[b].mortared) continue;
                    const Slot& along_x = u.yaw == 0.0f ? u : v;
                    const Slot& along_z = u.yaw == 0.0f ? v : u;
                    const glm::vec3 corner(along_z.pos.x, along_x.pos.y, along_x.pos.z);
                    const float half = (tune::PANEL_W + tune::PANEL_T) / 2;
                    if (std::fabs(corner.x - along_x.pos.x) > half + 0.05f || std::fabs(corner.z - along_z.pos.z) > half + 0.05f) continue;
                    p.draw("mortar_post", corner);
                }
            }
        }

        void draw_props(Painter& p, const GameState& s, int local) {
            const Player& me = s.players[local];
            const uint16_t target = me.held || me.dead > 0.0f || me.vehicle != NOBODY || (me.flags & PlayerCrane) ? 0 : find_grab_target(s, local);
            for (const Prop& prop : s.props) {
                renderer::Renderable* r = p.draw(prop_model(prop.kind), prop.pos, prop.rot);
                if (prop.id == target) r->tint = {1.3f, 1.3f, 1.1f, 1.0f};
                if (prop.flags & PropSlotted) {
                    bool mortared = false;
                    for (const SlotState& slot : s.slots)
                        if (slot.prop == prop.id) mortared = slot.mortared;
                    if (!mortared) r->tint = {1.12f, 1.02f, 0.82f, 1.0f};   // still loose
                } else if (is_panel(prop.kind)) {
                    const float q = 0.82f + prop.quality * 0.18f;           // sloppy panels look grubby
                    r->tint *= glm::vec4(q, q, q * 0.97f, 1.0f);
                }
                if (prop.kind == Kind::Bucket && prop.content != Content::Empty)
                    p.draw(prop.content == Content::Water ? "bucket_water" : "bucket_concrete", prop.pos, prop.rot)->outline = false;
            }
        }
    }

    float vehicle_yaw(const GameState& s, int i) {
        const glm::vec3 f = s.vehicles[i].rot * glm::vec3(0, 0, -1);
        return std::atan2(f.x, -f.z) + (VehicleKind(i) == VehicleKind::Digger ? s.vehicles[i].swing : 0.0f);
    }

    namespace {
        // The land gets its colours from its height, slope and what it is used for.
        bool create_land(engine::Engine* e) {
            const std::vector<glm::vec3>& v = terrain_mesh().verts;
            std::vector<renderer::MeshVertex> out(v.size());
            const glm::vec3 grass{0.52f, 0.62f, 0.32f}, meadow{0.6f, 0.66f, 0.36f}, dirt{0.7f, 0.6f, 0.42f}, sand{0.87f, 0.76f, 0.5f},
                            rock{0.56f, 0.54f, 0.52f}, mud{0.42f, 0.38f, 0.3f};
            for (size_t i = 0; i < v.size(); i += 3) {
                const glm::vec3 n = glm::normalize(glm::cross(v[i + 1] - v[i], v[i + 2] - v[i]));
                const glm::vec3 c = (v[i] + v[i + 1] + v[i + 2]) / 3.0f;
                const float speckle = std::fabs(std::fmod(std::sin(c.x * 12.9898f + c.z * 78.233f) * 43758.5453f, 1.0f));
                const float wobble = std::sin(c.x * 0.31f) + std::sin(c.z * 0.27f + 1.0f);
                glm::vec3 colour = speckle > 0.5f ? grass : meadow;
                const float yard_edge = std::max(std::fabs(c.x), std::fabs(c.z)) + wobble;
                const bool road = c.x > 16.0f && c.x < 66.0f && std::fabs(c.z - ROAD_Z) < 3.2f;
                const bool quarry = glm::length(glm::vec2(c.x - 74.0f, c.z - ROAD_Z)) < 13.0f + wobble;
                const bool plot = glm::length(glm::vec2(c.x - yard::DACHA.x, c.z - yard::DACHA.z)) < 6.5f + wobble;
                if (yard_edge < 21.0f || road || plot) colour = dirt;
                if (quarry) colour = glm::mix(sand, dirt, 0.4f);
                if (std::fabs(c.x - river_centre(c.z)) < 14.0f && c.y < 0.2f && !(road && c.y > -0.1f)) colour = c.y < tune::WATER_LEVEL - 0.6f ? mud : sand;
                if (n.y < 0.72f) colour = rock;
                colour *= 0.94f + 0.12f * speckle;
                for (size_t k = 0; k < 3; k++) out[i + k] = {v[i + k], n, colour};
            }
            if (!renderer::assets_create_model(&e->assets, &e->renderer, "terrain", out.data(), uint32_t(out.size()))) return false;

            // the river's surface; it only shows where the ground is lower
            out.clear();
            const glm::vec3 blue{0.36f, 0.62f, 0.76f}, light{0.42f, 0.68f, 0.8f};
            for (float z = -tune::WORLD_HALF; z < tune::WORLD_HALF; z += 4.0f)
                for (float dx = -14.0f; dx < 14.0f; dx += 4.0f) {
                    const float x0 = river_centre(z) + dx, x1 = river_centre(z + 4.0f) + dx;
                    const glm::vec3 a(x0, 0, z), b(x1, 0, z + 4), c(x0 + 4, 0, z), d(x1 + 4, 0, z + 4);
                    for (const glm::vec3& p : {a, b, c}) out.push_back({p, {0, 1, 0}, blue});
                    for (const glm::vec3& p : {c, b, d}) out.push_back({p, {0, 1, 0}, light});
                }
            return renderer::assets_create_model(&e->assets, &e->renderer, "water", out.data(), uint32_t(out.size())) != nullptr;
        }
    }

    bool app_load(App* app, engine::Engine* e) {
        const std::string dir = app->options.assets;
        if (!renderer::renderer_load_font(&e->renderer, (dir + "/Roboto-Regular.ttf").c_str(), "roboto", 56.0f)) return false;
        for (const char* name : MODELS) {
            const std::string path = dir + "/models/" + name + ".glb";
            if (!renderer::assets_load_model(&e->assets, &e->renderer, name, path.c_str())) return false;
        }
        if (!create_land(e)) return false;
        e->renderer.settings.shadow_extent = 30.0f;
        e->renderer.settings.fov_deg = 72.0f;
        e->renderer.settings.near_plane = 0.06f;
        e->renderer.settings.far_plane = 320.0f;
        e->renderer.settings.fog_distance = 190.0f;
        e->renderer.settings.outline_distance = 60.0f;

        if (!app->options.hidden() && audio::audio_create(&app->audio)) {
            const auto load = [&](const char* name) {
                return audio::audio_load(&app->audio, (dir + "/sounds/" + name + ".wav").c_str());
            };
            for (const char* name : SOUNDS) app->sounds.push_back(load(name));
            app->loop_mixer = load("mixer_loop");
            app->loop_steam = load("steam_loop");
            app->loop_crane = load("crane_loop");
            app->loop_motor = load("motor_loop");
        }
        return true;
    }

    void draw_world(App* app, engine::Engine* e, const GameState& s, float dt) {
        Painter p{app, e};
        draw_backdrop(p);
        draw_stations(p, s, dt);
        draw_vehicles(p, s, dt);
        draw_slots(p, s, app->local);
        draw_props(p, s, app->local);
        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            const Player& player = s.players[i];
            if (!player.active) continue;
            const Prop* held = find_prop(s, player.held);
            const bool own_eyes = i == app->local && player.dead <= 0.0f && app->mode != Mode::Menu && glm::distance(app->camera, player.pos) < 1.2f;
            if (own_eyes) draw_own_arms(p, player, held);
            else draw_rat(p, i, player, held, dt);
        }
    }
}
