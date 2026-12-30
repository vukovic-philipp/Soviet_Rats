#include "app.hpp"
#include "lang.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>

#include <glm/gtc/constants.hpp>

namespace rats::client {
    namespace physics = spaghetti::physics;

    namespace {
        constexpr float MOUSE_SENSITIVITY = 0.0025f;
        constexpr float PAD_LOOK_SPEED = 2.8f;

        void mouse_capture(engine::Engine* e, bool on) {
            SDL_SetWindowRelativeMouseMode(renderer::renderer_window(&e->renderer), on);
        }

        void enter_session(App* app, engine::Engine* e, Mode mode) {
            app->mode = mode;
            app->input = PlayerInput{};
            app->yaw = 0.0f;
            app->pitch = 0.0f;
            app->seat = -1;
            app->paused = false;
            app->heard = 0;
            app->message.clear();
            app->notice.clear();
            app->menu_row = 0;
            finder_close(&app->finder);
            save_settings(app);
            app->show_help = app->options.help;
            for (RatAnim& a : app->anim) a = RatAnim{};
            if (!app->options.hidden()) {
                mouse_capture(e, true);
                SDL_StopTextInput(renderer::renderer_window(&e->renderer));
            }
        }

        // A staged build site for screenshots: some panels up, rats busy around it.
        void stage_scene(App* app) {
            Sim& sim = *app->sim;
            const std::string& shot = app->options.view;
            if (sim.state.bureau) {
                for (const char* name : {"Boris", "Olga"}) sim_add_player(&sim, name);
                Ledger& book = sim.state.ledger;
                book.stars[0] = 4;
                book.stars[1] = 3;
                book.bulbles = shot == "shop" ? 193500 : 2350;
                const std::pair<const char*, DeskPage> pages[] = {{"computer", DeskPage::Home}, {"contracts", DeskPage::Contracts}, {"paper", DeskPage::Paper},
                                                                  {"signed", DeskPage::Packing}, {"packing", DeskPage::Packing}, {"machines", DeskPage::Machines}, {"pool", DeskPage::Pool}, {"shop", DeskPage::Shop}};
                for (const auto& [name, page] : pages) {
                    if (shot != name) continue;
                    sim.state.desk.user = 0;
                    sim.state.desk.page = page;
                    sim.state.desk.contract = page == DeskPage::Contracts ? offer(5, Category::Gigantic, 3) : page == DeskPage::Paper ? offer(5, Category::Gigantic, 2) : 11;
                }
                book.owned = {2, 1, 1, 0, 1};
                if (shot == "packing" || shot == "machines") {
                    sim.state.loadout = usual_loadout(book, contracts()[11]);
                    change_loadout(&sim.state.loadout, contracts()[11], LoadWide, 1);
                    change_machine(&sim.state.loadout, book, 0, 1);
                    if (shot == "machines") sim.state.desk.row = 0;
                }
                if (shot == "shop") {
                    sim.state.desk.row = 2;                }
                for (int i = 0; i < 40; i++) {
                    for (int k = 0; k < 3; k++) {
                        PlayerInput in;
                        in.yaw = k ? 1.2f * float(k) : -glm::half_pi<float>();
                        sim_set_input(&sim, k, in);
                    }
                    sim_step(&sim);
                }
                if (shot == "signed") sim.state.desk.signing = 1.0f;
                app->yaw = -glm::half_pi<float>();
                app->previous = app->current = sim.state;
                return;
            }
            if (sim.state.contract.id >= int(contracts().size()) && contract_of(sim.state).world) {      // a generated world: a few panels up
                const Contract& plan = contract_of(sim.state);
                for (const char* name : {"Boris", "Olga", "Pavel"}) sim_add_player(&sim, name);
                for (size_t i = 0; i < plan.slots.size() * (shot == "gigantic" ? 9 : 5) / 10; i++) {
                    const uint16_t id = sim_spawn_prop(&sim, plan.slots[i].kind, plan.slots[i].pos, yaw_quat(plan.slots[i].yaw));
                    sim_place_panel(&sim, id, int(i));
                    sim.state.slots[i].mortared = true;
                }
                for (int i = 0; i < 60; i++) sim_step(&sim);
                app->previous = app->current = sim.state;
                return;
            }
            if (shot == "tundra" || shot == "steppe" || shot == "large" || shot == "order" || shot == "order2" || shot == "climb" || shot == "crash") {
                const Contract& plan = contract_of(sim.state);
                sim_add_player(&sim, "Olga");
                const size_t built = shot == "tundra" ? 16 : shot == "steppe" ? 24 : plan.slots.size();
                for (size_t i = 0; i < built; i++) {
                    const uint16_t id = sim_spawn_prop(&sim, plan.slots[i].kind, plan.slots[i].pos, yaw_quat(plan.slots[i].yaw));
                    find_prop(sim.state, id)->quality = 0.9f;
                    sim_place_panel(&sim, id, int(i));
                    sim.state.slots[i].mortared = i + 9 < built;
                }
                if (shot == "climb") sim_teleport_player(&sim, 1, scaffold_modules(plan)[1] + glm::vec3(1.0f, 0.6f, 0.0f), 0.0f);
                if (shot == "crash") {
                    // a slab on the loose, three storeys up
                    const uint16_t ram = sim_spawn_prop(&sim, Kind::PanelSlab, plan.site + glm::vec3(-7.5f, 7.6f, 0.3f), yaw_quat(0.4f));
                    physics::body_set_velocity(&sim.world, sim.bodies[ram].handle, {9.0f, 1.0f, 0.0f});
                    sim.bodies[ram].mass = 400.0f;
                }
                for (int i = 0; i < (shot == "crash" ? 62 : 30); i++) sim_step(&sim);
                app->previous = app->current = sim.state;
                return;
            }
            if (shot == "lamps" || shot == "cables" || shot == "plug" || shot == "canal" || shot == "drill") {      // ELE
                const Contract& plan = contract_of(sim.state);
                sim_add_player(&sim, "Boris");
                sim_add_player(&sim, "Olga");
                for (size_t i = 0; i < plan.slots.size(); i++) {
                    const uint16_t id = sim_spawn_prop(&sim, plan.slots[i].kind, plan.slots[i].pos, yaw_quat(plan.slots[i].yaw));
                    find_prop(sim.state, id)->quality = 0.9f;
                    sim_place_panel(&sim, id, int(i));
                    sim.state.slots[i].mortared = i > 2;
                }
                for (int i = 0; i < 3; i++) sim_spawn_prop(&sim, Kind::Lamp, lamp_spot(plan, i));
                for (int i = 0; i < 2; i++) sim_step(&sim);
                // the rat drags its cable from the drum along the front and through the door
                PlayerInput in;
                const auto go = [&](glm::vec3 to) {
                    for (int i = 0; i < 300; i++) {
                        const glm::vec3 d = to - sim.state.players[0].pos;
                        in.yaw = std::atan2(d.x, -d.z);
                        in.move_y = glm::length(glm::vec2(d.x, d.z)) > 0.2f ? 1.0f : 0.0f;
                        sim_set_input(&sim, 0, in);
                        sim_step(&sim);
                    }
                };
                const glm::vec3 west = lamp_spot(plan, 0), door = {west.x, 0, plan.site.z + 2.4f};
                const auto fetch = [&](glm::vec3 last) {
                    sim_teleport_player(&sim, 0, power_place(plan).drum + glm::vec3(-1.2f, 0.5f, 0), glm::half_pi<float>());
                    in.yaw = glm::half_pi<float>();
                    in.presses[PressUse]++;
                    in.move_y = 0.0f;
                    for (int i = 0; i < 10; i++) { sim_set_input(&sim, 0, in); sim_step(&sim); }
                    go(door - glm::vec3(3.2f, 0, -0.4f));
                    go(door);
                    go(last);
                };
                if (shot == "canal" || shot == "drill") {                             // ELE-09, ELE-10: pinned along the west wall and through it
                    const auto run = [&](int ticks) { for (int i = 0; i < ticks; i++) { sim_set_input(&sim, 0, in); sim_step(&sim); } };
                    const auto face = [&](glm::vec3 from, glm::vec3 to) {
                        sim_teleport_player(&sim, 0, from, 0.0f);
                        in.move_y = 0.0f;
                        run(20);
                        const glm::vec3 d = glm::normalize(to - eye_of(sim.state.players[0]));
                        in.yaw = std::atan2(d.x, -d.z);
                        in.pitch = std::asin(d.y);
                        run(20);
                    };
                    const Prop* wall = nullptr;                    // the one furthest west
                    for (const Prop& p : sim.state.props) if ((p.flags & PropSlotted) && p.kind == Kind::PanelWall && (!wall || p.pos.x < wall->pos.x - 0.1f)) wall = &p;
                    if (!wall) return;
                    const glm::vec3 mid = wall->pos, out = canal_axis(*wall) * (canal_axis(*wall).x > 0.0f ? -1.0f : 1.0f), along = glm::normalize(glm::cross(out, glm::vec3(0, 1, 0)));
                    const glm::vec3 before = glm::vec3(mid.x, plan.site.y + 0.3f, mid.z) + out * 1.5f;
                    sim.state.power.canals.push_back({wall->id, glm::inverse(wall->rot) * (along * 0.3f)});
                    if (shot == "drill") {
                        for (const Prop& p : sim.state.props) if (p.kind == Kind::Drill) { sim_move_prop(&sim, p.id, before + glm::vec3(0, 0.4f, 0) - out * 0.7f); break; }
                        run(30);
                        for (const Prop& p : sim.state.props) if (p.kind == Kind::Drill) { face(before, p.pos); break; }
                        in.presses[PressGrab]++;
                        run(20);
                        face(before, mid - along * 0.3f + glm::vec3(0, 0.2f, 0));
                        in.buttons = BtnUse;
                        run(40);
                        app->yaw = in.yaw;
                        app->pitch = in.pitch;
                        app->previous = app->current = sim.state;
                        return;
                    }
                    fetch(before);
                    for (const float step : {-0.9f, -0.4f}) {
                        face(before, mid + along * step + glm::vec3(0, 0.45f, 0));
                        in.presses[PressThrow]++;
                        run(10);
                    }
                    face(before, mid + along * 0.05f + glm::vec3(0, 0.25f, 0));
                    app->yaw = in.yaw;
                    app->pitch = in.pitch;
                    app->previous = app->current = sim.state;
                    return;
                }
                fetch(west + glm::vec3(0.3f, 0, 0.7f));
                if (shot != "plug") {
                    in.presses[PressUse]++;
                    go(west + glm::vec3(0.3f, 0, 0.7f));
                    sim.state.power.cables.push_back({0, 1, 0, {}, {}});
                    sim.state.power.on = true;
                    sim_step(&sim);
                    sim.state.power.on = shot == "lamps";
                    if (shot == "cables") fetch(door - glm::vec3(1.0f, 0, -1.2f));
                    sim.state.power.on = true;
                } else app->pitch = in.pitch = 0.75f;
                sim_teleport_player(&sim, 1, power_place(plan).post + glm::vec3(-1.1f, 0.5f, 0.1f), glm::half_pi<float>());
                if (shot == "plug") for (int i = 0; i < 30; i++) { in.move_y = 0; sim_set_input(&sim, 0, in); sim_step(&sim); }
                app->yaw = in.yaw;
                app->previous = app->current = sim.state;
                return;
            }
            if (shot == "stairs") {               // ASM-14: a doll's house, open to the south
                const Contract& plan = contract_of(sim.state);
                for (const char* name : {"Boris", "Olga", "Pavel"}) sim_add_player(&sim, name);
                glm::vec3 flight(0.0f);
                for (size_t i = 0; i < plan.slots.size(); i++) {
                    const Slot& slot = plan.slots[i];
                    if (slot.kind == Kind::PanelStairs) flight = slot.pos;
                    if (slot.pos.z > plan.site.z + 1.0f || (slot.storey && is_slab(slot.kind) && slot.pos.x > plan.site.x)) continue;
                    const uint16_t id = sim_spawn_prop(&sim, slot.kind, slot.pos, yaw_quat(slot.yaw));
                    find_prop(sim.state, id)->quality = 0.9f;
                    sim_place_panel(&sim, id, int(i));
                    sim.state.slots[i].mortared = true;
                }
                sim.state.molds[0].type = Kind::PanelStairs;
                sim.state.molds[1].type = Kind::PanelWell;
                sim_spawn_prop(&sim, Kind::PanelStairs, {1.3f, 1.05f, -4.6f}, yaw_quat(-0.5f));
                sim_teleport_player(&sim, 0, flight + glm::vec3(0.8f, 0.6f, 0.3f), 0.0f);
                sim_teleport_player(&sim, 1, plan.site + glm::vec3(-1.0f, 0.7f, 0.3f), 1.8f);
                sim_teleport_player(&sim, 2, plan.site + glm::vec3(-1.2f, 2.9f, 0.4f), 1.4f);
                for (int i = 0; i < 40; i++) sim_step(&sim);
                app->previous = app->current = sim.state;
                return;
            }
            if (shot == "wide") {                 // ASM-10
                const Contract& plan = contract_of(sim.state);
                const auto cast = [&](Kind kind, int slot) {
                    const uint16_t id = sim_spawn_prop(&sim, kind, {0, 3, 0});
                    find_prop(sim.state, id)->quality = 0.9f;
                    sim_place_panel(&sim, id, slot);
                };
                for (Kind kind : {Kind::PanelWall2, Kind::PanelDoor2}) cast(kind, kind == Kind::PanelWall2 ? 0 : 2);
                for (int i : {4, 5, 6}) cast(plan.slots[size_t(i)].kind, i);
                Mold& tray = sim.state.molds[2];
                tray.rebar = true;
                tray.type = Kind::PanelWall2;
                sim_spawn_prop(&sim, Kind::PanelSlab2, plan.site + glm::vec3(0.4f, 4.2f, 0.0f));
                sim_teleport_player(&sim, 0, {0, 0.5f, 12}, 0.0f);
                for (int i = 0; i < 2; i++) sim_step(&sim);
                app->previous = app->current = sim.state;
                return;
            }
            for (const char* name : {"Boris", "Olga", "Pavel"}) sim_add_player(&sim, name);
            const Contract& c = contract_of(sim.state);
            for (size_t i = 0; i < c.slots.size() && i < 5; i++) {
                const uint16_t id = sim_spawn_prop(&sim, c.slots[i].kind, c.slots[i].pos, yaw_quat(c.slots[i].yaw));
                find_prop(sim.state, id)->quality = 0.86f;
                sim_place_panel(&sim, id, int(i));
                if (i < 3) sim.state.slots[i].mortared = true;
            }
            truck(sim.state).mixer.count[IngCement] = 1;
            truck(sim.state).mixer.count[IngSand] = 2;
            sim.state.mixer.drum.count[IngCement] = 1;
            sim.state.mixer.drum.count[IngSand] = sim.state.mixer.drum.count[IngGravel] = 2;
            sim.state.mixer.drum.count[IngWater] = 1;
            sim.state.mixer.drum.state = app->options.view == "mixing" ? MixerState::Mixing : MixerState::Loading;
            sim.state.molds[0].rebar = true;
            sim.state.molds[0].buckets = 2;
            sim.state.molds[0].mix = 0.9f;
            sim.state.molds[0].cure = 0.4f;
            sim.state.molds[1].rebar = true;
            sim_spawn_prop(&sim, Kind::PanelWindow, {0.9f, 1.05f, -4.6f}, yaw_quat(glm::half_pi<float>()));
            sim_spawn_prop(&sim, Kind::Cement, {-9.0f, 0.2f, 2.2f});
            sim_spawn_prop(&sim, Kind::Sand, {-9.8f, 0.2f, 2.0f});
            sim_spawn_prop(&sim, Kind::Gravel, {-9.4f, 0.2f, 2.8f});
            sim_spawn_prop(&sim, Kind::Rebar, {-2.0f, 0.3f, 1.0f});
            const glm::vec3 spots[4] = {{0.5f, 0.45f, 3.4f}, {-6.2f, 0.45f, 1.0f}, {2.6f, 0.45f, 2.6f}, {-1.5f, 0.75f, 4.6f}};
            const float yaws[4] = {0.5f, -1.6f, 0.2f, 1.2f};
            for (int i = 0; i < 4; i++) sim_teleport_player(&sim, i, spots[i], yaws[i]);
            if (app->options.view == "crane") {
                const uint16_t load = sim_spawn_prop(&sim, Kind::PanelSlab, {3.0f, 0.2f, 3.4f});
                find_prop(sim.state, load)->quality = 0.9f;
            }
            if (app->options.view == "eyes" || app->options.view == "cab") {
                const Kind kind = Kind::Rebar;
                sim_spawn_prop(&sim, kind, {-5.3f, 0.2f, 2.0f}, yaw_quat(0.5f));
            }
            for (int step = 0; step < 90; step++) {
                for (int i = 0; i < 4; i++) {
                    PlayerInput in;
                    in.yaw = yaws[i];
                    in.pitch = 0.0f;
                    sim_set_input(&sim, i, in);
                }
                sim_step(&sim);
            }
            if (app->options.view == "eyes") {
                // grab the bar at one end and pull
                PlayerInput in;
                const auto step = [&](int n) { for (int i = 0; i < n; i++) { sim_set_input(&sim, 0, in); sim_step(&sim); } };
                sim_teleport_player(&sim, 0, {-6.6f, 0.45f, 2.5f}, 1.5f);
                const Prop* bar = nullptr;
                for (const Prop& p : sim.state.props) if (p.kind == Kind::Rebar && p.pos.x < -4.0f) bar = &p;
                const glm::vec3 d = glm::normalize(bar->pos - bar->rot * glm::vec3(0.7f, 0, 0) - eye_of(sim.state.players[0]));
                in.yaw = std::atan2(d.x, -d.z);
                in.pitch = std::asin(d.y);
                step(2);
                in.presses[PressGrab]++;
                step(2);
                in.pitch = -0.15f;
                step(60);
                app->yaw = in.yaw;
                app->pitch = in.pitch;
            }
            const std::string& view = app->options.view;
            if (view == "beacon" || view == "haul")
                for (Vehicle& v : sim.state.vehicles) v.beacon = true;
            if (view == "driver" || view == "exhaust") {      // two drivers looking opposite ways; all engines running
                const float looks[4] = {-0.55f, 1.2f, 0.0f, 0.0f};
                for (int i = 0; i < (view == "exhaust" ? 4 : 2); i++) {
                    sim.state.players[i].vehicle = uint8_t(i);
                    sim.state.vehicles[i].driver = uint8_t(i);
                    PlayerInput in;
                    in.yaw = looks[i];
                    sim_set_input(&sim, i, in);
                }
                for (int i = 0; i < 10; i++) sim_step(&sim);
            }
            if (view == "titan" || view == "titan_cab") {                // VEH-13
                PlayerInput in;
                Vehicle& v = sim.state.vehicles[int(VehicleKind::Titan)];
                sim.state.players[0].vehicle = uint8_t(VehicleKind::Titan);
                v.driver = 0;
                if (view == "titan") {
                    v.working = true;
                    v.lift = 0.72f;
                    v.reach = 26.0f;
                    v.swing = 0.9f;
                    v.hoist.rope = 9.0f;
                    v.hoist.tip = boom_tip(v);
                    v.hoist.hook = v.hoist.tip - glm::vec3(0, v.hoist.rope, 0);
                    const uint16_t slab = sim_spawn_prop(&sim, Kind::PanelSlab2, v.hoist.hook - glm::vec3(0, 0.75f, 0));
                    in.presses[PressGrab]++;
                    find_prop(sim.state, slab)->quality = 0.9f;
                }
                for (int i = 0; i < 40; i++) { sim_set_input(&sim, 0, in); sim_step(&sim); }
            }
            if (view == "cab" || view == "crane" || view == "seat" || view == "haul") {
                PlayerInput in;
                Player& me = sim.state.players[0];
                me.vehicle = uint8_t(view == "cab" ? VehicleKind::Digger : view == "haul" ? VehicleKind::Cargo : VehicleKind::Crane);
                sim.state.vehicles[me.vehicle].driver = 0;
                if (view == "haul") {
                    const Vehicle& v = cargo(sim.state);
                    sim_move_prop(&sim, sim.state.molds[1].prop, v.pos + v.rot * glm::vec3(0, 1.25f, 1.6f), v.rot * yaw_quat(1.5708f));
                }
                in.presses[PressThrow]++;
                for (int i = 0; i < 60; i++) {
                    in.move_y = view == "cab" ? 0.5f : view == "haul" ? 0.6f : -1.0f;
                    sim_set_input(&sim, 0, in);
                    sim_step(&sim);
                }
            }
            if (view == "smoke" || view == "cigarettes" || view == "sick") {      // SIT-02
                const glm::vec3 machine = machine_at(base_of(sim.state));
                for (int i = 0; i < 4; i++) {
                    sim_teleport_player(&sim, i, machine + glm::vec3(1.1f - 0.75f * float(i), 0.46f, i % 2 ? -1.5f : -1.9f), i % 2 ? 0.5f : -0.3f);
                    sim.state.players[i].smokes = i % 2 ? Brand::RoteFackel : Brand::DerStahlmann;
                    sim.state.players[i].burns = tune::CIGARETTE_SECONDS * (1.0f - 0.2f * float(i));
                    sim.state.players[i].flags = PlayerGrounded;
                }
                if (view == "sick") {
                    sim.state.players[0].sick = tune::SICK_SECONDS - 2.0f;
                    sim_teleport_player(&sim, 0, {-3.5f, 0.46f, 9.5f}, 0.3f);
                }
                if (view == "cigarettes") for (int i = 1; i < 4; i++) sim_teleport_player(&sim, i, machine + glm::vec3(4.0f + float(i), 0.46f, -6.0f), 0.0f);
                if (view == "cigarettes") sim_teleport_player(&sim, 0, machine + glm::vec3(0.1f, 0.46f, -1.15f), glm::pi<float>());
                app->yaw = view != "cigarettes" ? 0.3f : glm::pi<float>();
                app->pitch = -0.1f;
            }
            if (view == "mortar" || view == "mud") {              // ASM-12
                const std::vector<Slot>& slots = c.slots;
                sim_teleport_player(&sim, 0, {slots[0].pos.x - 1.9f, 0.45f, slots[0].pos.z - 2.3f}, 2.8f);
                for (int i = 0; i < 4; i++) sim.state.slots[size_t(i)].mortared = false;
                PlayerInput in;
                in.yaw = 2.8f;
                in.pitch = 0.05f;
                const auto step = [&](int n) { for (int i = 0; i < n; i++) { sim_set_input(&sim, 0, in); sim_step(&sim); } };
                uint16_t trowel = 0;
                for (const Prop& p : sim.state.props) if (p.kind == Kind::Trowel) trowel = p.id;
                sim_move_prop(&sim, trowel, eye_of(sim.state.players[0]) + look_dir(2.8f, 0.05f));
                step(1);
                in.presses[PressGrab]++;
                step(20);
                Prop* tool = find_prop(sim.state, trowel);
                tool->content = Content::Mortar;
                tool->quality = 1.0f;
                sim_move_prop(&sim, sim.state.tub.prop, {slots[0].pos.x - 0.6f, 0.4f, slots[0].pos.z - 1.0f});
                for (int i = 0; i < 2; i++) { in.presses[PressThrow]++; step(i ? 7 : 40); }
                app->yaw = in.yaw;
                app->pitch = in.pitch;
                if (view == "mud") sim.state.players[0].muddy = tune::MUD_SECONDS - 0.5f;
            }
            if (view == "steam") sim.state.steam[0] = true;
            if (app->options.view == "grave") {
                sim_teleport_player(&sim, 0, {14, 0.45f, 8}, 0.0f);
                sim_spawn_prop(&sim, Kind::PanelWindow, {14.4f, 3.5f, 8}, glm::angleAxis(1.45f, glm::vec3(1, 0, 0)));
                for (int i = 0; i < 80; i++) sim_step(&sim);
            }
            if (view == "rats") {                 // MOV-09: run, walk, work, lie
                for (int i = 0; i < 4; i++) sim_teleport_player(&sim, i, {4.0f + float(i) * 1.1f, 0.45f, 8.0f}, i == 1 ? -1.2f : 2.4f);
                for (int i = 0; i < 4; i++) sim.state.players[i].flags = PlayerGrounded;
                app->yaw = 2.4f;
                sim.state.players[0].vel = yaw_quat(2.4f) * glm::vec3(0, 0, -tune::RAT_SPRINT);
                sim.state.players[1].vel = yaw_quat(-1.2f) * glm::vec3(0, 0, -tune::RAT_WALK);
                sim.state.players[2].flags |= PlayerUsing;
                sim.state.players[3].knocked = 1.0f;
            }
            if (view == "inspection") {
                sim.state.contract.done = true;
                sim.state.contract.stars = 2;
                sim.state.contract.pay = 2150;
                sim.state.contract.deaths = 1;
                sim.state.contract.home = 12.0f;
            }
            if (view == "obituary") {
                sim.state.players[0].dead = 3.0f;
                sim.state.players[0].cause = Death::RunOver;
            }
            app->previous = app->current = sim.state;
        }

