// Loads the models and sounds and turns a GameState into renderables.
#include <algorithm>
#include <cmath>
#include <unordered_set>

#include <glm/gtc/constants.hpp>

#include "app.hpp"
#include "worldgen.hpp"

namespace rats::client {
    namespace {
        const char* const MODELS[] = {
            "rat", "rat_hat", "rat_arm",
            "sack", "sand", "gravel", "bucket", "bucket_water", "bucket_concrete", "rebar", "trowel",
            "panel_wall", "panel_door", "panel_window", "panel_slab", "panel_wall2", "panel_door2", "panel_window2", "panel_slab2", "panel_stairs", "panel_well", "mortar_post",
            "power_post", "power_lever", "cable_drum", "lamp_crate", "site_lamp", "lamp_bulb", "cable_plug", "cable_clip", "spark", "drill", "canal_ring", "cable_anchor",
            "mortar_tub", "mortar_dollop", "mortar_splat", "mortar_mark",
            "mixer", "mixer_drum", "mixer_fill", "lever", "truck_drum", "cargo_body", "axle",
            "pile_cement", "pile_sand", "pile_gravel", "rebar_rack", "tap", "tool_rack",
            "mold", "mold2", "rebar_grid", "concrete_fill", "valve_wheel", "steam_puff", "steam_pipes", "steam_pipes2", "steam_gauge", "steam_needle",
            "cigarette_machine", "cigarette_fackel", "cigarette_stahl", "cigarette_paper", "cigarette_ember",
            "water_stream", "water_drop", "water_ring", "crane_cable", "crane_hook",
            "foundation", "fence", "scrap_bin", "banner", "block",
            "truck_body", "truck_chute", "crane_body", "crane_house", "crane_leg", "crane_jack", "crane_barrel", "crane_piston",
            "boom_outer", "boom_1", "boom_2", "boom_3", "boom_4", "boom_head",
            "titan_body", "titan_house", "titan_boom", "titan_1", "titan_2", "titan_3", "titan_4", "titan_5", "titan_head", "titan_hook", "titan_leg", "titan_jack",
            "digger_tracks", "digger_house", "digger_boom", "digger_stick", "digger_bucket", "digger_barrel", "digger_piston", "wheel",
            "beacon_base", "beacon_dome", "beacon_beam",
            "bureau", "bureau_desk", "bureau_stool", "bureau_banners", "bureau_carpet", "bureau_map", "bureau_cabinet", "bureau_table",
            "bureau_window", "bureau_door", "bureau_lamp", "bureau_screen",
            "site_office", "foundation_long", "foundation_tile", "scaffold", "pine_snow", "snowdrift", "saxaul", "hay",
            "pine", "birch", "bush", "rock", "grass", "bridge",
            "city_tower", "city_block", "city_shop", "city_kiosk", "street_lamp", "bench", "snag", "reeds", "peat_stack", "parking_sign", "parking_bay",
        };
        const char* const SOUNDS[] = {   // same order as rats::Sound
            "grab", "throw", "thud", "splash", "pour", "ding", "clunk", "squeak", "click", "jump", "tamp", "buzzer", "fanfare",
            "splat", "dig", "engine", "horn", "cough", "slap", "zap",
        };

        glm::quat about(glm::vec3 axis, float angle) { return glm::angleAxis(angle, axis); }
        const glm::vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

        struct Painter {
            App* app;
            spaghetti::engine::Engine* e;
            bool inset = false;                // for the miniature on the computer, not for the world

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
                r->soft = false;
                r->inset = inset;
                r->joints = nullptr;
                return r;
            }
        };

        glm::quat aim(glm::vec3 d) {      // turns -Z to d
            d = glm::normalize(d);
            return yaw_quat(std::atan2(d.x, -d.z)) * about(X, std::asin(glm::clamp(d.y, -1.0f, 1.0f)));
        }

