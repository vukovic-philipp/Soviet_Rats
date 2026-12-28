#include "app.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

namespace rats::client {
    namespace physics = spaghetti::physics;

    namespace {
        constexpr float MOUSE_SENSITIVITY = 0.0025f;
        constexpr float PAD_LOOK_SPEED = 2.8f;
        constexpr float CAMERA_DISTANCE = 4.6f;

        void bind_inputs(input::Input* in) {
            using namespace input;
            input_bind_axis_digital(in, AxMoveX, key(SDL_SCANCODE_D), key(SDL_SCANCODE_A));
            input_bind_axis_digital(in, AxMoveY, key(SDL_SCANCODE_W), key(SDL_SCANCODE_S));
            input_bind_axis_analog(in, AxMoveX, SDL_GAMEPAD_AXIS_LEFTX);
            input_bind_axis_analog(in, AxMoveY, SDL_GAMEPAD_AXIS_LEFTY, -1.0f);
            input_bind_axis_analog(in, AxLookX, SDL_GAMEPAD_AXIS_RIGHTX);
            input_bind_axis_analog(in, AxLookY, SDL_GAMEPAD_AXIS_RIGHTY);

            const auto both = [&](int action, SDL_Scancode k, SDL_GamepadButton b) {
                input_bind_action(in, action, key(k));
                input_bind_action(in, action, pad_button(b));
            };
            both(ActJump, SDL_SCANCODE_SPACE, SDL_GAMEPAD_BUTTON_SOUTH);
            both(ActSprint, SDL_SCANCODE_LSHIFT, SDL_GAMEPAD_BUTTON_LEFT_STICK);
            both(ActUse, SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_WEST);
            both(ActRotate, SDL_SCANCODE_R, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
            both(ActDown, SDL_SCANCODE_LCTRL, SDL_GAMEPAD_BUTTON_EAST);
            input_bind_action(in, ActDown, key(SDL_SCANCODE_C));
            both(ActRespawn, SDL_SCANCODE_F5, SDL_GAMEPAD_BUTTON_BACK);
            both(ActMenu, SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_START);
            input_bind_action(in, ActHelp, key(SDL_SCANCODE_F1));
            input_bind_action(in, ActGrab, mouse_button(SDL_BUTTON_LEFT));
            input_bind_action(in, ActGrab, pad_axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
            input_bind_action(in, ActThrow, mouse_button(SDL_BUTTON_RIGHT));
            input_bind_action(in, ActThrow, pad_axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
            both(ActUp, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP);
            both(ActMenuDown, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
            both(ActLeft, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
            both(ActRight, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            input_bind_action(in, ActAccept, key(SDL_SCANCODE_RETURN));
            input_bind_action(in, ActAccept, pad_button(SDL_GAMEPAD_BUTTON_SOUTH));
        }

        void mouse_capture(engine::Engine* e, bool on) {
            SDL_SetWindowRelativeMouseMode(renderer::renderer_window(&e->renderer), on);
        }

        void enter_session(App* app, engine::Engine* e, Mode mode) {
            app->mode = mode;
            app->input = PlayerInput{};
            app->yaw = 0.0f;
            app->pitch = LEVEL_PITCH;
            app->paused = false;
            app->heard = 0;
            app->message.clear();
            for (RatAnim& a : app->anim) a = RatAnim{};
            if (!app->options.hidden()) {
                mouse_capture(e, true);
                SDL_StopTextInput(renderer::renderer_window(&e->renderer));
            }
        }

        // A staged build site for screenshots: some panels up, rats busy around it.
        void stage_scene(App* app) {
            Sim& sim = *app->sim;
            for (const char* name : {"Boris", "Olga", "Pavel"}) sim_add_player(&sim, name);
            const Contract& c = contracts()[sim.state.contract.id];
            for (size_t i = 0; i < c.slots.size() && i < 5; i++) {
                const uint16_t id = sim_spawn_prop(&sim, c.slots[i].kind, c.slots[i].pos, yaw_quat(c.slots[i].yaw));
                find_prop(sim.state, id)->quality = 0.86f;
                sim_place_panel(&sim, id, int(i));
                if (i < 3) sim.state.slots[i].mortared = true;
            }
            sim.state.mixer.count[IngCement] = 1;
            sim.state.mixer.count[IngSand] = 2;
            sim.state.molds[0].rebar = true;
            sim.state.molds[0].buckets = 2;
            sim.state.molds[0].mix = 0.9f;
            sim.state.molds[0].cure = 0.4f;
            sim.state.molds[1].rebar = true;
            sim_spawn_prop(&sim, Kind::PanelWindow, {0.6f, 1.05f, -4.0f}, yaw_quat(glm::half_pi<float>()));
            sim_spawn_prop(&sim, Kind::Cement, {-9.0f, 0.2f, 2.2f});
            sim_spawn_prop(&sim, Kind::Sand, {-9.8f, 0.2f, 2.0f});
            sim_spawn_prop(&sim, Kind::Gravel, {-9.4f, 0.2f, 2.8f});
            sim_spawn_prop(&sim, Kind::Rebar, {-2.0f, 0.3f, 1.0f});
            const glm::vec3 spots[4] = {{0.5f, 0.45f, 3.4f}, {-6.2f, 0.45f, 1.0f}, {2.6f, 0.45f, 2.6f}, {-1.8f, 0.6f, 4.0f}};
            const float yaws[4] = {0.5f, -1.6f, 0.2f, 1.2f};
            for (int i = 0; i < 4; i++) sim_teleport_player(&sim, i, spots[i], yaws[i]);
            for (int step = 0; step < 90; step++) {
                for (int i = 0; i < 4; i++) {
                    PlayerInput in;
                    in.yaw = yaws[i];
                    in.pitch = LEVEL_PITCH;
                    sim_set_input(&sim, i, in);
                }
                sim_step(&sim);
            }
            app->previous = app->current = sim.state;
        }

        void init(engine::Engine* e, void* user) {
            App* app = static_cast<App*>(user);
            bind_inputs(&e->input);
            if (!app_load(app, e)) { engine::engine_quit(e); return; }
            SDL_StartTextInput(renderer::renderer_window(&e->renderer));

            if (app->options.staged()) {
                app->show_help = false;
                if (app->options.view != "menu" && start_hosting(app, e)) stage_scene(app);
                return;
            }
            if (app->options.host) start_hosting(app, e);
            else if (app->options.join) start_joining(app, e);
        }

        // Turns the frame's button presses into the input the simulation consumes.
        void gather_input(App* app, engine::Engine* e, float dt) {
            const input::Input* in = &e->input;
            const bool blocked = app->paused;
            if (!blocked) {
                app->yaw += in->mouse_dx * MOUSE_SENSITIVITY + input::axis_value(in, AxLookX) * PAD_LOOK_SPEED * dt;
                app->pitch = glm::clamp(app->pitch - in->mouse_dy * MOUSE_SENSITIVITY
                                                   - input::axis_value(in, AxLookY) * PAD_LOOK_SPEED * dt, -1.2f, 0.55f);
                if (app->yaw > glm::pi<float>()) app->yaw -= glm::two_pi<float>();
                if (app->yaw < -glm::pi<float>()) app->yaw += glm::two_pi<float>();
            }
            PlayerInput& out = app->input;
            out.yaw = app->yaw;
            out.pitch = app->pitch;
            out.move_x = blocked ? 0.0f : input::axis_value(in, AxMoveX);
            out.move_y = blocked ? 0.0f : input::axis_value(in, AxMoveY);
            out.buttons = 0;
            if (blocked) return;
            if (input::action_down(in, ActJump)) out.buttons |= BtnJump;
            if (input::action_down(in, ActSprint)) out.buttons |= BtnSprint;
            if (input::action_down(in, ActUse)) out.buttons |= BtnUse;
            if (input::action_down(in, ActDown)) out.buttons |= BtnDown;
            const int actions[PressCount] = {ActGrab, ActThrow, ActUse, ActRotate, ActRespawn};
            for (int k = 0; k < PressCount; k++)
                if (input::action_pressed(in, actions[k])) out.presses[k]++;
        }

        void fixed_update(engine::Engine* e, void* user, float dt) {
            App* app = static_cast<App*>(user);
            app->clock += dt;
            app->ticks++;
            if (app->mode == Mode::Hosting) {
                if (app->options.staged()) return;   // the staged scene stands still
                Sim& sim = *app->sim;
                app->previous = sim.state;
                host_receive(&app->host, app->clock);
                sim_set_input(&sim, app->local, app->input);
                sim_step(&sim);
                if (app->ticks % (60 / tune::SNAPSHOT_HZ) == 0) host_broadcast(&app->host);
                app->current = sim.state;
            } else if (app->mode == Mode::Joined) {
                if (client_receive(&app->net, app->clock)) {
                    app->previous = app->current.props.empty() ? app->net.state : app->current;
                    app->current = app->net.state;
                    app->since_snapshot = 0.0f;
                    app->local = app->net.player;
                    if (!app->predictor.world.impl)
                        predictor_create(&app->predictor, app->current.players[app->local].pos);
                    predictor_sync(&app->predictor, app->current);
                    predictor_correct(&app->predictor, app->current, app->local, app->net.ack);
                }
                if (app->net.link == Link::Refused || app->net.link == Link::Lost) {
                    const std::string why = app->net.problem;
                    leave_session(app, e, why.c_str());
                    return;
                }
                app->input_seq++;
                client_send_input(&app->net, app->input_seq, app->input);
                if (app->predictor.world.impl)
                    predictor_step(&app->predictor, app->current, app->local, app->input, app->input_seq);
            }
        }

        const Prop* prop_in(const GameState& s, uint16_t id) { return find_prop(s, id); }

        // Blends the two newest states so movement is smooth at any frame rate.
        GameState blend(const GameState& a, const GameState& b, float t) {
            GameState out = b;
            for (int i = 0; i < tune::MAX_PLAYERS; i++)
                if (a.players[i].active && b.players[i].active && glm::distance(a.players[i].pos, b.players[i].pos) < 2.0f)
                    out.players[i].pos = glm::mix(a.players[i].pos, b.players[i].pos, t);
            for (Prop& p : out.props) {
                const Prop* old = prop_in(a, p.id);
                if (!old || glm::distance(old->pos, p.pos) > 2.0f) continue;
                p.pos = glm::mix(old->pos, p.pos, t);
                p.rot = glm::slerp(old->rot, p.rot, t);
            }
            out.crane.hook = glm::mix(a.crane.hook, b.crane.hook, t);
            return out;
        }

        void update_camera(App* app, engine::Engine* e, const GameState& view, float dt) {
            const Player& me = view.players[app->local];
            const bool operating = me.flags & PlayerCrane;
            const glm::vec3 fwd(std::cos(app->pitch) * std::sin(app->yaw), std::sin(app->pitch),
                                -std::cos(app->pitch) * std::cos(app->yaw));
            const glm::vec3 target = operating ? view.crane.hook + glm::vec3(0, -0.8f, 0) : me.pos + glm::vec3(0, 0.95f, 0);
            float distance = operating ? 9.0f : CAMERA_DISTANCE;
            const physics::World* world = app->mode == Mode::Hosting ? &app->sim->world : &app->predictor.world;
            physics::RayHit hit{};
            if (world->impl && physics::world_raycast(const_cast<physics::World*>(world), target, -fwd, distance, &hit)
                && hit.user == STATIC_USER)
                distance = std::max(0.6f, hit.distance - 0.25f);
            glm::vec3 eye = target - fwd * distance;
            eye.y = std::max(eye.y, 0.3f);
            const float follow = 1.0f - std::exp(-18.0f * dt);
            app->camera = glm::distance(app->camera, eye) > 8.0f ? eye : glm::mix(app->camera, eye, follow);
            renderer::renderer_set_camera(&e->renderer, app->camera, app->yaw, app->pitch);
        }

        void play_events(App* app, const GameState& s) {
            if (s.event_seq < app->heard) app->heard = 0;
            const uint32_t oldest = s.event_seq > EVENT_HISTORY ? s.event_seq - EVENT_HISTORY + 1 : 1;
            for (uint32_t seq = std::max(app->heard + 1, oldest); seq <= s.event_seq; seq++) {
                const Event& ev = s.events[seq % EVENT_HISTORY];
                if (ev.seq != seq) continue;
                const float volume = glm::clamp(1.3f - glm::distance(ev.pos, app->camera) / 30.0f, 0.1f, 1.0f);
                const int i = int(ev.sound);
                if (i < int(app->sounds.size()))
                    audio::audio_play(&app->audio, app->sounds[size_t(i)], ev.sound == Sound::Fanfare ? 1.0f : volume);
            }
            app->heard = s.event_seq;
        }

        void loops(App* app, const GameState& s, float dt) {
            const auto near = [&](glm::vec3 p) { return glm::clamp(1.2f - glm::distance(p, app->camera) / 22.0f, 0.0f, 1.0f); };
            audio::audio_set_loop(&app->audio, app->loop_mixer, s.mixer.state == MixerState::Mixing, 0.7f * near(yard::MIXER));
            const bool steam = s.steam[0] || s.steam[1];
            audio::audio_set_loop(&app->audio, app->loop_steam, steam, 0.6f * near(yard::VALVE[s.steam[0] ? 0 : 1]));
            const bool moving = glm::distance(s.crane.hook, app->last_hook) > dt * 0.3f;
            audio::audio_set_loop(&app->audio, app->loop_crane, moving, 0.5f * near(s.crane.hook));
            app->last_hook = s.crane.hook;
        }

        void stop_loops(App* app) {
            for (int loop : {app->loop_mixer, app->loop_steam, app->loop_crane})
                audio::audio_set_loop(&app->audio, loop, false);
        }

        void frame_update(engine::Engine* e, void* user, float dt, float alpha) {
            App* app = static_cast<App*>(user);
            app->frames++;
            app->scene.used = 0;

            if (app->mode == Mode::Menu) {
                menu_update(app, e);
            } else {
                gather_input(app, e, dt);
                if (input::action_pressed(&e->input, ActMenu)) {
                    app->paused = !app->paused;
                    mouse_capture(e, !app->paused);
                }
                if (input::action_pressed(&e->input, ActHelp)) app->show_help = !app->show_help;
            }

            if (app->mode == Mode::Menu) {
                // a slow lap around the yard behind the menu
                const float t = float(SDL_GetTicks()) * 0.00006f;
                const glm::vec3 eye(std::sin(t) * 17.0f, 8.5f, std::cos(t) * 17.0f);
                app->camera = eye;
                renderer::renderer_set_camera(&e->renderer, eye, std::atan2(-eye.x, eye.z), -0.42f);
                GameState empty;
                empty.crane.hook = {5.0f, 4.0f, 0.0f};
                empty.slots.assign(contracts()[size_t(app->options.contract)].slots.size(), SlotState{});
                empty.contract.id = uint8_t(app->options.contract);
                draw_world(app, e, empty, dt);
            } else {
                app->since_snapshot += dt;
                const float t = app->mode == Mode::Hosting
                    ? alpha : std::min(1.0f, app->since_snapshot * float(tune::SNAPSHOT_HZ));
                GameState view = blend(app->previous, app->current, t);
                if (app->mode == Mode::Joined && app->predictor.world.impl) {
                    Player& me = view.players[app->local];
                    if (me.active) { me.pos = app->predictor.position; me.yaw = app->yaw; }
                }
                if (app->mode == Mode::Hosting) view.players[app->local].yaw = app->yaw;

                const bool ready = app->mode == Mode::Hosting || app->net.link == Link::Connected;
                if (ready && !app->current.slots.empty()) {
                    update_camera(app, e, view, dt);
                    if (app->options.staged()) {
                        const bool crane = app->options.view == "crane";
                        const bool site = app->options.view == "site";
                        const glm::vec3 eye = crane ? glm::vec3(14, 8, 13) : site ? glm::vec3(1.5f, 4.2f, 8.5f) : glm::vec3(-9, 9, 16);
                        const glm::vec3 at = crane ? glm::vec3(4, 2, 0) : site ? glm::vec3(3.0f, 0.8f, 0.0f) : glm::vec3(-3.0f, 0.3f, -0.5f);
                        const glm::vec3 d = glm::normalize(at - eye);
                        app->camera = eye;
                        renderer::renderer_set_camera(&e->renderer, eye, std::atan2(d.x, -d.z), std::asin(d.y));
                    }
                    draw_world(app, e, view, dt);
                    draw_hud(app, e, view);
                    play_events(app, app->current);
                    loops(app, view, dt);
                } else {
                    float w, h;
                    renderer::renderer_ui_size(&e->renderer, &w, &h);
                    renderer::renderer_ui_text(&e->renderer, w / 2 - 110, h / 2, 1.0f, {1, 1, 1, 1}, "Knocking on the gate...");
                }
                if (app->paused) pause_update(app, e);
            }

            // hide whatever the pool did not hand out this frame
            for (size_t i = app->scene.used; i < app->scene.pool.size(); i++) app->scene.pool[i]->visible = false;

            if (app->options.staged()) {
                if (app->frames == 20) renderer::renderer_request_screenshot(&e->renderer, app->options.screenshot.c_str());
                if (app->frames == 22) engine::engine_quit(e);
            } else if (app->options.seconds > 0.0f) {
                // no vsync to pace a hidden window
                SDL_Delay(10);
                if (app->clock > app->options.seconds || float(SDL_GetTicks()) > app->options.seconds * 1000.0f + 5000.0f) {
                    const int players = int(std::count_if(std::begin(app->current.players), std::end(app->current.players),
                                                          [](const Player& p) { return p.active; }));
                    SDL_Log("run finished: mode %d, player %d, players %d, props %d",
                            int(app->mode), app->local, players, int(app->current.props.size()));
                    engine::engine_quit(e);
                } else if (!app->options.screenshot.empty() && app->clock > app->options.seconds - 0.5f) {
                    renderer::renderer_request_screenshot(&e->renderer, app->options.screenshot.c_str());
                }
            }
        }

        void shutdown(engine::Engine* e, void* user) {
            App* app = static_cast<App*>(user);
            leave_session(app, e, "");
            for (auto& r : app->scene.pool) renderer::renderer_remove_renderable(&e->renderer, r.get());
            app->scene.pool.clear();
            audio::audio_destroy(&app->audio);
        }
    }

    bool start_hosting(App* app, engine::Engine* e) {
        app->sim = std::make_unique<Sim>();
        if (!sim_create(app->sim.get(), app->options.contract)) { app->sim.reset(); return false; }
        app->local = sim_add_player(app->sim.get(), app->options.name.c_str());
        const bool online = !app->options.staged();
        if (online && !host_start(&app->host, app->sim.get(), app->options.port)) {
            leave_session(app, e, "could not open the port: is another yard already running?");
            return false;
        }
        app->host.sim = app->sim.get();
        app->previous = app->current = app->sim->state;
        enter_session(app, e, Mode::Hosting);
        return true;
    }

    void start_joining(App* app, engine::Engine* e) {
        app->previous = app->current = GameState{};
        if (!client_connect(&app->net, app->options.address.c_str(), app->options.port, app->options.name.c_str(), app->clock)) {
            app->message = app->net.problem;
            return;
        }
        enter_session(app, e, Mode::Joined);
    }

    void leave_session(App* app, engine::Engine* e, const char* why) {
        stop_loops(app);
        host_stop(&app->host);
        client_close(&app->net);
        predictor_destroy(&app->predictor);
        if (app->sim) sim_destroy(app->sim.get());
        app->sim.reset();
        app->mode = Mode::Menu;
        app->paused = false;
        app->message = why;
        app->menu_row = 0;
        mouse_capture(e, false);
        SDL_StartTextInput(renderer::renderer_window(&e->renderer));
    }

    engine::GameHooks app_hooks(App* app) {
        return {app, init, fixed_update, frame_update, nullptr, shutdown};
    }
}
