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
            "ground", "foundation", "fence", "scrap_bin", "banner", "hut", "block",
        };
        const char* const SOUNDS[] = {   // same order as rats::Sound
            "grab", "throw", "thud", "splash", "pour", "ding", "clunk", "squeak", "click", "jump", "tamp", "buzzer", "fanfare",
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
            const auto at = [&](glm::vec3 local) { return root + facing * (local + glm::vec3(0, bob, 0)); };

            const float walk = std::sin(a.phase) * 0.8f * a.swing;
            p.draw("rat_body", at({0, 0, 0}), facing * about(Z, std::sin(a.phase) * 0.06f * a.swing));
            const float nod = glm::clamp(player.pitch - LEVEL_PITCH, -0.4f, 0.5f);
            const glm::quat head = facing * about(X, nod);
            p.draw("rat_head", at({0, 0.6f, -0.01f}), head);
            p.draw("rat_hat", at({0, 0.6f, -0.01f}), head)->tint = HAT_COLOURS[index];

            const bool cranking = player.flags & PlayerUsing;
            const bool operating = player.flags & PlayerCrane;
            for (int side : {-1, 1}) {
                float arm = -walk * float(side);
                if (held) arm = 1.75f;
                else if (cranking) arm = 1.2f + std::sin(a.phase * 4.0f + float(side)) * 0.5f;
                else if (operating) arm = 1.1f;
                else if (!grounded) arm = 2.4f;
                p.draw("rat_arm", at({float(side) * 0.24f, 0.53f, -0.02f}),
                       facing * about(X, arm) * about(Z, float(side) * 0.15f));
                const float leg = grounded ? walk * float(side) : 0.5f;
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
            const float H = tune::YARD_HALF;
            p.draw("ground", {0, 0, 0})->outline = false;
            for (float x = -H + 1.25f; x < H; x += 2.5f) {
                p.draw("fence", {x, 0, -H});
                p.draw("fence", {x, 0, H});
                p.draw("fence", {-H, 0, x}, about(Y, glm::half_pi<float>()));
                p.draw("fence", {H, 0, x}, about(Y, glm::half_pi<float>()));
            }
            // finished blocks on the horizon
            for (int i = -2; i <= 2; i++) {
                p.draw("block", {float(i) * 14.0f, -0.2f, -H - 7.0f}, about(Y, glm::pi<float>()));
                if (i % 2 == 0) p.draw("block", {H + 7.0f, -0.2f, float(i) * 13.0f}, about(Y, -glm::half_pi<float>()));
                if (i != 0) p.draw("block", {-H - 7.0f, -0.2f, float(i) * 12.0f}, about(Y, glm::half_pi<float>()));
            }
            for (float x : {-18.0f, -6.0f, 6.0f, 18.0f}) p.draw("banner", {x, 0, -H + 1.0f});
            p.draw("hut", yard::HUT);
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
            p.draw("foundation", yard::FOUNDATION);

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
            const glm::vec3 hook = s.crane.hook;
            p.draw("crane_runway", yard::CRANE);
            p.draw("crane_bridge", {hook.x, tune::CRANE_HEIGHT + 0.2f, yard::CRANE.z});
            p.draw("crane_trolley", {hook.x, tune::CRANE_HEIGHT - 0.05f, hook.z});
            renderer::Renderable* cable = p.draw("crane_cable", {hook.x, tune::CRANE_HEIGHT - 0.1f, hook.z});
            cable->stretch = {1.0f, std::max(0.05f, tune::CRANE_HEIGHT - 0.3f - hook.y), 1.0f};
            cable->outline = false;
            p.draw("crane_hook", hook);
            p.draw("crane_console", yard::CONSOLE);
            // where the load would come down
            if (s.crane.operator_player != NOBODY) {
                renderer::Renderable* shadow = p.draw("concrete_fill", {hook.x, 0.23f, hook.z});
                shadow->stretch = {0.35f, 0.02f, 0.35f};
                shadow->tint = {0.3f, 0.1f, 0.1f, 0.6f};
            }
        }

        void draw_slots(Painter& p, const GameState& s, int local) {
            const Contract& c = contracts()[s.contract.id];
            if (s.slots.size() != c.slots.size()) return;
            // the slot the panel in our paws (or on our crane) would snap into
            int target = -1;
            const Player& me = s.players[local];
            const uint16_t carried = (me.flags & PlayerCrane) ? s.crane.attached : me.held;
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
            const uint16_t target = me.held || (me.flags & PlayerCrane) ? 0 : find_grab_target(s, local);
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

    bool app_load(App* app, engine::Engine* e) {
        const std::string dir = app->options.assets;
        if (!renderer::renderer_load_font(&e->renderer, (dir + "/Roboto-Regular.ttf").c_str(), "roboto", 56.0f)) return false;
        for (const char* name : MODELS) {
            const std::string path = dir + "/models/" + name + ".glb";
            if (!renderer::assets_load_model(&e->assets, &e->renderer, name, path.c_str())) return false;
        }
        e->renderer.settings.shadow_extent = 26.0f;
        e->renderer.settings.fov_deg = 62.0f;

        if (!app->options.hidden() && audio::audio_create(&app->audio)) {
            const auto load = [&](const char* name) {
                return audio::audio_load(&app->audio, (dir + "/sounds/" + name + ".wav").c_str());
            };
            for (const char* name : SOUNDS) app->sounds.push_back(load(name));
            app->loop_mixer = load("mixer_loop");
            app->loop_steam = load("steam_loop");
            app->loop_crane = load("crane_loop");
        }
        return true;
    }

    void draw_world(App* app, engine::Engine* e, const GameState& s, float dt) {
        Painter p{app, e};
        draw_backdrop(p);
        draw_stations(p, s, dt);
        draw_slots(p, s, app->local);
        draw_props(p, s, app->local);
        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            const Player& player = s.players[i];
            if (player.active) draw_rat(p, i, player, find_prop(s, player.held), dt);
        }
    }
}