        // SIT-02: a cigarette with its filter at `mouth`, pointing along -Z of `rot`. The paper burns
        // down to the filter, then the stub goes, too. The tip glows.
        void draw_cigarette(Painter& p, int index, const Player& player, glm::vec3 mouth, glm::quat rot) {
            constexpr float STUB = 3.0f, FILTER = 0.055f, PAPER = 0.135f;       // seconds; the lengths of the models
            const float paper = PAPER * glm::clamp((player.burns - STUB) / (tune::CIGARETTE_SECONDS - STUB), 0.0f, 1.0f);
            const float stub = glm::clamp(player.burns / STUB, 0.02f, 1.0f);
            renderer::Renderable* r = p.draw(player.smokes == Brand::RoteFackel ? "cigarette_fackel" : "cigarette_stahl", mouth, rot);
            r->stretch = {0.6f + 0.4f * stub, 0.6f + 0.4f * stub, stub};
            r->outline = false;
            if (paper > 0.001f) {
                renderer::Renderable* rolled = p.draw("cigarette_paper", mouth + rot * glm::vec3(0, 0, -FILTER), rot);
                rolled->stretch = {1.0f, 1.0f, paper / PAPER};
                rolled->outline = false;
            }
            auto& c = p.app->cigarettes[index];
            c.lit = true;
            c.mouth = mouth;
            c.ahead = rot * glm::vec3(0, 0, -1);
            c.tip = mouth + c.ahead * (FILTER * stub + paper);
            const float glow = 1.7f + 0.7f * std::sin(float(p.app->clock) * 2.1f + float(index)) * std::sin(float(p.app->clock) * 0.9f);
            renderer::Renderable* ember = p.draw("cigarette_ember", c.tip, rot);
            ember->tint = {glow, glow * 0.8f, glow * 0.6f, 1.0f};
            ember->scale = 0.5f + 0.5f * stub;
            ember->outline = false;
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

        // MOV-09: which clip the whole body plays, and how fast.
        struct Gait { const char* clip; float rate; };
        Gait gait_of(const Player& player, bool cheering) {
            if (player.dead > 0.0f || player.knocked > 0.0f) return {"lie", 1.0f};
            if (player.vehicle != NOBODY) return {"sit", 1.0f};
            if (!(player.flags & PlayerGrounded)) return {"air", 1.0f};
            const glm::vec3 local = glm::inverse(yaw_quat(player.yaw)) * player.vel;
            const float speed = glm::length(glm::vec2(local.x, local.z));
            // the feet keep up with the ground; walking backwards plays the clip backwards
            const float way = local.z > 0.3f * speed ? -1.0f : 1.0f;
            if (speed > 0.5f * (tune::RAT_WALK + tune::RAT_SPRINT)) return {"run", way * speed / 4.6f};
            if (speed > 0.3f) return {"walk", way * std::max(0.5f, speed / 2.6f)};
            return {cheering ? "cheer" : "idle", 1.0f};
        }

        void draw_rat(Painter& p, const GameState& s, int index, const Player& player, const Prop* held, bool cheering, float dt) {
            const renderer::RegisteredModel* model = renderer::assets_find_model(&p.e->assets, "rat");
            if (!model || !model->skeleton) return;
            const anim::Skeleton& bones = *model->skeleton;
            RatAnim& a = p.app->anim[index];
            if (p.app->options.staged()) dt = 1.0f / 60.0f;      // the same picture every time

            const Gait gait = gait_of(player, cheering);
            anim::animator_play(&a.body, anim::find_clip(bones, gait.clip), 0.18f);
            anim::animator_advance(&a.body, dt * gait.rate);
            anim::Pose pose;
            anim::animator_pose(a.body, bones, &pose);

            // the arms do something else while the legs walk on
            const bool down = player.dead > 0.0f || player.knocked > 0.0f;
            const char* task = down || player.vehicle != NOBODY ? nullptr : held ? "carry" : player.flags & PlayerUsing ? "work" : nullptr;
            if (task) anim::animator_play(&a.arms, anim::find_clip(bones, task), 0.15f);
            anim::animator_advance(&a.arms, dt);
            a.busy += ((task ? 1.0f : 0.0f) - a.busy) * (1.0f - std::exp(-12.0f * dt));
            if (p.app->options.staged()) a.busy = task ? 1.0f : 0.0f;
            if (a.busy > 0.01f && a.arms.clip >= 0) {
                if (a.arm_mask.empty()) {
                    a.arm_mask = anim::mask_below(bones, "arm.L");
                    const std::vector<float> right = anim::mask_below(bones, "arm.R");
                    for (size_t i = 0; i < right.size(); i++) a.arm_mask[i] += right[i];
                }
                anim::Pose arms;
                anim::animator_pose(a.arms, bones, &arms);
                pose_blend(&pose, arms, a.busy, &a.arm_mask);
            }

            // looks where the player looks, and reaches there with a load
            const int head = anim::find_joint(bones, "head");
            const bool seated = !down && player.vehicle < tune::VEHICLES;
            const glm::quat seat = seated ? vehicle_seat(s, player.vehicle) : glm::quat(1, 0, 0, 0);
            float look = 0.0f;
            if (seated) {
                // VEH-01: the body sits still, only the head turns, as far as a neck allows. Eased, because it has
                // to change sides when the view passes behind the back.
                const glm::vec3 ahead = seat * glm::vec3(0, 0, -1);
                look = glm::clamp(std::remainder(player.yaw - std::atan2(ahead.x, -ahead.z), glm::two_pi<float>()), -1.25f, 1.25f);
            }
            a.look = seated && !p.app->options.staged() ? a.look + (look - a.look) * (1.0f - std::exp(-10.0f * dt)) : look;
            // SIT-03: nods with every cough
            const float since = std::fmod(tune::SICK_SECONDS - player.sick, tune::COUGH_EVERY);
            const float cough = player.sick > 0.0f && since < 0.55f ? 0.55f * std::fabs(std::sin(since / 0.55f * glm::two_pi<float>())) : 0.0f;
            if (!down) {
                pose[size_t(head)].rot = pose[size_t(head)].rot * yaw_quat(a.look) * about(X, glm::clamp(player.pitch, -0.7f, 0.7f) - cough);
                if (held)
                    for (const char* arm : {"arm.L", "arm.R"}) {
                        glm::quat& q = pose[size_t(anim::find_joint(bones, arm))].rot;
                        q = about(X, player.pitch * 0.6f) * q;
                    }
            }
            anim::Matrices joints;
            anim::pose_to_model(bones, pose, &joints);
            anim::pose_to_skin(bones, pose, &a.skin);

            glm::vec3 root = player.pos - glm::vec3(0, tune::RAT_FEET, 0);
            glm::quat facing = yaw_quat(player.yaw);
            if (seated) {                                    // leans with the vehicle on a slope
                facing = seat;
                root = vehicle_eye(s, player.vehicle) - seat * glm::vec3(0, tune::RAT_EYE + tune::RAT_FEET, 0);
            }
            glm::vec3 stretch(1.0f);
            if (down) {
                facing = facing * about(X, glm::half_pi<float>());
                const bool flat = player.dead > 0.0f && (player.cause == Death::Crushed || player.cause == Death::RunOver);
                if (flat) stretch = {1.4f, 1.3f, 0.1f};      // a pancake with a hat on
                root.y += flat ? 0.05f : player.dead > 0.0f && player.cause == Death::Drowned ? std::max(0.25f, tune::WATER_LEVEL - root.y) : 0.25f;
            }
            renderer::Renderable* body = p.draw("rat", root, facing);
            body->joints = &a.skin;
            body->stretch = stretch;

            const glm::mat4& neck = joints[size_t(head)];
            p.draw("rat_hat", root + facing * (stretch * glm::vec3(neck[3])), facing * glm::quat_cast(glm::mat3(neck)))->tint = HAT_COLOURS[index];
            if (player.muddy > 0.0f && !down) {               // ASM-13
                const glm::quat face = facing * glm::quat_cast(glm::mat3(neck));
                p.draw("mortar_dollop", root + facing * glm::vec3(neck[3]) + face * glm::vec3(0, 0.12f, -0.2f), face * about(X, -1.2f))->scale = 0.9f + 0.6f * player.muddy / tune::MUD_SECONDS;
            }
            if (player.smokes != Brand::None && !down) {
                const glm::quat face = facing * glm::quat_cast(glm::mat3(neck));
                draw_cigarette(p, index, player, root + facing * glm::vec3(neck[3]) + face * glm::vec3(0.045f, 0.045f, -0.27f), face * about(Y, -0.35f) * about(X, -0.12f));
            }
        }

        // How a land looks: its sky and its sun.
        struct Look {
            glm::vec3 sky, ambient, sun_from, sun;
            float sun_strength, fog;
        };
        Look look_of(Land land) {
            switch (land) {
                case Land::Tundra: return {{0.8f, 0.86f, 0.92f}, {0.5f, 0.54f, 0.64f}, {0.75f, 0.55f, 0.3f}, {0.95f, 0.95f, 1.0f}, 0.62f, 140.0f};
                case Land::Steppe: return {{0.95f, 0.84f, 0.66f}, {0.5f, 0.45f, 0.42f}, {-0.4f, 0.9f, 0.25f}, {1.0f, 0.92f, 0.75f}, 0.8f, 210.0f};
                case Land::City: return {{0.74f, 0.77f, 0.8f}, {0.47f, 0.47f, 0.52f}, {0.6f, 0.9f, -0.35f}, {0.72f, 0.66f, 0.56f}, 0.9f, 170.0f};
                case Land::Bog: return {{0.66f, 0.7f, 0.62f}, {0.46f, 0.48f, 0.46f}, {-0.6f, 0.6f, 0.45f}, {0.72f, 0.68f, 0.5f}, 0.7f, 105.0f};
                case Land::Bureau: return {{0.1f, 0.08f, 0.07f}, {0.52f, 0.47f, 0.4f}, {0.2f, 1.0f, 0.35f}, {1.0f, 0.9f, 0.7f}, 0.25f, 0.0f};
                default: return {{0.62f, 0.78f, 0.9f}, {0.45f, 0.45f, 0.52f}, {0.5f, 1.0f, 0.7f}, {0.62f, 0.58f, 0.5f}, 1.0f, 190.0f};
            }
        }

        void light_up(App* app, engine::Engine* e, Land land) {
            renderer::Renderer& r = e->renderer;
            const Look look = look_of(land);
            r.settings.sky = look.sky;
            r.settings.ambient = look.ambient;
            r.settings.fog_distance = app->options.view == "map" ? 0.0f : look.fog;
            r.settings.shadows_enabled = land != Land::Bureau;
            renderer::renderer_clear_lights(&r);
            renderer::Light sun;
            sun.vec = glm::normalize(look.sun_from);
            sun.color = look.sun;
            sun.intensity = look.sun_strength;
            renderer::renderer_add_light(&r, sun);
            if (land != Land::Bureau) return;
            for (const glm::vec3& at : {glm::vec3(-0.2f, 1.85f, 0.0f), glm::vec3(-1.9f, 1.0f, 0.0f)}) {
                renderer::Light l;
                l.type = renderer::Light::Point;
                l.vec = at;
                l.color = at.x < -1.0f ? glm::vec3(0.4f, 1.0f, 0.5f) : glm::vec3(1.0f, 0.85f, 0.55f);
                l.intensity = at.x < -1.0f ? 0.16f : 0.42f;
                l.range = at.x < -1.0f ? 1.8f : 6.0f;
                renderer::renderer_add_light(&r, l);
            }
        }

        void draw_backdrop(Painter& p, const World& world) {
            const Land land = world.land;
            p.draw("land", glm::vec3(0.0f))->outline = false;
            p.draw("road", glm::vec3(0.0f))->outline = false;
            if (world.river || world.pools) {
                const float swell = world.river ? 0.03f : 0.01f;
                renderer::Renderable* water = p.draw("water", {0, tune::WATER_LEVEL + std::sin(float(p.app->clock) * 0.8f) * swell, 0});
                water->tint = {1, 1, 1, world.river ? 0.78f : 0.86f};
                water->outline = false;
            }
            for (const Placed& d : scenery(world)) {
                const bool tuft = d.kind == Decor::Grass || d.kind == Decor::Hay || d.kind == Decor::Reeds;
                if (tuft && glm::distance(d.pos, p.app->camera) > 55.0f) continue;
                renderer::Renderable* r = p.draw(decor_model(d.kind), d.pos, decor_rotation(d));
                r->scale = d.scale;
                if (tuft || d.kind == Decor::Fence || d.kind == Decor::Drift || d.kind == Decor::ParkingBay) r->outline = false;
                if (land == Land::Steppe && d.kind == Decor::Rock) r->tint = {1.25f, 0.95f, 0.7f, 1.0f};
                if (land == Land::Bog && (d.kind == Decor::Pine || d.kind == Decor::Grass || d.kind == Decor::Bush)) r->tint = {0.95f, 0.8f, 0.6f, 1.0f};
            }
        }

        // The same list the collision is made of.
        void draw_things(Painter& p, int level) {
            for (const StaticThing& t : level_things(level)) {
                renderer::Renderable* r = p.draw(t.model, t.pos, yaw_quat(t.yaw));
                r->scale = t.scale;
                if (level == BUREAU && glm::length(t.pos) == 0.0f && t.model[6] == 0) r->outline = false;   // the walls
            }
        }

        void draw_bureau(Painter& p) {
            draw_things(p, BUREAU);
            const float flicker = 1.0f + 0.06f * std::sin(float(p.app->clock) * 23.0f);
            renderer::Renderable* tube = p.draw("bureau_screen", BUREAU_SCREEN);
            tube->tint = {1.2f * flicker, 2.2f * flicker, 1.4f * flicker, 1.0f};
            tube->outline = false;
        }

        renderer::Renderable* draw_rope(Painter& p, glm::vec3 from, glm::vec3 to, float thickness = 1.0f) {
            const glm::vec3 d = to - from;
            renderer::Renderable* rope = p.draw("crane_cable", from, aim(d) * about(X, glm::half_pi<float>()));
            rope->stretch = {thickness, std::max(0.01f, glm::length(d)), thickness};
            rope->outline = false;
            return rope;
        }

        // VEH-02: everything of the mobile crane above and beside its carrier. The numbers are those of
        // art/vehicles/mobile_crane.blend. `body` draws in the paint of the model.
        template <class Body>
        void draw_crane(Painter& p, const GameState& s, int which, float dt, const Body& body) {
            const Vehicle& v = s.vehicles[which];
            const auto at = [&](glm::vec3 local) { return v.pos + v.rot * local; };
            const glm::quat house = v.rot * yaw_quat(v.swing), boom = house * about(X, v.lift);
            const glm::vec3 pivot = at(BOOM_PIVOT), foot = at({BOOM_PIVOT.x, 0, BOOM_PIVOT.z});
            body("crane_body", v.pos, v.rot);
            body("crane_house", foot, house);
            body("boom_outer", pivot, boom);

            // sections slide out of the outer one evenly, thinner and thinner
            constexpr float MOUTH = 4.2f;
            const int sections = v.model > 1 ? 4 : 3;
            const char* const names[] = {"boom_1", "boom_2", "boom_3", "boom_4"};
            for (int i = 0; i < sections; i++)
                p.draw(names[i], pivot + boom * glm::vec3(0, 0, -(MOUTH + (v.reach - MOUTH) * float(i + 1) / float(sections))), boom);
            const glm::vec3 tip = boom_tip(v);
            body("boom_head", tip, boom);

            // the cylinder that lifts the boom
            const glm::vec3 low = foot + house * glm::vec3(0, 1.55f, -0.45f), high = pivot + boom * glm::vec3(0, -0.3f, -1.9f);
            p.draw("crane_barrel", low, aim(high - low));
            p.draw("crane_piston", high, aim(low - high));

            // rope: off the winch, over the guide on the boom's mouth and the head, two falls down to the hook block
            const glm::vec3 guide = pivot + boom * glm::vec3(0, 0.43f, -4.12f), side = house * glm::vec3(0.09f, 0, 0);
            draw_rope(p, foot + house * glm::vec3(0, 2.79f, 0.86f), guide, 0.8f);
            draw_rope(p, guide, tip + boom * glm::vec3(0, 0.18f, 0), 0.8f);
            for (float k : {-1.0f, 1.0f}) draw_rope(p, tip + side * k, v.hoist.hook + glm::vec3(0, 0.42f, 0) + side * k, 0.8f);
            p.draw("crane_hook", v.hoist.hook, yaw_quat(vehicle_yaw(s, which)));

            // outriggers come out and stand on the ground while the boom is in use
            float& out = p.app->outriggers[which];
            out = out < 0.0f ? float(v.working) : glm::clamp(out + (v.working ? dt : -dt) / 0.8f, 0.0f, 1.0f);
            const float slide = std::min(1.0f, out * 2.0f), down = std::max(0.0f, out * 2.0f - 1.0f);
            for (float z : {0.3f, 2.56f})
                for (float k : {-1.0f, 1.0f}) {
                    const float x = k * (1.06f + 0.5f * slide);
                    body("crane_leg", at({x, 0.8f, z}), v.rot * about(Y, k > 0.0f ? 0.0f : glm::pi<float>()));
                    const glm::vec3 under = at({x, 0, z});
                    const float ground = glm::clamp(ground_height(world_of(s), under.x, under.z) - under.y, -0.2f, 0.4f);
                    p.draw("crane_jack", at({x, glm::mix(0.45f, ground, down), z}), v.rot);
                }
        }

        // VEH-13: the same for the ultra heavy crane, whose arm has five sections. The numbers are those of
        // art/vehicles/titan_crane.blend.
        void draw_titan(Painter& p, const GameState& s, int which, float dt) {
            const Vehicle& v = s.vehicles[which];
            const auto at = [&](glm::vec3 local) { return v.pos + v.rot * local; };
            const glm::quat house = v.rot * yaw_quat(v.swing), boom = house * about(X, v.lift);
            const glm::vec3 pivot = at(TITAN_PIVOT), foot = at({TITAN_PIVOT.x, 0, TITAN_PIVOT.z});
            p.draw("titan_body", v.pos, v.rot);
            p.draw("titan_house", foot, house);
            p.draw("titan_boom", pivot, boom);
            const char* const names[tune::TITAN_SECTIONS] = {"titan_1", "titan_2", "titan_3", "titan_4", "titan_5"};
            for (int i = 0; i < tune::TITAN_SECTIONS; i++)
                p.draw(names[i], pivot + boom * glm::vec3(0, 0, -(TITAN_MOUTH + (v.reach - TITAN_MOUTH) * float(i + 1) / float(tune::TITAN_SECTIONS))), boom);
            const glm::vec3 tip = boom_tip(v);
            p.draw("titan_head", tip, boom);

            for (float x : {-0.28f, 0.28f}) {                           // two cylinders lift it
                const glm::vec3 low = foot + house * glm::vec3(x, 1.75f, -1.0f), high = pivot + boom * glm::vec3(x, -0.42f, -2.6f);
                p.draw("crane_barrel", low, aim(high - low))->stretch = {1.3f, 1.3f, 1.18f};
                p.draw("crane_piston", high, aim(low - high))->stretch = {1.3f, 1.3f, 1.18f};
            }
            // off the winch, over the mouth and the head, four falls down to the hook block
            const glm::vec3 guide = pivot + boom * glm::vec3(0, 0.62f, -5.5f);
            draw_rope(p, foot + house * glm::vec3(0, 3.03f, 0.95f), guide);
            draw_rope(p, guide, tip + boom * glm::vec3(0, 0.27f, -0.08f));
            const glm::quat level = yaw_quat(vehicle_yaw(s, which));
            for (float x : {-0.1f, 0.1f})
                for (float z : {-0.11f, 0.11f}) draw_rope(p, tip + level * glm::vec3(x, 0, z), v.hoist.hook + level * glm::vec3(x, 0.7f, z));
            p.draw("titan_hook", v.hoist.hook, level);

            float& out = p.app->outriggers[which];
            out = out < 0.0f ? float(v.working) : glm::clamp(out + (v.working ? dt : -dt) / 1.4f, 0.0f, 1.0f);
            const float slide = std::min(1.0f, out * 2.0f), down = std::max(0.0f, out * 2.0f - 1.0f);
            for (float z : {-0.55f, 3.78f})
                for (float k : {-1.0f, 1.0f}) {
                    const float x = k * (1.1f + 1.25f * slide);
                    p.draw("titan_leg", at({x, 0.8f, z}), v.rot * about(Y, k > 0.0f ? 0.0f : glm::pi<float>()));
                    const glm::vec3 under = at({x, 0, z});
                    const float ground = glm::clamp(ground_height(world_of(s), under.x, under.z) - under.y, -0.3f, 0.5f);
                    p.draw("titan_jack", at({x, glm::mix(0.42f, ground, down), z}), v.rot);
                }
        }

        // VEH-05: boom, stick and the hydraulic cylinders that move them. The numbers are those of
        // art/vehicles/excavator.blend. `body` draws in the paint of the model.
        template <class Body>
        void draw_arm(Painter& p, const Vehicle& v, const Body& body) {
            // two bones in the plane of the house; the elbow is always the upper one of the two that fit
            constexpr float L1 = 2.3f, L2 = 2.0f;
            const glm::quat house = v.rot * yaw_quat(v.swing);
            const glm::vec3 root = ARM_PIVOT, wrist(0.0f, v.lift + 0.3f, -v.reach + 0.1f), to = wrist - root;
            const float d = glm::clamp(glm::length(to), 0.4f, L1 + L2 - 0.02f);
            const float bend = std::acos(glm::clamp((L1 * L1 + d * d - L2 * L2) / (2.0f * L1 * d), -1.0f, 1.0f));
            const glm::quat boom = about(X, std::atan2(to.y, -to.z) + bend);
            const glm::vec3 elbow = root + boom * glm::vec3(0, 0, -L1), fore = wrist - elbow;
            const glm::quat stick = about(X, std::atan2(fore.y, -fore.z));      // not aim(): it turns over when the arm curls in
            body("digger_boom", v.pos + house * root, house * boom);
            body("digger_stick", v.pos + house * elbow, house * stick);

            // a cylinder between two pins of the house; barrel and piston are 1 m long and overlap in every pose of the arm
            const auto ram = [&](glm::vec3 low, glm::vec3 high, float barrel, float piston, float thick) {
                const glm::quat along = house * aim(high - low), back = house * aim(low - high);
                p.draw("digger_barrel", v.pos + house * low, along)->stretch = {thick, thick, barrel};
                p.draw("digger_piston", v.pos + house * high, back)->stretch = {thick, thick, piston};
            };
            for (float x : {-0.2f, 0.2f}) ram({x, 0.82f, -0.98f}, root + boom * glm::vec3(x, 0.16f, -0.95f), 0.72f, 0.76f, 0.95f);
            ram(root + boom * glm::vec3(0, 0.6f, -0.8f), elbow + stick * glm::vec3(0, 0.12f, 0.35f), 1.1f, 1.15f, 1.05f);
            const glm::vec3 scoop(0.0f, v.lift, -v.reach);
            ram(elbow + stick * glm::vec3(0, 0.24f, -0.35f), scoop + glm::vec3(0, 0.42f, -0.12f), 1.05f, 1.0f, 0.85f);
        }

        // Chains from the hook to a load that hangs level.
        void draw_sling(Painter& p, const GameState& s, const Hoist& h) {
            const Prop* load = find_prop(s, h.attached);
            if (!load || glm::distance(load->pos + load->rot * lift_points(load->kind)[0], h.hook) > 0.25f) return;
            const glm::vec3 half = prop_half_extents(load->kind);
            if (load->kind == Kind::PanelStairs) {                       // from the eyes on the half landing and the edge of the top step
                for (const glm::vec3& eye : {glm::vec3(-1.0f, 0.1f, -1.05f), glm::vec3(1.0f, 0.1f, -1.05f), glm::vec3(0.61f, 0.98f, 0.5f), glm::vec3(-0.61f, -0.78f, 0.5f)})
                    draw_rope(p, h.hook, load->pos + load->rot * eye, 0.8f);
                return;
            }
            const float z = is_slab(load->kind) ? half.z * 0.75f : 0.0f;
            for (float a : {-1.0f, 1.0f})
                for (float b : {-1.0f, 1.0f}) {
                    if (z == 0.0f && b > 0.0f) continue;
                    const glm::vec3 d = load->pos + load->rot * glm::vec3(a * half.x * 0.75f, half.y, b * z) - h.hook;
                    draw_rope(p, h.hook, h.hook + d, 0.8f);
                }
        }

        // VEH-09: where the beacons stand on the roof. The excavator's turns with its house.
        std::vector<glm::vec3> beacon_mounts(VehicleKind kind) {
            switch (kind) {
                case VehicleKind::Crane: return {{-0.72f, 2.48f, -2.35f}, {0.72f, 2.48f, -2.35f}};
                case VehicleKind::Truck: return {{-0.65f, 2.48f, -1.9f}, {0.65f, 2.48f, -1.9f}};
                case VehicleKind::Cargo: return {{-0.8f, 2.52f, -1.8f}, {0.8f, 2.52f, -1.8f}};
                case VehicleKind::Titan: return {{-0.95f, 2.9f, -3.5f}, {0.95f, 2.9f, -3.5f}};
                default: return {{-0.46f, 2.4f, 0.25f}};
            }
        }

        void draw_beacons(Painter& p, const Vehicle& v, int i) {
            const glm::quat rot = v.kind == VehicleKind::Digger ? v.rot * yaw_quat(v.swing) : v.rot;
            const float angle = std::fmod(float(p.app->clock) * 5.0f + float(i) * 1.3f, glm::two_pi<float>());
            const std::vector<glm::vec3> mounts = beacon_mounts(v.kind);
            glm::vec3 middle(0.0f);
            for (size_t k = 0; k < mounts.size(); k++) {
                const glm::vec3 at = v.pos + rot * mounts[k];
                middle += at / float(mounts.size());
                p.draw("beacon_base", at, rot);
                renderer::Renderable* dome = p.draw("beacon_dome", at, rot);
                if (!v.beacon) { dome->tint = {0.75f, 0.75f, 0.75f, 1.0f}; continue; }
                dome->tint = {1.9f, 1.7f, 1.5f, 1.0f};
                renderer::Renderable* beam = p.draw("beacon_beam", at, rot * about(Y, k % 2 ? -angle : angle));
                beam->tint = {1.9f, 1.6f, 0.9f, 0.6f};
                beam->outline = false;
            }
            if (!v.beacon) return;
            // the light sweeps over whatever stands around
            renderer::Light l;
            l.type = renderer::Light::Point;
            l.vec = middle + rot * glm::vec3(std::cos(angle) * 1.6f, 0.4f, std::sin(angle) * 1.6f);
            l.color = {1.0f, 0.6f, 0.15f};
            l.intensity = 0.3f;
            l.range = 6.0f;
            renderer::renderer_add_light(&p.e->renderer, l);
        }

        void draw_vehicles(Painter& p, const GameState& s, float dt) {
            App& app = *p.app;
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                if (!v.model) continue;
                const auto at = [&](glm::vec3 local) { return v.pos + v.rot * local; };
                const glm::quat house = v.rot * yaw_quat(v.swing);
                draw_beacons(p, v, i);
                app.wheel_spin[i] = std::fmod(app.wheel_spin[i] + glm::dot(v.vel, v.rot * glm::vec3(0, 0, -1)) * dt / 0.42f, glm::two_pi<float>());
                if (v.kind != VehicleKind::Digger) {
                    glm::vec3 left(0.0f);
                    int n = 0;
                    for (const physics::WheelDesc& w : vehicle_wheels(v.kind)) {
                        renderer::Renderable* r = p.draw("wheel", at(w.pos - glm::vec3(0, v.wheel_drop, 0)),
                                                         v.rot * about(Y, w.steer ? -v.steer * 0.6f : 0.0f) * about(X, -app.wheel_spin[i]));
                        r->scale = w.radius;
                        if (n++ % 2 == 0) { left = w.pos; continue; }
                        const glm::vec3 middle = (left + w.pos) * 0.5f - glm::vec3(0, v.wheel_drop, 0);
                        p.draw("axle", at(middle), v.rot)->stretch = {w.pos.x - left.x, 1.0f, 1.0f};
                    }
                }
                // SHOP-02: the heavy ones have a paint of their own
                const glm::vec4 paints[tune::VEHICLE_KINDS] = {{1.25f, 0.6f, 0.45f, 1}, {1.9f, 1.15f, 0.6f, 1}, {1.15f, 2.1f, 0.6f, 1}, {0.7f, 0.9f, 1.9f, 1}, glm::vec4(1.0f)};
                const auto body = [&](const char* model, glm::vec3 pos, glm::quat rot) {
                    if (v.model > 1) p.draw(model, pos, rot)->tint = paints[int(v.kind)];
                    else p.draw(model, pos, rot);
                };
                switch (v.kind) {
                    case VehicleKind::Crane:
                        draw_crane(p, s, i, dt, body);
                        draw_sling(p, s, v.hoist);
                        break;
                    case VehicleKind::Titan:
                        draw_titan(p, s, i, dt);
                        draw_sling(p, s, v.hoist);
                        break;
                    case VehicleKind::Truck: {
                        body("truck_body", v.pos, v.rot);
                        if (v.mixer.state == MixerState::Mixing) app.truck_drum[i] += dt * 4.0f;
                        else if (v.driver != NOBODY) app.truck_drum[i] += dt * 0.8f;
                        p.draw("truck_drum", at({0, 1.66f, 0.52f}), v.rot * about(X, 1.33f) * about(Y, app.truck_drum[i]));
                        p.draw("truck_chute", at(CHUTE_PIVOT), house);
                        if (v.working && v.mixer.state == MixerState::Ready) {
                            const glm::vec3 tip = chute_tip(v);
                            renderer::Renderable* mark = p.draw("concrete_fill", {tip.x, ground_height(world_of(s), tip.x, tip.z) + 0.2f, tip.z});
                            mark->stretch = {0.3f, 0.02f, 0.3f};
                            mark->tint = {0.3f, 0.1f, 0.1f, 0.6f};
                        }
                        break;
                    }
                    case VehicleKind::Cargo:
                        body("cargo_body", v.pos, v.rot);
                        break;
                    case VehicleKind::Digger: {
                        p.draw("digger_tracks", v.pos, v.rot);
                        body("digger_house", v.pos, house);
                        draw_arm(p, v, body);
                        const glm::vec3 scoop = bucket_at(v);
                        p.draw("digger_bucket", scoop, house);
                        if (v.loads) p.draw(v.load == Kind::Sand ? "sand" : "gravel", scoop + glm::vec3(0, 0.05f, 0), house)->stretch = {1.5f, 1.1f, 1.2f};
                        break;
                    }
                }
            }
        }