        void init(engine::Engine* e, void* user) {
            App* app = static_cast<App*>(user);
            if (!app_load(app, e)) { engine::engine_quit(e); return; }
            apply_settings(app, e);
            save_settings(app);                  // so that there is a file to look at from the first run on
            SDL_StartTextInput(renderer::renderer_window(&e->renderer));

            if (app->options.staged()) {
                app->show_help = app->options.view == "seat";
                const std::pair<const char*, Screen> screens[] = {{"settings", Screen::Settings}, {"sound", Screen::Sound}, {"language", Screen::Language}, {"controls", Screen::Controls},
                                                                       {"game", Screen::Game}, {"picture", Screen::Picture}, {"keys", Screen::Keys}};
                for (const auto& [name, screen] : screens) if (app->options.view == name) app->screen = screen;
                const std::pair<const char*, Page> pages[] = {{"menu", Page::Main}, {"play", Page::Play}, {"new", Page::New}, {"load", Page::Load}, {"slot", Page::Slot}, {"join", Page::Join}};
                for (const auto& [name, page] : pages) {
                    if (app->options.view != name) continue;
                    for (int i = 0; i < 3; i++) {
                        SaveFile f;
                        f.good = true;
                        f.top.info = {i == 0 ? "Olga's brigade" : "Brigade " + std::to_string(i), 1766900000 - i * 90000, 9300.0 - i * 2000.0};
                        f.top.level = i == 0 ? 2 : BUREAU;
                        f.top.placed = 4;
                        f.top.ledger.bulbles = 2350 - i * 700;
                        f.top.ledger.stars[0] = 4;
                        f.top.ledger.stars[1] = 3;
                        app->saves.push_back(f);
                    }
                    app->page = page;
                    app->new_name = "Brigade 3";
                    Yard y;
                    y.host = "Olga";
                    y.players = 2;
                    app->finder.yards = {y};
                    return;
                }
                if (start_hosting(app, e)) stage_scene(app);
                app->paused = app->options.view == "invite" || app->screen != Screen::None;
                return;
            }
            app->saves = list_saves(app->options);
            const std::string& wanted = app->options.load;
            if (!wanted.empty()) {
                for (const SaveFile& f : app->saves)
                    if (f.top.info.name == wanted) { start_playthrough(app, e, f.path, ""); return; }
                app->message = "There is no such playthrough.";
            } else if (app->options.host && (app->options.level != BUREAU || !keeps_files(app->options))) start_hosting(app, e);
            else if (app->options.host) {                                       // the newest one, or the first
                const bool any = !app->saves.empty() && app->saves[0].good;
                start_playthrough(app, e, any ? app->saves[0].path : "", suggest_name(app->saves));
            } else if (app->options.join) start_joining(app, e, app->options.address);
        }