        float dice(App& app, float from, float to) {
            app.puff_dice = app.puff_dice * 1664525u + 1013904223u;
            return from + (to - from) * float(app.puff_dice >> 8) / float(1u << 24);
        }

        // Counts up to the next puff; true whenever one is due.
        bool puff_due(const App& app, float& count, float per_second, float dt, size_t most) {
            count += per_second * dt;
            if (count < 1.0f || app.puffs.size() >= most) { count = std::min(count, 1.0f); return false; }
            count -= 1.0f;
            return true;
        }

        // VEH-12: thin grey smoke out of the exhaust pipe while the engine runs. More and darker the harder it works, and
        // one dark cough when it starts. Mouths and directions of the pipes are those of art/vehicles/*.blend.
        void smoke_exhausts(App& app, const GameState& s, float dt) {
            const struct { glm::vec3 mouth, way; } pipes[tune::VEHICLE_KINDS] = {
                {{-0.60f, 2.34f, -0.87f}, {0, 0.90f, 0.44f}}, {{-0.70f, 2.66f, -1.01f}, {0, 0.60f, 0.80f}},
                {{0.60f, 2.06f, 0.73f}, {0, 0.60f, 0.80f}}, {{0.80f, 2.69f, -0.67f}, {0, 0.70f, 0.71f}},
                {{0.95f, 3.02f, -2.2f}, {0, 0.75f, 0.66f}}};
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                const MotorSound& m = app.motors[i];
                const bool staged = app.options.staged();
                const float since = staged ? 10.0f : float(app.clock - m.started);
                if (!v.model || v.driver == NOBODY || !(m.running || staged) || since < 0.7f) continue;      // the starter still turns
                if (glm::distance(v.pos, app.camera) > 60.0f) continue;
                const float work = staged ? 0.4f : glm::clamp(m.revs - 1.0f, 0.0f, 1.0f), cough = since < 1.3f ? 1.0f : 0.0f;
                const glm::quat rot = v.kind == VehicleKind::Digger ? v.rot * yaw_quat(v.swing) : v.rot;
                const auto& pipe = pipes[int(v.kind)];
                const float speed = glm::length(v.vel);
                while (puff_due(app, app.smoke_due[i], 9.0f + 13.0f * work + 14.0f * cough + 1.5f * speed, dt, 600)) {
                    const glm::vec3 stray(dice(app, -0.12f, 0.12f), dice(app, -0.05f, 0.05f), dice(app, -0.12f, 0.12f));
                    const float shade = 0.5f - 0.2f * work - 0.25f * cough;
                    const glm::vec3 from = v.pos + rot * pipe.mouth - v.vel * dice(app, 0.0f, dt);     // no gaps at speed
                    app.puffs.push_back({from, rot * pipe.way * dice(app, 0.7f, 1.0f) * (1.0f + work + 0.6f * cough) + stray + v.vel * 0.4f,
                                         0.0f, dice(app, 1.0f, 1.7f) + 0.4f * work, 0.13f, dice(app, 0.3f, 0.44f), 0.5f + 0.2f * work + 0.2f * cough,
                                         dice(app, 0.0f, 6.28f), glm::vec3(shade, shade, shade * 1.05f)});
                }
            }
        }

        // SIT-02: a thread of smoke from the tip, and a cloud out of the mouth every few seconds.
        void smoke_cigarettes(App& app, const GameState& s, float dt) {
            for (int i = 0; i < tune::MAX_PLAYERS; i++) {
                auto& c = app.cigarettes[i];
                if (!c.lit || !s.players[i].active || glm::distance(c.tip, app.camera) > 30.0f) continue;
                const glm::vec3 grey(0.85f, 0.87f, 0.92f);
                while (puff_due(app, c.due, 9.0f, dt, 600))
                    app.puffs.push_back({c.tip, {dice(app, -0.03f, 0.03f), 0.22f, dice(app, -0.03f, 0.03f)}, 0.0f, dice(app, 0.9f, 1.5f), 0.025f, 0.08f, 0.5f, dice(app, 0.0f, 6.28f), grey});
                c.breath = std::fmod(c.breath + dt, 5.5f);
                if (c.breath > 4.9f)
                    app.puffs.push_back({c.mouth + c.ahead * 0.05f, c.ahead * dice(app, 0.5f, 0.9f) + s.players[i].vel * 0.6f + glm::vec3(dice(app, -0.1f, 0.1f), 0.05f, dice(app, -0.1f, 0.1f)),
                                         0.0f, dice(app, 0.8f, 1.4f), 0.05f, 0.22f, 0.16f, dice(app, 0.0f, 6.28f), grey});
            }
        }

        // PRD-15: steam blows out of the nozzles around a mold and out of the relief pipe on its boiler. It rises, slows
        // down, spreads and drifts with the wind. Wet concrete is warm: a little comes off it with the valve shut, too.
        void blow_steam(App& app, const GameState& s, float dt) {
            constexpr size_t MOST = 480;
            for (int i = 0; i < tune::MOLDS; i++) {
                const Mold& m = s.molds[i];
                const Prop* body = find_prop(s, m.prop);
                const bool on = body && s.steam[i];
                float& open = app.steam_open[i];
                open += ((on ? 1.0f : 0.0f) - open) * (1.0f - std::exp(-(on ? 3.5f : 1.8f) * dt));
                if (!on && open < 0.01f) open = 0.0f;
                if (!body || glm::distance(body->pos, app.camera) > 60.0f) continue;
                const auto at = [&](glm::vec3 local) { return body->pos + body->rot * local; };
                const float x = 1.37f, z = is_wide(m.type) ? 2.69f : 1.37f;
                const auto due = [&](float& count, float per_second) { return puff_due(app, count, per_second, dt, MOST); };
                while (due(app.steam_due[i], 46.0f * open * (x + z) / (2.0f * x))) {
                    const bool along = dice(app, 0.0f, x + z) < z;       // which side of the frame
                    const float side = dice(app, 0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
                    const glm::vec3 from = along ? glm::vec3(side * x, 0.46f, dice(app, -z, z)) : glm::vec3(dice(app, -x, x), 0.46f, side * z);
                    const glm::vec3 out = body->rot * (along ? glm::vec3(-side, 0, 0) : glm::vec3(0, 0, -side));
                    app.puffs.push_back({at(from), out * dice(app, -0.25f, 0.75f) + glm::vec3(dice(app, -0.15f, 0.15f), dice(app, 0.5f, 1.1f), dice(app, -0.15f, 0.15f)),
                                         0.0f, dice(app, 1.5f, 2.9f), 0.17f, dice(app, 0.3f, 0.5f), 0.62f * open, dice(app, 0.0f, 6.28f)});
                }
                while (due(app.jet_due[i], 44.0f * open)) {              // thin and fast
                    const glm::vec3 way = body->rot * glm::normalize(glm::vec3(dice(app, -0.1f, 0.1f), 1.7f, 1.0f + dice(app, -0.1f, 0.1f)));
                    app.puffs.push_back({at({-1.6f, 0.83f, 0.74f}), way * dice(app, 2.6f, 3.4f) * open, 0.0f, dice(app, 0.6f, 1.1f), 0.07f, 0.55f, 0.6f * open, dice(app, 0.0f, 6.28f)});
                }
                if (m.buckets >= buckets_for(m) && m.cure < 1.0f)
                    while (due(app.wisp_due[i], 3.0f))
                        app.puffs.push_back({at({dice(app, -1.1f, 1.1f), 0.4f, dice(app, -z + 0.25f, z - 0.25f)}), {0.0f, dice(app, 0.15f, 0.3f), 0.0f},
                                             0.0f, dice(app, 2.0f, 3.2f), 0.12f, 0.14f, 0.26f, dice(app, 0.0f, 6.28f)});
            }
            const glm::vec3 wind(0.28f, 0.0f, 0.12f);
            for (Puff& f : app.puffs) {
                f.age += dt;
                const glm::vec3 eddy(std::sin(f.turn * 5.0f + f.age * 2.3f), 0.0f, std::cos(f.turn * 3.0f + f.age * 1.9f));
                const glm::vec3 want = wind + eddy * 0.16f + glm::vec3(0, 0.42f, 0);      // what the air around it does
                f.vel += (want - f.vel) * (1.0f - std::exp(-2.6f * dt));
                f.pos += f.vel * dt;
                f.size += f.growth * dt;
            }
            std::erase_if(app.puffs, [](const Puff& f) { return f.age >= f.life; });
        }

        void draw_steam(Painter& p, const GameState& s, float dt) {
            App& app = *p.app;
            if (app.options.staged()) {                                  // the same picture every time
                app.puffs.clear();
                app.puff_dice = 1;
                for (auto& c : app.cigarettes) c.due = c.breath = 0.0f;
                for (int i = 0; i < 180; i++) {
                    smoke_exhausts(app, s, 1.0f / 60.0f);
                    smoke_cigarettes(app, s, 1.0f / 60.0f);
                    blow_steam(app, s, 1.0f / 60.0f);
                }
            } else {
                smoke_exhausts(app, s, std::min(dt, 0.1f));
                smoke_cigarettes(app, s, std::min(dt, 0.1f));
                blow_steam(app, s, std::min(dt, 0.1f));
            }
            for (auto& c : app.cigarettes) c.lit = false;               // the rats light them again below
            // translucent: the far ones first
            std::sort(app.puffs.begin(), app.puffs.end(), [&](const Puff& a, const Puff& b) { return glm::distance(a.pos, app.camera) > glm::distance(b.pos, app.camera); });
            for (const Puff& f : app.puffs) {
                const float t = f.age / f.life;
                const float near = glm::smoothstep(0.4f, 1.8f, glm::distance(f.pos, app.camera));      // nobody works blind
                const float alpha = f.density * glm::smoothstep(0.0f, 0.12f, t) * (1.0f - t) * (1.0f - 0.4f * t) * near;
                if (alpha < 0.004f) continue;
                renderer::Renderable* r = p.draw("steam_puff", f.pos, about(Y, f.turn + f.age * 0.5f) * about(X, f.turn * 2.0f));
                r->scale = f.size;
                r->soft = true;
                r->tint = glm::vec4(f.colour, alpha);
            }
        }

        // The tap drips; when a bucket is filled the water runs for a moment.
        void draw_tap_water(Painter& p, const GameState& s) {
            App& app = *p.app;
            const Base& base = base_of(s);
            const glm::vec3 tap = base.tap, front = 0.25f * forward_of(base.tap_yaw);      // from the pipe to under the spout
            if (glm::distance(tap, app.camera) > 40.0f) return;
            const float spout = 0.92f, water = 0.052f;
            const glm::vec3 foot = tap + front + glm::vec3(0, water, 0);
            const auto ring = [&](float t, glm::vec3 at, float widest) {
                renderer::Renderable* r = p.draw("water_ring", at);
                const float size = 0.03f + widest * t;
                r->stretch = {size, 1.0f, size};
                r->tint = {1.0f, 1.0f, 1.0f, 0.6f * (1.0f - t)};
            };
            const float ran = app.options.staged() ? 0.6f : float(app.clock - app.tap_opened);
            constexpr float RUNS = 1.1f, FALL = 0.3f;
            const float now = float(std::fmod(app.clock, 1000.0));
            if (ran >= 0.0f && ran < RUNS + FALL) {
                // the front of the water falls first, its end follows after the tap is shut
                const auto fallen = [&](float t) { return (spout - water) * glm::clamp(t / FALL, 0.0f, 1.0f) * glm::clamp(t / FALL, 0.0f, 1.0f); };
                const float top = fallen(ran - RUNS), bottom = fallen(ran);
                if (bottom - top > 0.01f) {
                    renderer::Renderable* r = p.draw("water_stream", tap + front + glm::vec3(0, spout - top, 0), about(Y, now * 9.0f));
                    const float width = 0.03f + 0.002f * std::sin(now * 31.0f);
                    r->stretch = {width, bottom - top, width};
                    r->tint = {1.6f, 1.55f, 1.55f, 0.8f};
                }
                if (ran > FALL) {
                    for (int k = 0; k < 3; k++) ring(std::fmod(now * 1.6f + float(k) / 3.0f, 1.0f), foot, 0.24f);
                    for (int k = 0; k < 9; k++) {                        // splashes
                        const float t = std::fmod(now * 2.6f + float(k) * 0.377f, 1.0f), a = float(k) * 2.4f;
                        const float reach = 0.09f + 0.05f * float(k % 3), high = 0.1f + 0.04f * float(k % 4);
                        renderer::Renderable* r = p.draw("water_drop", foot + glm::vec3(std::cos(a) * reach * t, 4.0f * high * t * (1.0f - t), std::sin(a) * reach * t));
                        r->scale = 0.022f;
                        r->outline = false;
                    }
                }
                return;
            }
            const float every = 1.9f, t = std::fmod(now, every);
            const float swell = 1.1f;                                    // hangs and grows, falls, spreads
            if (t < swell + FALL) {
                const float drop = std::max(0.0f, t - swell) / FALL;
                renderer::Renderable* r = p.draw("water_drop", tap + front + glm::vec3(0, spout - 0.01f - (spout - water) * drop * drop, 0));
                r->scale = 0.03f * std::min(1.0f, 0.2f + t / swell);
                r->outline = false;
            }
            if (t >= swell + FALL) ring((t - swell - FALL) / (every - swell - FALL), foot, 0.17f);
        }

        void draw_molds(Painter& p, const GameState& s, float dt) {
            App& app = *p.app;
            for (int i = 0; i < tune::MOLDS; i++) {
                const Mold& m = s.molds[i];
                const Prop* body = find_prop(s, m.prop);
                if (!body) continue;
                const auto at = [&](glm::vec3 local) { return body->pos + body->rot * local; };
                const float floor = MOLD_FLOOR, length = is_wide(m.type) ? 2.0f : 1.0f;
                if (m.rebar) p.draw("rebar_grid", at({0, floor + 0.04f, 0}), body->rot)->stretch = {1.0f, 1.0f, length};
                if (m.buckets > 0) {
                    const float depth = 0.14f * std::min(1.0f, float(m.buckets) / float(buckets_for(m)));
                    renderer::Renderable* fill = p.draw("concrete_fill", at({0, floor + depth / 2, 0}), body->rot);
                    fill->stretch = {2.66f, depth, 2.66f + (length - 1.0f) * tune::PANEL_PITCH};
                    fill->outline = false;
                    const float dry = 1.0f + m.cure * 0.45f - 0.12f * app.steam_open[i];      // wet with condensed steam
                    fill->tint = {dry, dry, dry, 1.0f};
                } else {
                    // a faint preview of what the mold is set to
                    renderer::Renderable* ghost = p.draw(prop_model(m.type), at({0, floor + (m.type == Kind::PanelStairs ? STAIRS_MIDDLE : 0.13f), 0}), body->rot * cast_pose(m.type));
                    ghost->tint = {1.0f, 0.85f, 0.45f, 0.28f};
                }
                p.draw("lever", at(MOLD_LEVER + glm::vec3(0, 0.03f, 0)), body->rot * about(Z, m.cure >= 1.0f ? -0.5f : 0.5f));
                // the steam gear: pipes on the rim, the valve opens two turns, the gauge climbs and trembles
                const float open = app.steam_open[i];
                p.draw(is_wide(m.type) ? "steam_pipes2" : "steam_pipes", body->pos, body->rot);
                p.draw("valve_wheel", at(MOLD_VALVE + glm::vec3(0, 0.58f, 0)), body->rot * about(Y, open * 12.5f));
                const float tremble = 0.05f * open * (std::sin(float(app.clock) * 41.0f) + std::sin(float(app.clock) * 67.0f));
                p.draw("steam_gauge", at(MOLD_VALVE + glm::vec3(0, 0.22f, -0.175f)), body->rot);
                p.draw("steam_needle", at(MOLD_VALVE + glm::vec3(0, 0.22f, -0.2f)), body->rot * about(Z, -2.1f + 3.7f * open + tremble));
            }

            // PRD-17: the drum of the small mixer turns, and leans forward once there is concrete to take
            if (const Prop* body = find_prop(s, s.mixer.prop)) {
                const Mixer& m = s.mixer.drum;
                const float lean = m.state == MixerState::Ready ? 1.35f : 0.955f;       // from upright
                app.mixer_lean = app.options.staged() ? lean : app.mixer_lean + (lean - app.mixer_lean) * (1.0f - std::exp(-4.0f * dt));
                if (m.state == MixerState::Mixing) app.mixer_drum = std::fmod(app.mixer_drum + dt * 3.2f, glm::two_pi<float>());
                const glm::vec3 pivot = body->pos + body->rot * glm::vec3(0, 0.84f, 0);
                const glm::quat axis = body->rot * about(X, -app.mixer_lean);
                p.draw("mixer_drum", pivot, axis * about(Y, app.mixer_drum));
                int inside = 0;
                for (uint8_t n : m.count) inside += n;
                const float full = m.state == MixerState::Ready ? float(m.buckets_left * tune::RECIPE_ITEMS) / float(tune::BUCKETS_PER_BATCH * tune::MIXER_CAPACITY)
                                                                : float(inside) / float(tune::MIXER_CAPACITY);
                if (inside || m.buckets_left) {
                    const float up = glm::mix(0.11f, 0.3f, glm::clamp(full, 0.0f, 1.0f)), wide = 0.31f - 0.38f * (up - 0.09f);      // the neck gets narrower
                    renderer::Renderable* fill = p.draw("mixer_fill", pivot + axis * glm::vec3(0, up, 0), axis);
                    fill->stretch = {wide, 1.0f, wide};
                    fill->outline = false;
                    if (m.state == MixerState::Loading && !m.count[IngCement]) fill->tint = {1.5f, 1.3f, 0.9f, 1.0f};               // still only sand and gravel
                }
            }

            // where the load would come down
            const auto spot = [&](glm::vec3 at) {
                renderer::Renderable* shadow = p.draw("concrete_fill", {at.x, ground_height(world_of(s), at.x, at.z) + 0.23f, at.z});
                shadow->stretch = {0.35f, 0.02f, 0.35f};
                shadow->tint = {0.3f, 0.1f, 0.1f, 0.6f};
            };
            for (const Vehicle& v : s.vehicles) if (v.model && is_crane(v.kind) && v.driver != NOBODY && v.working) spot(v.hoist.hook);
        }

        // Where two walls of a plan meet. Worked out once for each building: there can be hundreds of walls.
        struct Corner { size_t a, b; glm::vec3 at; };
        const std::vector<Corner>& corners_of(int contract) {
            static int known = -1;
            static std::vector<Corner> corners;
            if (known == contract) return corners;
            known = contract;
            corners.clear();
            const Contract& c = contract_at(contract);
            const auto wall = [](const Slot& slot) { return !is_slab(slot.kind) && slot.kind != Kind::PanelStairs; };
            for (size_t a = 0; a < c.slots.size(); a++) {
                for (size_t b = a + 1; b < c.slots.size(); b++) {
                    const Slot &u = c.slots[a], &v = c.slots[b];
                    if (!wall(u) || !wall(v) || u.storey != v.storey || std::fabs(u.yaw - v.yaw) < 0.1f) continue;
                    const Slot& along_x = u.yaw == 0.0f ? u : v;
                    const Slot& along_z = u.yaw == 0.0f ? v : u;
                    const glm::vec3 corner(along_z.pos.x, along_x.pos.y, along_x.pos.z);
                    const float half = (tune::PANEL_W + tune::PANEL_T) / 2;
                    if (std::fabs(corner.x - along_x.pos.x) > half + 0.05f || std::fabs(corner.z - along_z.pos.z) > half + 0.05f) continue;
                    corners.push_back({a, b, corner});
                }
            }
            return corners;
        }

        void draw_slots(Painter& p, const GameState& s, int local) {
            const Contract& c = contract_of(s);
            if (s.slots.size() != c.slots.size()) return;
            // the slot the panel in our paws (or on our crane) would snap into
            std::array<int, 2> target = {-1, -1};
            const Player& me = s.players[local];
            const uint16_t carried = me.vehicle < tune::VEHICLES ? s.vehicles[me.vehicle].hoist.attached : me.held;
            if (const Prop* prop = find_prop(s, carried)) target = snap_slots(s, *prop);

            for (int i = 0; i < int(c.slots.size()); i++) {
                const Slot& slot = c.slots[size_t(i)];
                if (s.slots[size_t(i)].prop) continue;
                const bool open = slot_open(c, s.slots, i);
                // upper floors only show once they can be built, to keep the site readable
                if (!open && slot.storey > 0) continue;
                renderer::Renderable* ghost = p.draw(prop_model(slot.kind), slot.pos, yaw_quat(slot.yaw));
                ghost->tint = i == target[0] || i == target[1] ? glm::vec4(0.3f, 1.8f, 0.4f, 0.65f)
                            : open ? glm::vec4(0.6f, 1.1f, 1.8f, 0.26f) : glm::vec4(0.6f, 1.1f, 1.8f, 0.08f);
            }
            // mortar fills the corner between two finished walls
            std::vector<const Prop*> wide;
            for (const Prop& prop : s.props) if ((prop.flags & PropSlotted) && is_wide(prop.kind)) wide.push_back(&prop);
            for (const Corner& k : corners_of(s.contract.id)) {
                if (!s.slots[k.a].mortared || !s.slots[k.b].mortared) continue;
                const auto fills = [&](uint16_t id) {                   // a wide wall has no gap there
                    return std::any_of(wide.begin(), wide.end(), [&](const Prop* w) { return w->id == id && glm::distance(w->pos, k.at) < 0.2f; });
                };
                if (fills(s.slots[k.a].prop) || fills(s.slots[k.b].prop)) continue;
                p.draw("mortar_post", k.at);
            }
        }

        // ASM-11 to ASM-13: the tub, mortar in the air and on the walls, and where it is still missing.
        void draw_mortar(Painter& p, const GameState& s, int local) {
            const auto surface = [&](const Prop& tub, float height, glm::vec4 tint) {
                renderer::Renderable* r = p.draw("concrete_fill", tub.pos + tub.rot * glm::vec3(0, height, 0), tub.rot);
                r->stretch = {0.72f, 0.03f, 0.72f};
                r->tint = tint;
                r->outline = false;
            };
            if (const Prop* tub = find_prop(s, s.tub.prop)) {
                const Tub& t = s.tub;
                const float full = std::min(1.0f, float(t.dollops) / float(tune::TUB_DOLLOPS));
                const int parts = t.cement + t.sand + t.water;
                if (t.dollops) surface(*tub, -0.09f + 0.19f * full, {1.65f, 1.62f, 1.5f, 1.0f});
                if (parts) {                                       // dry stuff turns grey while it is stirred
                    const float level = -0.05f + 0.16f * float(parts) / float(tune::TUB_CEMENT + tune::TUB_SAND + tune::TUB_WATER);
                    const glm::vec4 raw = t.water ? glm::vec4(1.35f, 1.15f, 0.8f, 1.0f) : glm::vec4(1.9f, 1.6f, 0.95f, 1.0f);
                    surface(*tub, level, glm::mix(raw, glm::vec4(1.65f, 1.62f, 1.5f, 1.0f), t.stirred));
                    if (t.stirred > 0.0f)
                        for (int i = 0; i < 6; i++) {              // the swirl left behind
                            const float a = t.stirred * 44.0f - float(i) * 0.5f;
                            renderer::Renderable* r = p.draw("mortar_dollop", tub->pos + tub->rot * glm::vec3(std::cos(a) * 0.22f, level + 0.015f, std::sin(a) * 0.22f), tub->rot);
                            r->stretch = glm::vec3(0.9f, 0.35f, 0.9f) * (1.0f - 0.12f * float(i));
                            r->outline = false;
                        }
                }
            }
            for (const Prop& prop : s.props)
                if (const int load = trowel_load(prop))
                    p.draw("mortar_dollop", prop.pos + prop.rot * glm::vec3(0, 0.005f + 0.012f * float(load), -0.1f), prop.rot)->scale = 0.4f + 0.12f * float(load);
            for (const Blob& b : s.blobs) p.draw("mortar_dollop", b.pos, about(X, float(p.app->clock) * 11.0f));
            for (const Splat& m : s.splats) {
                const float c = glm::clamp(m.normal.y, -1.0f, 1.0f);
                const glm::vec3 axis = c < -0.999f ? X : glm::cross(Y, m.normal);
                const glm::quat lie = glm::length(axis) < 1e-3f ? glm::quat(1, 0, 0, 0) : about(glm::normalize(axis), std::acos(c));
                p.draw("mortar_splat", m.pos, lie * about(Y, m.pos.x * 7.0f + m.pos.z * 5.0f))->outline = false;
            }

            const Prop* held = find_prop(s, s.players[local].held);
            if (!held || held->kind != Kind::Trowel) return;
            const float beat = 1.0f + 0.12f * std::sin(float(std::fmod(p.app->clock, 1000.0)) * 5.0f);
            for (int i = 0; i < int(s.slots.size()); i++) {
                const SlotState& slot = s.slots[size_t(i)];
                if (!slot.prop || slot.mortared || glm::distance(contract_of(s).slots[size_t(i)].pos, p.app->camera) > 14.0f) continue;
                const std::vector<glm::vec3> joints = joint_points(s, i);
                for (size_t k = 0; k < joints.size(); k++) {
                    if (slot.joints >> k & 1) continue;
                    const glm::vec3 d = glm::normalize(p.app->camera - joints[k]);
                    renderer::Renderable* mark = p.draw("mortar_mark", joints[k] + d * 0.34f, aim(d));      // in front of the wall, facing us
                    mark->scale = 0.65f * beat;
                    mark->tint = {2.6f, 2.4f, 1.8f, 1.0f};
                }
            }
        }

        // ELE: main switch, lamps, cables, and the light they give.
        void draw_power(Painter& p, const GameState& s, int local) {
            const Contract& c = contract_of(s);
            if (c.lamps.empty()) return;
            const glm::vec4 RUBBER{7.0f, 2.8f, 0.9f, 1.0f};
            const float time = float(std::fmod(p.app->clock, 1000.0));
            const auto rope = [&](glm::vec3 from, glm::vec3 to) {        // hangs through a little, but not into the ground
                const float far = glm::distance(from, to);
                const int pieces = far > 1.2f ? 6 : 1;
                glm::vec3 last = from;
                for (int i = 1; i <= pieces; i++) {
                    const float t = float(i) / float(pieces);
                    glm::vec3 at = glm::mix(from, to, t);
                    const float floor = std::min({ground_height(c.land, at.x, at.z) + 0.04f, at.y});
                    at.y = std::max(floor, at.y - std::min(0.3f, far * 0.035f) * 4.0f * t * (1.0f - t));
                    draw_rope(p, last, at, 1.0f)->tint = RUBBER;
                    last = at;
                }
            };

            const PowerPlace place = power_place(c);
            const glm::quat facing = yaw_quat(place.yaw);
            p.draw("power_lever", place.post + facing * glm::vec3(0, 1.18f, -0.2f), facing * about(X, s.power.on ? 0.0f : -2.5f));
            rope(place.post + glm::vec3(0, 0.95f, 0.3f), place.drum + glm::vec3(0, 0.6f, -0.3f));

            const auto on_wall = [](glm::vec3 up, glm::vec3 along) {       // +Y off the wall, Z along the cable
                along -= up * glm::dot(along, up);
                if (glm::length(along) < 0.05f) along = glm::cross(up, std::fabs(up.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1));
                const glm::vec3 z = glm::normalize(along);
                return glm::quat_cast(glm::mat3(glm::cross(up, z), up, z));
            };
            const auto ghostly = [](renderer::Renderable* r, glm::vec4 tint) { r->tint = tint; r->outline = false; };
            const Interaction aim_at = find_interaction(s, local);
            const auto ring = [&](const Prop& panel, const Canal& canal, int side) {
                const glm::vec3 out = canal_axis(panel) * (side ? 1.0f : -1.0f);
                return p.draw("canal_ring", canal_end(panel, canal, side) - out * tune::PIN_LIFT, on_wall(out, glm::vec3(0, 1, 0)));
            };
            for (int i = 0; i < int(s.power.canals.size()); i++) {
                const Canal& canal = s.power.canals[size_t(i)];
                const Prop* panel = find_prop(s, canal.panel);
                if (!panel) continue;
                for (int side = 0; side < 2; side++) {
                    renderer::Renderable* r = ring(*panel, canal, side);
                    if (aim_at.act == Act::Feed && aim_at.index == i) r->tint = {0.6f, 1.8f, 0.6f, 1.0f};
                }
            }

            const Prop* held = find_prop(s, s.players[local].held);
            if (Canal next; held && held->kind == Kind::Drill && aimed_canal(s, local, &next)) {
                const Prop& panel = *find_prop(s, next.panel);
                renderer::Renderable* r = ring(panel, next, canal_side(panel, eye_of(s.players[local])));
                ghostly(r, {0.4f, 0.8f, 1.9f, 0.7f});
                r->scale = 1.0f - 0.6f * held->quality;                    // closes in while it drills
            }
            // ELE-09: where a right click would pin it
            if (glm::vec3 at, up; held && cable_of(s, held->id) && aim_at.act != Act::Feed) {
                physics::World* world = p.app->mode == Mode::Hosting ? &p.app->sim->world : &p.app->predictor.world;
                if (aimed_surface(world, s.players[local], tune::PIN_REACH, &at, &up)) {
                    const Cable& c = *cable_of(s, held->id);
                    const glm::vec3 last = c.bends.empty() ? socket_at(s, c.from) : c.bends.back().pos;
                    ghostly(p.draw("cable_anchor", at - up * tune::PIN_LIFT, on_wall(up, at - last)), {0.4f, 0.8f, 1.9f, 0.75f});
                }
            }
            const Cable* pulled = held ? cable_of(s, held->id) : nullptr;
            std::vector<std::pair<float, glm::vec3>> lit;
            for (int i = 0; i < int(c.lamps.size()); i++) {
                const glm::vec3 at = lamp_spot(c, i);
                if (lamp_hung(s, i)) {
                    const bool on = lamp_lit(s, i);
                    renderer::Renderable* lamp = p.draw("site_lamp", at);
                    if (pulled && can_plug(s, *pulled, i)) lamp->tint = {0.6f, 1.8f, 0.6f, 1.0f};
                    renderer::Renderable* bulb = p.draw("lamp_bulb", at);
                    bulb->tint = on ? glm::vec4(2.6f, 2.3f, 1.5f, 1.0f) : glm::vec4(0.55f, 0.55f, 0.6f, 1.0f);
                    bulb->outline = !on;
                    if (on) lit.push_back({glm::distance(at, p.app->camera), at});
                } else if (held && held->kind == Kind::Lamp && lamp_open(s, i)) {
                    renderer::Renderable* ghost = p.draw("site_lamp", at);
                    ghost->tint = {0.4f, 0.8f, 1.9f, 0.6f};
                    ghost->outline = false;
                }
            }
            // the renderer takes eight lights: the sun, four beacons and the three nearest lamps
            std::sort(lit.begin(), lit.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (size_t i = 0; i < lit.size() && i < 3; i++) {
                renderer::Light l;
                l.type = renderer::Light::Point;
                l.vec = lit[i].second - glm::vec3(0, 0.15f, 0);
                l.color = {1.0f, 0.82f, 0.5f};
                l.intensity = 0.55f;
                l.range = 5.0f;
                renderer::renderer_add_light(&p.e->renderer, l);
            }

            for (const Cable& cable : s.power.cables) {
                const std::vector<glm::vec3> path = cable_path(s, cable);
                for (size_t i = 1; i < path.size(); i++) rope(path[i - 1], path[i]);
                for (size_t i = 0; i < cable.bends.size(); i++) {
                    const Bend& b = cable.bends[i];
                    if (b.kind == BendKind::Auto) p.draw("cable_clip", b.pos);
                    if (b.kind == BendKind::Pinned) p.draw("cable_anchor", b.pos - b.normal * tune::PIN_LIFT, on_wall(b.normal, path[std::min(i + 2, path.size() - 1)] - path[i]));
                }
                const Prop* plug = cable.to == LOOSE ? find_prop(s, cable.plug) : nullptr;
                if (plug && live(s, cable) && std::sin(time * 31.0f) + std::sin(time * 47.0f + 1.0f) > 0.4f) {
                    renderer::Renderable* spark = p.draw("spark", plug->pos + plug->rot * glm::vec3(0, 0, -0.18f), about(Y, time * 40.0f) * about(X, time * 23.0f));
                    spark->tint = {2.4f, 2.4f, 1.8f, 1.0f};
                    spark->scale = 1.1f;
                }
            }
        }

        void draw_props(Painter& p, const GameState& s, int local) {
            const Player& me = s.players[local];
            std::unordered_set<uint16_t> holds;                             // mortared panels
            for (const SlotState& slot : s.slots) if (slot.mortared) holds.insert(slot.prop);
            const uint16_t target = me.held || me.dead > 0.0f || me.vehicle != NOBODY ? 0 : find_grab_target(s, local);
            for (const Prop& prop : s.props) {
                renderer::Renderable* r = p.draw(prop_model(prop.kind), prop.pos, prop.rot);
                if (prop.id == target) r->tint = {1.3f, 1.3f, 1.1f, 1.0f};
                if (prop.flags & PropSlotted) {
                    if (!holds.contains(prop.id)) r->tint = {1.12f, 1.02f, 0.82f, 1.0f};   // still loose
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
        return std::atan2(f.x, -f.z) + (s.vehicles[i].kind == VehicleKind::Digger || is_crane(s.vehicles[i].kind) ? s.vehicles[i].swing : 0.0f);
    }

    int machine_shown(const GameState& s, int player) {
        if (!s.bureau || s.desk.user != player || s.desk.signing > 0.0f) return -1;
        std::vector<int> list;
        if (s.desk.page == DeskPage::Pool || s.desk.page == DeskPage::Machines) list = pool_of(s.ledger);
        else if (s.desk.page == DeskPage::Shop) list = shop_list();
        return s.desk.row < list.size() ? list[s.desk.row] : -1;
    }

    namespace {
        // SHOP-05: where the middle of each kind is, up and to the rear, and how far away to stand.
        struct TableView { float up, back, away; };
        const TableView TABLE_VIEWS[tune::VEHICLE_KINDS] = {{1.9f, -0.2f, 13.5f}, {1.45f, 0.95f, 15.0f}, {1.45f, -0.6f, 10.5f}, {1.2f, 0.0f, 14.5f}, {1.9f, -0.4f, 19.0f}};

        // The machine on the screen of the computer, on a turntable.
        void draw_model(Painter p, int machine, float dt) {
            const Machine& m = machines()[size_t(machine)];
            const int kind = int(m.kind);
            GameState table;                   // nothing else is on it
            Vehicle& v = table.vehicles[0];
            v.model = m.model;
            v.kind = m.kind;
            v.rot = yaw_quat(float(std::fmod(p.app->clock * 0.6 + 0.7, glm::two_pi<double>())));
            v.pos = v.rot * glm::vec3(0, 0, -TABLE_VIEWS[kind].back);
            rest_arm(v);
            v.hoist.tip = boom_tip(v);
            v.hoist.hook = v.hoist.tip - glm::vec3(0, v.hoist.rope, 0);
            p.inset = true;
            draw_vehicles(p, table, dt);
        }
    }

    void draw_miniature(engine::Engine* e, float x, float y, float w, float h, int machine) {
        const TableView& view = TABLE_VIEWS[int(machines()[size_t(machine)].kind)];
        renderer::Inset in;
        in.target = {0.0f, view.up, 0.0f};
        in.eye = in.target + glm::normalize(glm::vec3(0.0f, 0.36f, 1.0f)) * view.away;
        in.background = {0.03f, 0.14f, 0.07f};
        in.ambient = {0.5f, 0.54f, 0.5f};
        in.sun.vec = {0.5f, 1.0f, 0.7f};
        in.sun.color = {0.62f, 0.6f, 0.52f};
        renderer::renderer_ui_inset(&e->renderer, x, y, w, h, in);
    }

    namespace {
        // How a road is made: packed earth or snow with ruts, asphalt with a line, or logs side by side.
        struct Paving { glm::vec3 base, rut, crown; bool frayed, asphalt, logs; float step; };
        Paving paving_of(Land land) {
            switch (land) {
                case Land::Tundra: return {{0.74f, 0.77f, 0.82f}, {0.58f, 0.6f, 0.66f}, {0.82f, 0.85f, 0.9f}, true, false, false, 0.5f};
                case Land::Steppe: return {{0.68f, 0.52f, 0.33f}, {0.54f, 0.4f, 0.25f}, {0.74f, 0.6f, 0.38f}, true, false, false, 0.5f};
                case Land::City: return {{0.33f, 0.34f, 0.37f}, {0.3f, 0.31f, 0.34f}, {0.86f, 0.85f, 0.78f}, false, true, false, 1.0f};
                case Land::Bog: return {{0.5f, 0.37f, 0.24f}, {0.42f, 0.3f, 0.19f}, {0.5f, 0.37f, 0.24f}, true, false, true, 0.4f};
                default: return {{0.6f, 0.47f, 0.31f}, {0.46f, 0.35f, 0.23f}, {0.64f, 0.54f, 0.35f}, true, false, false, 0.5f};
            }
        }

        // WLD-04: a strip laid over the ground along a line of points.
        void lay_road(std::vector<renderer::MeshVertex>* out, const World& world, const std::vector<glm::vec2>& line, float lift = 0.05f) {
            constexpr int COLUMNS = 12;
            const Paving look = paving_of(world.land);
            std::vector<glm::vec3> rows;
            const auto row = [&](glm::vec2 at, glm::vec2 d) {
                const glm::vec2 right(-d.y, d.x);
                for (int j = 0; j <= COLUMNS; j++) {
                    float side = (float(j) / COLUMNS * 2.0f - 1.0f) * (SITE_ROAD_HALF - 0.2f);
                    if (look.asphalt && j > 4 && j < 8) side = float(j - 6) * 0.09f;                             // the line in the middle
                    if (look.frayed && (j == 0 || j == COLUMNS)) side += 0.22f * std::sin(at.x * 2.1f + at.y * 1.7f + float(j));
                    const glm::vec2 p = at + right * side;
                    rows.push_back({p.x, ground_height(world, p.x, p.y) + lift, p.y});
                }
            };
            for (size_t i = 0; i + 1 < line.size(); i++) {
                const glm::vec2 d = glm::normalize(line[i + 1] - line[i]);
                // the direction turns gradually, or the strip would tear at the corners
                const glm::vec2 from = i ? glm::normalize(d + glm::normalize(line[i] - line[i - 1])) : d;
                const glm::vec2 to = i + 2 < line.size() ? glm::normalize(d + glm::normalize(line[i + 2] - line[i + 1])) : d;
                const int steps = std::max(1, int(glm::distance(line[i], line[i + 1]) / look.step));
                for (int k = i ? 1 : 0; k <= steps; k++) {
                    const float t = float(k) / float(steps);
                    row(glm::mix(line[i], line[i + 1], t), glm::normalize(glm::mix(from, to, t)));
                }
            }
            for (size_t i = 0; i + 1 < rows.size() / (COLUMNS + 1); i++)
                for (int j = 0; j < COLUMNS; j++) {
                    const size_t k = i * (COLUMNS + 1) + size_t(j);
                    const glm::vec3 a = rows[k], b = rows[k + 1], c = rows[k + COLUMNS + 1], d = rows[k + COLUMNS + 2];
                    const int lane = std::min(j, COLUMNS - 1 - j);       // 0 at the edge, 5 in the middle
                    glm::vec3 colour = lane == 4 ? look.rut : lane == 5 && (!look.asphalt || i / 2 % 3 == 0) ? look.crown : look.base;
                    if (look.logs) colour = look.base * (i % 2 ? 0.8f : 1.08f);
                    if (!look.asphalt) colour *= 0.95f + 0.1f * std::fabs(std::sin(float(look.logs ? i : i / 3) * 12.9f + (look.logs ? 0.0f : float(j / 2) * 78.2f)));
                    const glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
                    for (const glm::vec3& p : {a, b, c, c, b, d}) out->push_back({p, n, colour});
                }
        }

        // A road without the part that lies on the bridge.
        std::vector<std::vector<glm::vec2>> without_bridge(const World& world, const std::vector<glm::vec2>& line) {
            std::vector<std::vector<glm::vec2>> parts(1);
            for (size_t i = 0; i < line.size(); i++) {
                const auto over = [&](glm::vec2 p) { return world.river && std::fabs(p.y - world.bridge.z) < 0.5f && std::fabs(p.x - world.bridge.x) < BRIDGE_HALF; };
                const auto edge = [&](glm::vec2 p) { return glm::vec2(world.bridge.x + (p.x < world.bridge.x ? -BRIDGE_HALF : BRIDGE_HALF), world.bridge.z); };
                if (!over(line[i])) { parts.back().push_back(line[i]); continue; }
                if (i && !over(line[i - 1])) { parts.back().push_back(edge(line[i - 1])); parts.emplace_back(); }
                if (i + 1 < line.size() && !over(line[i + 1])) parts.back().push_back(edge(line[i + 1]));
            }
            return parts;
        }

        // What the ground is made of: rock, what grows there, and what it is used for.
        struct Soil { glm::vec3 one, two, trodden, rock, shore, bottom; float cliff; };
        Soil soil_of(Land land) {
            switch (land) {
                case Land::Tundra: return {{0.9f, 0.93f, 0.97f}, {0.83f, 0.88f, 0.95f}, {0.7f, 0.68f, 0.66f}, {0.5f, 0.52f, 0.57f}, {}, {}, 0.8f};
                case Land::Steppe: return {{0.87f, 0.71f, 0.42f}, {0.8f, 0.67f, 0.38f}, {0.7f, 0.55f, 0.35f}, {0.74f, 0.45f, 0.3f}, {}, {}, 0.86f};
                case Land::City: return {{0.5f, 0.58f, 0.36f}, {0.55f, 0.61f, 0.38f}, {0.62f, 0.58f, 0.5f}, {0.5f, 0.56f, 0.36f}, {}, {}, 0.6f};
                case Land::Bog: return {{0.47f, 0.47f, 0.26f}, {0.56f, 0.45f, 0.27f}, {0.45f, 0.37f, 0.27f}, {0.4f, 0.36f, 0.3f}, {0.36f, 0.32f, 0.2f}, {0.2f, 0.18f, 0.13f}, 0.7f};
                default: return {{0.52f, 0.62f, 0.32f}, {0.6f, 0.66f, 0.36f}, {0.7f, 0.6f, 0.42f}, {0.56f, 0.54f, 0.52f}, {0.87f, 0.76f, 0.5f}, {0.42f, 0.38f, 0.3f}, 0.72f};
            }
        }

        bool is_trodden(const World& w, glm::vec3 c, float wobble) {
            if (w.yards.empty()) return std::max(std::fabs(c.x), std::fabs(c.z)) + wobble < (w.river ? 21.0f : 18.5f);
            for (const Fenced& f : w.yards) if (std::max(std::fabs(c.x - f.middle.x), std::fabs(c.z - f.middle.z)) + wobble * 0.7f < f.half - 1.5f) return true;
            return false;
        }

        glm::vec3 ground_colour(const World& w, const Soil& soil, glm::vec3 c, glm::vec3 n, float speckle) {
            const float wobble = std::sin(c.x * 0.31f) + std::sin(c.z * 0.27f + 1.0f);
            const auto around = [&](glm::vec3 at) { return glm::length(glm::vec2(c.x - at.x, c.z - at.z)); };
            const bool meadow = w.land == Land::Meadow, classic = w.yards.empty();
            glm::vec3 colour = meadow ? (speckle > 0.5f ? soil.one : soil.two) : std::sin(c.x * 0.21f + wobble) + std::sin(c.z * 0.17f) > 0.4f ? soil.two : soil.one;
            const bool road = classic && w.river && c.x > 16.0f && c.x < 66.0f && std::fabs(c.z - ROAD_Z) < 3.2f;
            if (is_trodden(w, c, wobble) || road || (classic && w.river && around(yard::DACHA) < 6.5f + wobble)) colour = soil.trodden;
            if (w.land == Land::City) {
                const Fenced& lot = w.yards.front();
                if (w.away && std::max(std::fabs(c.x - lot.middle.x), std::fabs(c.z - lot.middle.z)) < lot.half) colour = {0.38f, 0.39f, 0.42f};       // asphalt
                else if (on_a_road(w, c.x, c.z, 2.0f)) colour = {0.68f, 0.67f, 0.64f};                                                              // pavement
            }
            const bool quarry = classic ? w.river && glm::length(glm::vec2(c.x - 74.0f, c.z - ROAD_Z)) < 13.0f + wobble : w.has_quarry && around(w.quarry) < 13.5f + wobble;
            if (quarry) colour = glm::mix(w.land == Land::City ? glm::vec3(0.6f) : glm::vec3(0.87f, 0.76f, 0.5f), soil.trodden, 0.4f);
            if (w.river && std::fabs(c.x - river_centre(w, c.z)) < 14.0f && c.y < 0.2f && !(road && c.y > -0.1f)) colour = c.y < tune::WATER_LEVEL - 0.6f ? soil.bottom : soil.shore;
            if (w.pools && c.y < -0.05f) colour = c.y < tune::WATER_LEVEL ? soil.bottom : soil.shore;
            if (w.lake.radius > 0.0f && glm::distance(glm::vec2(c.x, c.z), w.lake.at) < w.lake.radius) colour = {0.62f, 0.8f, 0.9f};
            if (n.y < soil.cliff) colour = meadow || w.land == Land::Tundra || std::fmod(c.y, 2.0f) < 0.9f ? soil.rock : soil.rock * 1.15f;      // banded cliffs
            return colour * (0.94f + 0.12f * speckle);
        }

        // WLD-08: ground, roads and water of the world we are in. Built when it changes.
        void enter_world(App* app, engine::Engine* e, const World& w) {
            if (app->scene.world == &w) return;
            app->scene.world = &w;
            for (const char* old : {"land", "road", "water"}) renderer::assets_release_model(&e->assets, &e->renderer, old);
            const auto create = [&](const char* name, const std::vector<renderer::MeshVertex>& mesh) {
                if (!mesh.empty() && !renderer::assets_create_model(&e->assets, &e->renderer, name, mesh.data(), uint32_t(mesh.size()))) SDL_Log("could not create the %s", name);
            };

            const std::vector<glm::vec3>& v = terrain_mesh(w).verts;
            std::vector<renderer::MeshVertex> out(v.size());
            const Soil soil = soil_of(w.land);
            for (size_t i = 0; i < v.size(); i += 3) {
                const glm::vec3 n = glm::normalize(glm::cross(v[i + 1] - v[i], v[i + 2] - v[i]));
                const glm::vec3 c = (v[i] + v[i + 1] + v[i + 2]) / 3.0f;
                const float speckle = std::fabs(std::fmod(std::sin(c.x * 12.9898f + c.z * 78.233f) * 43758.5453f, 1.0f));
                const glm::vec3 colour = ground_colour(w, soil, c, n, speckle);
                for (size_t k = 0; k < 3; k++) out[i + k] = {v[i + k], n, colour};
            }
            create("land", out);

            out.clear();
            if (!w.yards.empty()) {
                float lift = 0.05f;                  // crossing roads must not lie at the same height
                for (const Road& road : w.roads) {
                    for (const std::vector<glm::vec2>& part : without_bridge(w, road.line)) if (part.size() > 1) lay_road(&out, w, part, lift);
                    lift = lift > 0.085f ? 0.05f : lift + 0.008f;
                }
            } else if (w.river) {
                lay_road(&out, w, {{20.0f, ROAD_Z}, {bridge_centre().x - BRIDGE_HALF, ROAD_Z}});
                lay_road(&out, w, site_road());
            }
            create("road", out);

            // the surface; it only shows where the ground is lower
            out.clear();
            const glm::vec3 blue = w.pools ? glm::vec3(0.27f, 0.33f, 0.27f) : glm::vec3(0.36f, 0.62f, 0.76f), light = w.pools ? glm::vec3(0.31f, 0.37f, 0.3f) : glm::vec3(0.42f, 0.68f, 0.8f);
            const float half = w.pools ? tune::WORLD_HALF : 14.0f;
            if (w.river || w.pools)
                for (float z = -tune::WORLD_HALF; z < tune::WORLD_HALF; z += 4.0f)
                    for (float dx = -half; dx < half; dx += 4.0f) {
                        const float x0 = (w.river ? river_centre(w, z) : 0.0f) + dx, x1 = (w.river ? river_centre(w, z + 4.0f) : 0.0f) + dx;
                        const glm::vec3 a(x0, 0, z), b(x1, 0, z + 4), c(x0 + 4, 0, z), d(x1 + 4, 0, z + 4);
                        for (const glm::vec3& p : {a, b, c}) out.push_back({p, {0, 1, 0}, blue});
                        for (const glm::vec3& p : {c, b, d}) out.push_back({p, {0, 1, 0}, light});
                    }
            create("water", out);
        }
    }

    bool app_load(App* app, engine::Engine* e) {
        const std::string dir = app->options.assets;
        if (!renderer::renderer_load_font(&e->renderer, (dir + "/Roboto-Regular.ttf").c_str(), "roboto", 56.0f)) return false;
        if (!renderer::renderer_load_font(&e->renderer, (dir + "/RussoOne-Regular.ttf").c_str(), "poster", 112.0f)) return false;
        for (const char* name : MODELS) {
            const std::string path = dir + "/models/" + name + ".glb";
            if (!renderer::assets_load_model(&e->assets, &e->renderer, name, path.c_str())) return false;
        }
        e->renderer.settings.shadow_extent = 30.0f;
        e->renderer.settings.near_plane = 0.06f;
        e->renderer.settings.far_plane = 320.0f;
        e->renderer.settings.outline_distance = 60.0f;

        if (!app->options.hidden() && audio::audio_create(&app->audio)) {
            const auto load = [&](const char* name) {
                return audio::audio_load(&app->audio, (dir + "/sounds/" + name + ".wav").c_str());
            };
            for (const char* name : SOUNDS) app->sounds.push_back(load(name));
            app->loop_mixer = load("mixer_loop");
            app->loop_steam = load("steam_loop");
            app->loop_crane = load("crane_loop");
            app->loop_drill = load("drill_loop");
            app->loop_roll = load("roll_loop");
            app->loop_tracks = load("tracks_loop");
            app->loop_reverse = load("reverse_loop");
            app->loop_ambient = load("ambient_loop");
            app->sound_airbrake = load("airbrake");
            const char* const motors[tune::VEHICLE_KINDS] = {"motor_crane", "motor_truck", "motor_digger", "motor_cargo", "motor_titan"};   // as VehicleKind
            for (int i = 0; i < tune::VEHICLE_KINDS; i++) app->loop_motor[i] = load(motors[i]);
        }
        return true;
    }

    void draw_world(App* app, engine::Engine* e, const GameState& s, float dt) {
        Painter p{app, e};
        light_up(app, e, land_of(s));                         // beacons add theirs every frame
        if (app->puff_level != level_of(s)) app->puffs.clear();
        app->puff_level = level_of(s);
        draw_steam(p, s, dt);
        if (s.bureau) {
            draw_bureau(p);
            if (const int machine = machine_shown(s, app->local); machine >= 0) draw_model(p, machine, dt);
        } else {
            enter_world(app, e, world_of(s));
            draw_backdrop(p, world_of(s));
            draw_things(p, level_of(s));
            draw_molds(p, s, dt);
            draw_vehicles(p, s, dt);
            draw_slots(p, s, app->local);
            draw_props(p, s, app->local);
            draw_mortar(p, s, app->local);
            draw_power(p, s, app->local);
            draw_tap_water(p, s);
        }
        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            const Player& player = s.players[i];
            if (!player.active) continue;
            const Prop* held = find_prop(s, player.held);
            const bool own_eyes = i == app->local && player.dead <= 0.0f && app->mode != Mode::Menu && glm::distance(app->camera, player.pos) < 1.2f + (s.desk.user == i ? 2.0f : 0.0f);
            if (own_eyes) {
                draw_own_arms(p, player, held);
                if (player.smokes != Brand::None && player.knocked <= 0.0f && player.vehicle == NOBODY) {      // at the lower edge of what we see
                    const glm::quat face = yaw_quat(player.yaw) * about(X, player.pitch);
                    draw_cigarette(p, i, player, eye_of(player) + face * glm::vec3(0.13f, -0.29f, -0.38f), face * about(Y, -0.3f) * about(X, 0.1f));
                }
            }
            else draw_rat(p, s, i, player, held, s.contract.done && s.contract.stars > 0, dt);
        }
    }
}