        // Turns the frame's button presses into the input the simulation consumes.
        void gather_input(App* app, engine::Engine* e, float dt) {
            const input::Input* in = &e->input;
            const bool blocked = app->paused;
            const float speed = float(app->options.mouse) / 5.0f, up = app->options.invert ? -1.0f : 1.0f;
            const bool at_desk = app->current.bureau && app->current.desk.user == app->local;
            if (!blocked && !at_desk) {
                app->yaw += in->mouse_dx * MOUSE_SENSITIVITY * speed + input::axis_value(in, AxLookX) * PAD_LOOK_SPEED * dt;
                app->pitch = glm::clamp(app->pitch - up * in->mouse_dy * MOUSE_SENSITIVITY * speed
                                                   - up * input::axis_value(in, AxLookY) * PAD_LOOK_SPEED * dt, -1.5f, 1.5f);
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
            const int actions[PressCount] = {ActGrab, ActThrow, ActUse, ActRotate, ActRespawn, ActBeacon, ActHorn};
            for (int k = 0; k < PressCount; k++)
                if (input::action_pressed(in, actions[k])) out.presses[k]++;
            if (at_desk) {                       // the computer also takes the arrow keys and Enter
                const auto down = [&](Action a) { return input::action_down(in, a) ? 1.0f : 0.0f; };
                out.move_x = glm::clamp(out.move_x + down(ActRight) - down(ActLeft), -1.0f, 1.0f);
                out.move_y = glm::clamp(out.move_y + down(ActUp) - down(ActMenuDown), -1.0f, 1.0f);
                if (input::action_pressed(in, ActAccept)) out.presses[PressUse]++;
            }
        }

        // A new level: look where the work is, and forget the vehicle we sat in.
        void follow_level(App* app) {
            const int level = level_of(app->current);
            if (level == app->level) return;
            app->level = level;
            app->previous = app->current;
            app->seat = -1;
            if (app->options.staged()) return;
            app->yaw = level == BUREAU ? -glm::half_pi<float>() : 0.0f;
            app->pitch = 0.0f;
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
                const Ledger before = sim.state.ledger;
                sim_step(&sim);
                app->playthrough.played += double(dt);
                app->since_save += dt;
                // SAV-04: when something was earned or bought, on arriving somewhere, and every now and then
                if (sim.state.ledger.bulbles != before.bulbles || before.owned != sim.state.ledger.owned || level_of(sim.state) != app->saved_level || app->since_save > tune::AUTOSAVE_SECONDS)
                    save_playthrough(app);
                if (app->ticks % (60 / tune::SNAPSHOT_HZ) == 0) host_broadcast(&app->host);
                app->current = sim.state;
            } else if (app->mode == Mode::Joined) {
                if (client_receive(&app->net, app->clock)) {
                    app->previous = app->current.props.empty() ? app->net.state : app->current;
                    app->current = app->net.state;
                    app->since_snapshot = 0.0f;
                    app->local = app->net.player;
                    if (!app->predictor.world.impl)
                        predictor_create(&app->predictor, app->current.players[app->local].pos, level_of(app->current));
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
            if (level_of(a) != level_of(b)) return out;
            for (int i = 0; i < tune::MAX_PLAYERS; i++)
                if (a.players[i].active && b.players[i].active && glm::distance(a.players[i].pos, b.players[i].pos) < 2.0f)
                    out.players[i].pos = glm::mix(a.players[i].pos, b.players[i].pos, t);
            for (Prop& p : out.props) {
                if (p.flags & PropSlotted) continue;             // stands still, and there may be a thousand
                const Prop* old = prop_in(a, p.id);
                if (!old || glm::distance(old->pos, p.pos) > 2.0f) continue;
                p.pos = glm::mix(old->pos, p.pos, t);
                p.rot = glm::slerp(old->rot, p.rot, t);
            }
            for (Blob& flying : out.blobs) flying.pos -= flying.vel * (1.0f - t) / 60.0f;
            const auto hoist = [t](Hoist* h, const Hoist& from) {
                if (glm::distance(from.hook, h->hook) > 3.0f) return;
                h->hook = glm::mix(from.hook, h->hook, t);
                h->tip = glm::mix(from.tip, h->tip, t);
            };
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& from = a.vehicles[i];
                Vehicle& v = out.vehicles[i];
                if (glm::distance(from.pos, v.pos) > 3.0f) continue;
                v.pos = glm::mix(from.pos, v.pos, t);
                v.rot = glm::slerp(from.rot, v.rot, t);
                v.wheel_drop = glm::mix(from.wheel_drop, v.wheel_drop, t);
                v.swing = from.swing + std::remainder(v.swing - from.swing, glm::two_pi<float>()) * t;
                v.lift = glm::mix(from.lift, v.lift, t);
                v.reach = glm::mix(from.reach, v.reach, t);
                hoist(&v.hoist, from.hoist);
            }
            return out;
        }

        // SIT-03: how bad we feel, 0..1. Comes quickly, goes slowly.
        float unwell(const Player& p) {
            if (p.sick <= 0.0f) return 0.0f;
            return glm::smoothstep(0.0f, 0.9f, tune::SICK_SECONDS - p.sick) * glm::smoothstep(0.0f, 2.8f, p.sick);
        }

        // MOV-01: on foot the camera sits in the rat's eyes. VEH-01: at the wheel it circles the vehicle.
        // The dead look at themselves.
        void update_camera(App* app, engine::Engine* e, const GameState& view, float dt) {
            const Player& me = view.players[app->local];
            if (view.bureau && view.desk.user == app->local) {
                // up to the tube
                const glm::vec3 at = BUREAU_SCREEN + glm::vec3(0.31f, 0.0f, 0.0f);
                app->camera = glm::distance(app->camera, at) > 3.0f || app->options.staged() ? at : glm::mix(app->camera, at, 1.0f - std::exp(-9.0f * dt));
                app->yaw = -glm::half_pi<float>();
                app->pitch = 0.0f;
                renderer::renderer_set_camera(&e->renderer, app->camera, app->yaw, app->pitch);
                return;
            }
            if (me.dead > 0.0f) {
                const float t = float(app->clock) * 0.35f;
                const glm::vec3 eye = me.pos + glm::vec3(std::sin(t) * 2.4f, 1.9f, std::cos(t) * 2.4f);
                app->camera = {eye.x, std::max(eye.y, ground_height(world_of(view), eye.x, eye.z) + 0.4f), eye.z};
                const glm::vec3 d = glm::normalize(me.pos - glm::vec3(0, 0.3f, 0) - app->camera);
                renderer::renderer_set_camera(&e->renderer, app->camera, std::atan2(d.x, -d.z), std::asin(d.y));
                return;
            }
            if (me.vehicle != NOBODY) {
                const Vehicle& v = view.vehicles[me.vehicle];
                const glm::vec3 back = -look_dir(app->yaw, app->pitch);
                // the crane's camera rises with the hook and steps back from a long boom
                const float high = v.working ? glm::clamp(v.hoist.hook.y - v.pos.y - 3.0f, 0.0f, v.kind == VehicleKind::Titan ? 26.0f : 12.0f) * 0.75f : 0.0f;
                const glm::vec3 target = v.pos + glm::vec3(0, v.kind == VehicleKind::Titan ? 4.0f + high : v.kind == VehicleKind::Crane ? 3.0f + high : 2.0f, 0);
                float wanted = v.kind == VehicleKind::Titan ? (v.working ? 16.0f + std::max(0.0f, v.reach - 9.0f) * 0.7f : 13.0f) : v.kind == VehicleKind::Crane ? (v.working ? 13.0f + std::max(0.0f, v.reach - 9.0f) * 0.7f : 10.0f) : v.kind == VehicleKind::Cargo ? 10.0f : 8.0f;
                physics::World* world = app->mode == Mode::Hosting ? &app->sim->world : &app->predictor.world;
                const uint32_t own = app->mode == Mode::Hosting ? app->sim->vehicles[me.vehicle].body.body : app->predictor.vehicles[me.vehicle];
                physics::RayHit hit{};
                if (world->impl && physics::world_raycast(world, target, back, wanted, &hit, own) && hit.user == STATIC_USER)
                    wanted = std::max(2.5f, hit.distance - 0.4f);
                // in at once, so nothing blocks the view; out gently
                app->orbit = wanted < app->orbit ? wanted : app->orbit + (wanted - app->orbit) * (1.0f - std::exp(-3.0f * dt));
                app->camera = target + back * app->orbit;
                app->camera.y = std::max(app->camera.y, ground_height(world_of(view), app->camera.x, app->camera.z) + 0.35f);
                renderer::renderer_set_camera(&e->renderer, app->camera, app->yaw, app->pitch);
                return;
            }
            app->camera = eye_of(me);
            if (me.knocked > 0.0f) app->camera.y -= 0.45f;
            // SIT-03: the head swims
            const float ill = unwell(me), t = float(std::fmod(app->clock, 1000.0));
            renderer::renderer_set_camera(&e->renderer, app->camera, app->yaw + 0.045f * ill * std::sin(t * 1.7f), app->pitch + 0.03f * ill * std::sin(t * 2.3f));
        }

        // The driver's view turns with the vehicle (and with its boom or arm); the mouse turns it further.
        void follow_seat(App* app, const GameState& view) {
            const Player& me = view.players[app->local];
            const int seat = me.vehicle == NOBODY ? -1 : int(me.vehicle);
            if (seat >= 0) {
                const float yaw = vehicle_yaw(view, seat);
                if (seat != app->seat) {
                    // from beside the boom, or it would hide its own hook
                    app->yaw = is_crane(view.vehicles[seat].kind) ? yaw - 0.55f : yaw;
                    app->pitch = -0.28f;
                    app->orbit = 5.0f;
                } else app->yaw = std::remainder(app->yaw + std::remainder(yaw - app->seat_yaw, glm::two_pi<float>()), glm::two_pi<float>());
                app->seat_yaw = yaw;
            } else if (app->seat >= 0) {
                app->pitch = 0.0f;               // back on our own feet
            }
            app->seat = seat;
        }

        void stage_camera(App* app, engine::Engine* e) {
            const struct { const char* name; glm::vec3 eye, at; } shots[] = {
                {"yard", {-9, 9, 19}, {-3, 0.3f, -2}}, {"site", {1.5f, 4.2f, 8.5f}, {3, 0.8f, 0}},
                {"crane", {-20, 5, 6}, {-12.5f, 1.8f, 13}},
                {"titan", {-24.0f, 6.0f, -12.0f}, {-13.0f, 8.0f, 11.0f}}, {"titan_cab", {-20.2f, 2.9f, 8.6f}, {-17.6f, 1.9f, 12.0f}}, {"fleet", {-14.0f, 8.5f, -1.5f}, {-8.5f, 1.0f, 14.0f}}, {"mixer", {-9.9f, 1.75f, -2.6f}, {-8.0f, 0.65f, -0.6f}}, {"mixing", {-6.4f, 1.5f, -2.5f}, {-8.0f, 0.65f, -0.6f}},
                {"truck", {-7.0f, 2.2f, 8.6f}, {-10.5f, 1.2f, 14}}, {"cargo", {10.5f, 2.2f, 9.0f}, {5.8f, 1.1f, 14.4f}}, {"mold", {-5.2f, 1.7f, 2.0f}, {-1.4f, 0.3f, 4.6f}},
                {"steam", {-5.4f, 2.0f, -6.6f}, {-1.7f, 0.8f, -4.6f}}, {"tap", {-10.1f, 1.35f, 5.3f}, {-8.9f, 0.6f, 7.0f}},
                {"digger", {-4.6f, 2.3f, 11.0f}, {-1.5f, 1.4f, 14.6f}},
                {"river", {24, 6, 24}, {48, -1, 8}}, {"hill", {-40, 14, 20}, {-62, 6, -22}}, {"dacha", {58, 6, 2}, {66, 2.5f, -14}},
                {"beacon", {-4.0f, 7.0f, 2.0f}, {-4.0f, 0.8f, 15.0f}}, {"road", {52, 13, 25}, {68, 0, -2}},
                {"bureau", {2.2f, 1.75f, 0.9f}, {-1.6f, 0.8f, -0.35f}}, {"tundra", {15, 11, 21}, {-3, 1, -1}}, {"steppe", {18, 9, 26}, {-1, 3, 3}},
                {"large", {17, 10, 27}, {-3, 5.5f, 0}}, {"order", {21, 13, 25}, {4, 3, 0}}, {"order2", {21, 13, 25}, {4, 3, 0}}, {"climb", {17.5f, 7.5f, 8.5f}, {10, 4.5f, 1}}, {"crash", {17, 9, 19}, {5, 5, 0}},
                {"cables", {-9.5f, 3.2f, 14.6f}, {-2.6f, 0.8f, 9.2f}}, {"lamps", {-2.3f, 1.35f, 9.1f}, {-0.2f, 1.35f, 6.4f}},
                {"container", {-1.5f, 2.3f, 7.0f}, {4.0f, 0.4f, 13.5f}},
                {"stairs", {4.6f, 5.2f, 7.4f}, {5.7f, 1.9f, 0.0f}}, {"wide", {-1.0f, 5.2f, 13.5f}, {2.6f, 0.9f, 2.0f}}, {"rats", {5.0f, 1.25f, 11.0f}, {5.5f, 0.45f, 8.0f}}, {"rack", {-4.3f, 1.5f, 11.6f}, {-5.6f, 0.95f, 14.4f}},
                {"smoke", {-7.0f, 1.25f, 10.4f}, {-7.0f, 0.7f, 13.0f}}, {"exhaust", {-20.0f, 3.6f, 10.0f}, {-11.5f, 2.2f, 14.2f}}, {"driver", {-12.1f, 2.4f, 8.6f}, {-12.1f, 1.7f, 12.4f}}};
            const World& w = world_of(app->current);
            if (!w.yards.empty()) {
                const glm::vec3 lot = w.yards.front().middle, work = w.yards.back().middle;
                glm::vec3 eye = lot + glm::vec3(-15.0f, 11.0f, -21.0f), at = lot + glm::vec3(0.0f, 0.5f, 4.0f);
                if (app->options.view == "map") { eye = {0.0f, 200.0f, 30.0f}; at = {0.0f, 0.0f, 2.0f}; }
                if (app->options.view == "away") { eye = work + glm::vec3(20.0f, 14.0f, 30.0f); at = work + glm::vec3(-2.0f, 0.0f, -4.0f); }
                if (app->options.view == "gigantic") {                      // from the south-east, a little above the roof
                    const Contract& c = contract_of(app->current);
                    const float size = std::max(float(c.rooms) * tune::PANEL_PITCH, float(c.storeys) * STOREY);
                    at = c.site + glm::vec3(0.0f, float(c.storeys) * STOREY * 0.42f, 0.0f);
                    eye = at + glm::vec3(0.75f, 0.5f, 1.15f) * size;
                }
                if (app->options.view == "around") { eye = lot + glm::vec3(32.0f, 24.0f, 44.0f); at = lot - glm::vec3(20.0f, 0.0f, 40.0f); }
                if (app->options.view == "on_the_road") {
                    const Road& road = w.roads.front();
                    const size_t half = road.line.size() / 2, next = std::min(half + 8, road.line.size() - 1);
                    eye = {road.line[half].x, road.height[half] + 3.0f, road.line[half].y};
                    at = {road.line[next].x, road.height[next] + 1.0f, road.line[next].y};
                }
                const glm::vec3 d = glm::normalize(at - eye);
                app->camera = eye;
                renderer::renderer_set_camera(&e->renderer, eye, std::atan2(d.x, -d.z), std::asin(d.y));
                return;
            }
            for (const auto& shot : shots) {
                if (app->options.view != shot.name) continue;
                const glm::vec3 d = glm::normalize(shot.at - shot.eye);
                app->camera = shot.eye;
                renderer::renderer_set_camera(&e->renderer, shot.eye, std::atan2(d.x, -d.z), std::asin(d.y));
            }
        }

        Volume volume_group(Sound sound) {
            switch (sound) {
                case Sound::Engine: return VolEngines;
                case Sound::Dig: return VolMachines;
                case Sound::Horn:
                case Sound::Ding:
                case Sound::Buzzer:
                case Sound::Fanfare: return VolSignals;
                default: return VolEffects;
            }
        }

        // Everything the game plays goes through these two, so no sound can escape its slider.
        void play(App* app, int sound, Volume group, float volume, float pitch = 1.0f) {
            const float v = volume * volume_of(app, group);
            if (v > 0.0f) audio::audio_play(&app->audio, sound, v, pitch);
        }
        void loop(App* app, int sound, Volume group, bool on, float volume, float pitch = 1.0f) {
            audio::audio_set_loop(&app->audio, sound, on, volume * volume_of(app, group), pitch);
        }

        // VEH-11: one recording, four voices. The horn belongs to whatever stands where it came from.
        float horn_pitch(const GameState& s, glm::vec3 at) {
            const float voices[tune::VEHICLE_KINDS] = {0.86f, 1.14f, 1.5f, 1.0f, 0.62f};       // crane, cement truck, excavator, cargo truck, ultra heavy crane
            VehicleKind nearest = VehicleKind::Cargo;
            float best = 1e9f;
            for (int i = 0; i < tune::VEHICLES; i++) {
                const float d = glm::distance(s.vehicles[i].pos, at);
                if (s.vehicles[i].model && d < best) { best = d; nearest = s.vehicles[i].kind; }
            }
            return voices[int(nearest)];
        }

        void play_events(App* app, const GameState& s) {
            if (s.event_seq < app->heard) app->heard = 0;
            const uint32_t oldest = s.event_seq > EVENT_HISTORY ? s.event_seq - EVENT_HISTORY + 1 : 1;
            for (uint32_t seq = std::max(app->heard + 1, oldest); seq <= s.event_seq; seq++) {
                const Event& ev = s.events[seq % EVENT_HISTORY];
                if (ev.seq != seq) continue;
                const float volume = glm::clamp(1.3f - glm::distance(ev.pos, app->camera) / 30.0f, 0.1f, 1.0f);
                if (ev.sound == Sound::Splash && !s.bureau && glm::distance(ev.pos, base_of(s).tap) < 0.1f) app->tap_opened = app->clock;
                const int i = int(ev.sound);
                if (i < int(app->sounds.size()))
                    play(app, app->sounds[size_t(i)], volume_group(ev.sound), ev.sound == Sound::Fanfare ? 1.0f : volume,
                         ev.sound == Sound::Horn ? horn_pitch(s, ev.pos) : 1.0f);
            }
            app->heard = s.event_seq;
        }

        // Engine speed for a road speed: through the gears, falling back at every change.
        float revs_at(VehicleKind kind, float speed) {
            if (kind == VehicleKind::Digger) return speed > 0.2f ? 1.3f + 0.4f * std::min(1.0f, speed / tune::DIGGER_SPEED) : 1.0f;
            const float gears[] = {0.0f, 2.4f, 5.2f, tune::DRIVE_SPEED * 1.1f};
            for (int g = 0; g < 3; g++)
                if (speed < gears[g + 1]) {
                    const float t = (speed - gears[g]) / (gears[g + 1] - gears[g]);
                    return g ? 1.3f + 0.6f * t : 1.0f + 0.85f * t;
                }
            return 1.9f;
        }

        // VEH-10: every vehicle has its own engine, heard from where it stands.
        void vehicle_sounds(App* app, const GameState& s, float dt) {
            if (dt <= 0.0f) return;
            float roll = 0.0f, roll_speed = 0.0f, tracks = 0.0f, track_speed = 0.0f, pump = 0.0f, reverse = 0.0f;
            struct { float volume = 0.0f, revs = 1.0f; } heard[tune::VEHICLE_KINDS];      // of several of a kind the loudest
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                MotorSound& m = app->motors[i];
                const float near = glm::clamp(1.2f - glm::distance(v.pos, app->camera) / 40.0f, 0.0f, 1.0f);
                const float forward = glm::dot(v.vel, v.rot * glm::vec3(0, 0, -1)), speed = std::fabs(forward);
                const bool on = v.driver != NOBODY;
                if (on && !m.running) m.started = app->clock;
                m.running = on;

                const float tool = v.swing + v.lift + v.reach + v.hoist.rope;
                const bool moving = on && v.working && std::fabs(tool - m.tool) > 0.08f * dt;
                m.tool = tool;
                m.pump += ((moving ? 1.0f : 0.0f) - m.pump) * (1.0f - std::exp(-8.0f * dt));

                const float push = glm::clamp((speed - m.speed) / dt * 0.04f, 0.0f, 0.15f);      // pulling hard
                m.speed = speed;
                // the starter turns first; when the driver leaves, the engine dies away
                const bool caught = on && app->clock - m.started > 0.9;
                const float revs = on ? std::max(revs_at(v.kind, speed) + push, 1.0f + 0.35f * m.pump) : 0.45f;
                m.revs += (revs - m.revs) * (1.0f - std::exp(-(on ? 6.0f : 3.0f) * dt));
                const float loud = caught ? 0.55f + 0.4f * glm::clamp(m.revs - 1.0f, 0.0f, 1.0f) : 0.0f;
                m.volume += (loud - m.volume) * (1.0f - std::exp(-5.0f * dt));
                if (auto& loudest = heard[int(v.kind)]; v.model && m.volume * near > loudest.volume) loudest = {m.volume * near, m.revs};

                pump = std::max(pump, m.pump * near);
                if (on && forward < -0.4f) reverse = std::max(reverse, near);
                if (v.kind == VehicleKind::Digger) {
                    if (const float clank = std::min(1.0f, speed) * near; clank > tracks) { tracks = clank; track_speed = speed; }
                    continue;
                }
                const float rumble = std::min(1.0f, speed / 6.0f) * near;
                if (rumble > roll) { roll = rumble; roll_speed = speed; }
                if (speed > 3.0f) m.rolled = true;
                if (m.rolled && speed < 0.3f) {
                    m.rolled = false;
                    play(app, app->sound_airbrake, VolEngines, 0.5f * near);
                }
            }
            for (int k = 0; k < tune::VEHICLE_KINDS; k++) loop(app, app->loop_motor[k], VolEngines, heard[k].volume > 0.01f, heard[k].volume, heard[k].revs);
            loop(app, app->loop_roll, VolEngines, roll > 0.02f, 0.8f * roll, 0.75f + 0.05f * roll_speed);
            loop(app, app->loop_tracks, VolEngines, tracks > 0.02f, 0.8f * tracks, 0.5f + 0.2f * track_speed);
            loop(app, app->loop_crane, VolMachines, pump > 0.02f, 0.8f * pump, 0.9f + 0.1f * pump);
            loop(app, app->loop_reverse, VolSignals, reverse > 0.0f, 0.5f * reverse);
        }

        void loops(App* app, const GameState& s, float dt) {
            const auto near = [&](glm::vec3 p) { return glm::clamp(1.2f - glm::distance(p, app->camera) / 22.0f, 0.0f, 1.0f); };
            float turning = 0.0f, pitch = 1.0f;
            for (const Vehicle& v : s.vehicles) if (v.model && v.kind == VehicleKind::Truck && v.mixer.state == MixerState::Mixing) turning = std::max(turning, 0.7f * near(v.pos));
            if (const Prop* small = find_prop(s, s.mixer.prop); small && s.mixer.drum.state == MixerState::Mixing && 0.5f * near(small->pos) > turning) {
                turning = 0.5f * near(small->pos);
                pitch = 1.35f;                              // a small drum rattles higher
            }
            loop(app, app->loop_mixer, VolMachines, turning > 0.01f, turning, pitch);
            float hiss = 0.0f, pressure = 0.0f;
            for (int i = 0; i < tune::MOLDS; i++) {          // swells and dies away with the steam one sees
                const Prop* body = find_prop(s, s.molds[i].prop);
                const float loud = body ? app->steam_open[i] * near(body->pos) : 0.0f;
                if (loud > hiss) { hiss = loud; pressure = app->steam_open[i]; }
            }
            loop(app, app->loop_steam, VolMachines, hiss > 0.02f, 0.6f * hiss, 0.8f + 0.2f * pressure);
            float drilling = 0.0f;
            for (const Player& p : s.players) {
                const Prop* held = p.active && (p.flags & PlayerUsing) ? find_prop(s, p.held) : nullptr;
                if (held && held->kind == Kind::Drill) drilling = std::max(drilling, near(held->pos));
            }
            loop(app, app->loop_drill, VolMachines, drilling > 0.02f, 0.6f * drilling, 1.0f);
            vehicle_sounds(app, s, dt);
        }

        void stop_loops(App* app) {
            for (int id : {app->loop_mixer, app->loop_steam, app->loop_crane, app->loop_drill, app->loop_roll, app->loop_tracks, app->loop_reverse})
                audio::audio_set_loop(&app->audio, id, false);
            for (int id : app->loop_motor) audio::audio_set_loop(&app->audio, id, false);
            for (MotorSound& m : app->motors) m = MotorSound{};
        }

        void frame_update(engine::Engine* e, void* user, float dt, float alpha) {
            App* app = static_cast<App*>(user);
            app->frames++;
            app->frame_dt = dt;
            app->scene.used = 0;
            e->renderer.settings.blur = 0.0f;

            const bool in_settings = app->screen != Screen::None;    // what is opened below starts with the next frame
            if (app->mode == Mode::Menu) {
                if (!app->options.hidden()) finder_update(&app->finder, app->options.port, app->clock);
                if (in_settings && app->capturing < 0 && input::action_pressed(&e->input, ActMenu)) settings_back(app, e);
                if (!in_settings) menu_update(app, e);
            } else {
                gather_input(app, e, dt);
                if (input::action_pressed(&e->input, ActMenu) && in_settings) {
                    if (app->capturing < 0) settings_back(app, e);
                } else if (input::action_pressed(&e->input, ActMenu)) {
                    app->paused = !app->paused;
                    app->menu_row = 0;
                    app->notice.clear();
                    mouse_capture(e, !app->paused);
                }
                if (input::action_pressed(&e->input, ActHelp) && !in_settings) app->show_help = !app->show_help;
            }

            if (app->mode == Mode::Menu) {
                app->level = -100;
                // a slow lap around the yard behind the menu
                const float t = float(SDL_GetTicks()) * 0.00006f;
                const glm::vec3 eye(std::sin(t) * 21.0f, 9.5f, std::cos(t) * 21.0f);
                app->camera = eye;
                renderer::renderer_set_camera(&e->renderer, eye, std::atan2(-eye.x, eye.z) - 0.42f, -0.36f);      // the yard stands beside the poster
                GameState empty;
                for (int i = 0; i < 2; i++) {
                    Prop mold;
                    mold.id = uint16_t(i + 1);
                    mold.kind = Kind::Mold;
                    mold.pos = yard::MOLD_HOME[i];
                    empty.props.push_back(mold);
                    empty.molds[i].prop = mold.id;
                }
                Prop mixer;
                mixer.id = empty.mixer.prop = 3;
                mixer.kind = Kind::Mixer;
                mixer.pos = classic_world(Land::Meadow).base.mixer;
                empty.props.push_back(mixer);
                for (int i = 0; i < tune::VEHICLE_KINDS; i++) {
                    Vehicle& v = empty.vehicles[i];
                    v.model = 1;
                    v.kind = VehicleKind(i);
                    v.pos = yard::PARKING[i];
                    v.rot = yaw_quat(yard::PARKING_YAW);
                    v.wheel_drop = 0.3f;
                    rest_arm(v);
                    v.hoist.tip = boom_tip(v);
                    v.hoist.hook = v.hoist.tip - glm::vec3(0, v.hoist.rope, 0);
                }
                empty.slots.assign(contract_of(empty).slots.size(), SlotState{});
                draw_world(app, e, empty, dt);
            } else {
                app->since_snapshot += dt;
                follow_level(app);
                const float t = app->mode == Mode::Hosting
                    ? alpha : std::min(1.0f, app->since_snapshot * float(tune::SNAPSHOT_HZ));
                GameState view = blend(app->previous, app->current, t);
                if (app->mode == Mode::Joined && app->predictor.world.impl) {
                    Player& me = view.players[app->local];
                    if (me.active) { me.pos = app->predictor.position; me.yaw = app->yaw; }
                }
                if (app->mode == Mode::Hosting) view.players[app->local].yaw = app->yaw;

                const bool ready = app->mode == Mode::Hosting || (app->net.link == Link::Connected && app->net.tick > 0);
                if (ready) {
                    follow_seat(app, view);
                    update_camera(app, e, view, dt);
                    if (app->options.staged()) stage_camera(app, e);
                    // SIT-03: too many cigarettes: everything blurs and doubles, in waves
                    const float ill = unwell(view.players[app->local]), wave = float(std::fmod(app->clock, 1000.0));
                    e->renderer.settings.blur = ill * (0.8f + 0.2f * std::sin(wave * 2.6f));
                    e->renderer.settings.double_vision = {0.03f + 0.012f * std::sin(wave * 1.3f), 0.008f * std::sin(wave * 1.9f)};
                    draw_world(app, e, view, dt);
                    if (!app->paused) draw_hud(app, e, view);
                    play_events(app, app->current);
                    loops(app, view, dt);
                } else {
                    draw_waiting(e, app->net.rejoining ? tr("Lost the host. Knocking again...") : tr("Knocking on the gate..."));
                }
                if (app->paused && !in_settings) pause_update(app, e);
            }
            if (in_settings && app->screen != Screen::None) settings_update(app, e);
            if (app->frames % 60 == 0 && app->set_drag < 0) save_settings(app);        // UI-02
            loop(app, app->loop_ambient, VolSurroundings, app->mode != Mode::Menu || app->screen == Screen::Sound, 0.5f);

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
                    SDL_Log("run finished: mode %d, player %d, players %d, props %d, %.0f fps",
                            int(app->mode), app->local, players, int(app->current.props.size()), double(e->stats.fps));
                    engine::engine_quit(e);
                } else if (!app->options.screenshot.empty() && app->clock > app->options.seconds - 0.5f) {
                    renderer::renderer_request_screenshot(&e->renderer, app->options.screenshot.c_str());
                }
            }
        }

        void shutdown(engine::Engine* e, void* user) {
            App* app = static_cast<App*>(user);
            leave_session(app, e, "");
            save_settings(app);
            finder_close(&app->finder);
            for (auto& r : app->scene.pool) renderer::renderer_remove_renderable(&e->renderer, r.get());
            app->scene.pool.clear();
            audio::audio_destroy(&app->audio);
        }
    }

    namespace {
        // Lets the players in, once app->sim holds a level.
        bool open_yard(App* app, engine::Engine* e) {
            app->local = sim_add_player(app->sim.get(), app->options.name.c_str());
            const bool online = !app->options.staged();
            if (online && !host_start(&app->host, app->sim.get(), app->options.port)) {
                app->save_path.clear();          // nothing happened yet
                leave_session(app, e, "could not open the port: is another yard already running?");
                return false;
            }
            app->host.sim = app->sim.get();
            app->previous = app->current = app->sim->state;
            app->own_host = net::primary_host();
            if (app->options.upnp && !app->options.hidden()) net::portmap_start(&app->portmap, app->options.port, "Soviet Rats");
            enter_session(app, e, Mode::Hosting);
            return true;
        }
    }

    bool start_hosting(App* app, engine::Engine* e) {
        app->sim = std::make_unique<Sim>();
        app->save_path.clear();
        Loadout loadout;
        if (app->options.view == "wide" && app->options.staged()) loadout = {{0, 0, 0, 0, 1, 1, 1, 1}, 2, 1, 4, 2};
        if (app->options.view == "fleet" && app->options.staged()) loadout = {{1, 1, 0, 1, 1, 1, 0, 0, 1}, 3, 0, 4, 2};
        if (!sim_create(app->sim.get(), app->options.level, loadout)) { app->sim.reset(); return false; }
        return open_yard(app, e);
    }

    bool start_playthrough(App* app, engine::Engine* e, const std::string& path, const std::string& new_name) {
        app->sim = std::make_unique<Sim>();
        if (path.empty()) {
            app->playthrough = {new_name, 0, 0.0};
            if (!sim_create(app->sim.get(), BUREAU)) { app->sim.reset(); return false; }
            app->sim->state.ledger.board = next_board(std::random_device{}());      // every bureau gets its own telegrams
        } else if (!load_playthrough(app, path)) {
            app->sim.reset();
            app->message = "This playthrough is damaged or from a newer version of the game.";
            return false;
        }
        app->save_path = path.empty() ? new_save_path(app->options, new_name) : path;
        if (!open_yard(app, e)) return false;
        save_playthrough(app);
        return true;
    }

    void start_joining(App* app, engine::Engine* e, const std::string& address) {
        app->previous = app->current = GameState{};
        if (!client_connect(&app->net, address.c_str(), app->options.port, app->options.name.c_str(), app->clock)) {
            app->message = app->net.problem;
            return;
        }
        enter_session(app, e, Mode::Joined);
    }

    void leave_session(App* app, engine::Engine* e, const char* why) {
        save_playthrough(app);
        app->save_path.clear();
        stop_loops(app);
        host_stop(&app->host);
        client_close(&app->net);
        net::portmap_stop(&app->portmap);
        predictor_destroy(&app->predictor);
        if (app->sim) sim_destroy(app->sim.get());
        app->sim.reset();
        app->mode = Mode::Menu;
        app->paused = false;
        app->screen = Screen::None;
        app->message = why;
        app->saves = app->options.staged() ? app->saves : list_saves(app->options);
        open_page(app, Page::Main);
        mouse_capture(e, false);
        SDL_StartTextInput(renderer::renderer_window(&e->renderer));
    }

    float volume_of(const App* app, Volume v) {
        const auto heard = [&](Volume k) { const float x = float(app->options.volume[k]) / 10.0f; return x * x; };   // half way sounds half as loud
        return heard(VolEverything) * (v == VolEverything ? 1.0f : heard(v));
    }

    void preview_volume(App* app, Volume v) {
        const Sound examples[VolCount] = {Sound::Ding, Sound::Engine, Sound::Dig, Sound::Horn, Sound::Thud, Sound::Count};
        const size_t i = size_t(examples[v]);               // the surroundings are heard anyway
        if (i < app->sounds.size()) play(app, app->sounds[i], v, 0.8f);
    }

    void settings_back(App* app, engine::Engine* e) {
        const Screen from = app->screen;
        app->screen = from == Screen::Settings ? Screen::None : from == Screen::Keys ? Screen::Controls : Screen::Settings;
        app->set_row = from == Screen::Settings ? 0 : from == Screen::Keys ? KEYS_ROW : int(from) - int(Screen::Game);    // where we came from
        app->set_drag = -1;
        app->sure = false;
        if (from == Screen::Game && app->mode != Mode::Menu) SDL_StopTextInput(renderer::renderer_window(&e->renderer));
        save_settings(app);
    }

    void apply_settings(App* app, engine::Engine* e) {
        const Options& o = app->options;
        renderer::RenderSettings& r = e->renderer.settings;
        r.vsync = o.vsync;
        r.samples = std::min(o.samples, renderer::renderer_max_samples(&e->renderer));
        r.shadows_enabled = o.shadows > 0;
        r.shadow_map_size = o.shadows >= 3 ? 4096 : o.shadows == 1 ? 1024 : 2048;
        r.outlines_enabled = o.outlines;
        r.fov_deg = view_degrees(o.view_width);
        SDL_Window* window = renderer::renderer_window(&e->renderer);
        if (!o.hidden() && bool(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != o.fullscreen) SDL_SetWindowFullscreen(window, o.fullscreen);
        bind_inputs(&e->input, o);
    }

    void open_page(App* app, Page page, int row) {
        app->page = page;
        app->menu_row = row;
        app->sure = false;
    }

    engine::GameHooks app_hooks(App* app) {
        return {app, init, fixed_update, frame_update, nullptr, shutdown};
    }
}
