// Screen-space interface: order slip, prompts, station signs, menu and pause screen.
#include <algorithm>
#include <cmath>
#include <string>

#include "app.hpp"

namespace rats::client {
    namespace {
        const glm::vec4 WHITE{1, 1, 1, 1}, INK{0.14f, 0.1f, 0.09f, 1}, PAPER{0.95f, 0.92f, 0.83f, 0.94f};
        const glm::vec4 RED{0.72f, 0.2f, 0.16f, 1}, MUSTARD{0.93f, 0.7f, 0.18f, 1}, SHADE{0.08f, 0.06f, 0.06f, 0.6f};
        const glm::vec4 GREEN{0.35f, 0.8f, 0.35f, 1};

        std::string format(const char* fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
        std::string format(const char* fmt, ...) {
            char buffer[256];
            va_list args;
            va_start(args, fmt);
            SDL_vsnprintf(buffer, sizeof(buffer), fmt, args);
            va_end(args);
            return buffer;
        }

        struct Ui {
            renderer::Renderer* r;
            float w = 1280, h = 720, k = 1;   // k scales the interface with the window height

            explicit Ui(spaghetti::engine::Engine* e) : r(&e->renderer) {
                renderer::renderer_ui_size(r, &w, &h);
                k = std::max(0.6f, h / 720.0f);
            }
            void rect(float x, float y, float rw, float rh, glm::vec4 c) { renderer::renderer_ui_rect(r, x, y, rw, rh, c); }
            void text(float x, float y, float scale, glm::vec4 c, const std::string& s) {
                renderer::renderer_ui_text(r, x, y, scale * k, c, s.c_str());
            }
            float width(float scale, const std::string& s) { return renderer::renderer_ui_text_width(r, scale * k, s.c_str()); }
            void centred(float x, float y, float scale, glm::vec4 c, const std::string& s) { text(x - width(scale, s) / 2, y, scale, c, s); }
            // text with a dark backing, centred on x
            void label(float x, float y, float scale, glm::vec4 c, const std::string& s) {
                const float tw = width(scale, s);
                const int lines = 1 + int(std::count(s.begin(), s.end(), '\n'));
                rect(x - tw / 2 - 8 * k, y - 4 * k, tw + 16 * k, float(lines) * 37 * scale * k + 8 * k, SHADE);
                text(x - tw / 2, y, scale, c, s);
            }
            void world_label(glm::vec3 at, float scale, glm::vec4 c, const std::string& s) {
                float x, y;
                if (renderer::renderer_project(r, at, &x, &y) && x > -100 && x < w + 100 && y > -100 && y < h + 100)
                    if (x > 370 * k || y > 230 * k) label(x, y, scale, c, s);
            }
        };

        std::string wrap(const std::string& text, size_t width) {
            std::string out, line;
            size_t start = 0;
            while (start < text.size()) {
                size_t end = text.find(' ', start);
                if (end == std::string::npos) end = text.size();
                const std::string word = text.substr(start, end - start);
                if (!line.empty() && line.size() + 1 + word.size() > width) {
                    out += line + "\n";
                    line.clear();
                }
                line += (line.empty() ? "" : " ") + word;
                start = end + 1;
            }
            return out + line;
        }

        std::string clock_text(float seconds) {
            const int s = int(std::fabs(seconds));
            return format("%d:%02d", s / 60, s % 60);
        }

        // CON-02
        void order_slip(Ui& ui, const GameState& s) {
            const Contract& c = contracts()[s.contract.id];
            const float x = 14 * ui.k, y = 14 * ui.k, w = 340 * ui.k;
            int left[4] = {}, loose = 0;
            for (size_t i = 0; i < c.slots.size() && i < s.slots.size(); i++) {
                if (!s.slots[i].prop) left[int(c.slots[i].kind) - int(Kind::PanelWall)]++;
                else if (!s.slots[i].mortared) loose++;
            }
            std::string need;
            const char* names[4] = {"wall", "window", "door", "slab"};
            for (int i = 0; i < 4; i++)
                if (left[i]) need += format("%s%d %s%s", need.empty() ? "" : ", ", left[i], names[i], left[i] > 1 ? "s" : "");
            if (need.empty()) need = loose ? "nothing: mortar it!" : "nothing";
            const std::string telegram = wrap(c.order, 42);
            const int lines = 1 + int(std::count(telegram.begin(), telegram.end(), '\n'));
            const float body = y + 36 * ui.k;
            const float height = (36 + float(lines) * 19 + 90) * ui.k;
            ui.rect(x, y, w, height, PAPER);
            ui.rect(x, y, w, 30 * ui.k, RED);
            ui.text(x + 8 * ui.k, y + 5 * ui.k, 0.52f, WHITE, c.name);
            ui.text(x + 8 * ui.k, body, 0.46f, INK, telegram);
            float line = body + float(lines) * 19 * ui.k + 8 * ui.k;
            ui.text(x + 8 * ui.k, line, 0.52f, INK, "Still needed: " + need);
            line += 22 * ui.k;
            if (loose) ui.text(x + 8 * ui.k, line, 0.52f, RED, format("Loose panels to mortar: %d", loose));
            line += 22 * ui.k;
            if (c.deadline > 0) {
                const float remaining = c.deadline - s.contract.time;
                ui.text(x + 8 * ui.k, line, 0.52f, remaining < 0 ? RED : INK,
                        (remaining < 0 ? "LATE by " : "Time left ") + clock_text(remaining));
                const bool any = std::any_of(s.slots.begin(), s.slots.end(), [](const SlotState& slot) { return slot.prop != 0; });
                ui.text(x + 190 * ui.k, line, 0.52f, !any || s.contract.quality >= c.min_quality ? INK : RED,
                        any ? format("Quality %d%% / %d%%", int(s.contract.quality * 100), int(c.min_quality * 100))
                            : format("Quality - / %d%%", int(c.min_quality * 100)));
            } else {
                ui.text(x + 8 * ui.k, line, 0.52f, INK, "No deadline. Enjoy the holiday.");
            }
        }

        std::string drum_text(const Mixer& m) {
            if (m.state == MixerState::Loading)
                return format("drum: cement %d  sand %d  gravel %d  water %d", m.count[IngCement], m.count[IngSand], m.count[IngGravel], m.count[IngWater]);
            if (m.state == MixerState::Mixing) return format("mixing %d%%", int(m.progress * 100));
            return format("concrete: %d buckets, quality %d%%", m.buckets_left, int(m.quality * 100));
        }

        void station_signs(Ui& ui, const App& app, const GameState& s) {
            const auto near = [&](glm::vec3 p) { return glm::distance(p, app.camera) < 17.0f; };
            // PRD-02: the mixer sign
            if (near(yard::MIXER)) {
                const Mixer& m = s.mixer;
                std::string sign;
                if (m.state == MixerState::Loading)
                    sign = format("MIXER  (recipe 1 : 2 : 2 : 1)\ncement %d  sand %d  gravel %d  water %d",
                                  m.count[IngCement], m.count[IngSand], m.count[IngGravel], m.count[IngWater]);
                else if (m.state == MixerState::Mixing)
                    sign = format("MIXING  %d%%", int(m.progress * 100));
                else
                    sign = format("CONCRETE READY  quality %d%%\n%d bucket(s): bring empty buckets to the chute",
                                  int(m.quality * 100), m.buckets_left);
                ui.world_label(yard::MIXER + glm::vec3(0, 2.4f, 0), 0.5f, m.state == MixerState::Ready ? GREEN : WHITE, sign);
            }
            for (int i = 0; i < 2; i++) {
                if (!near(yard::MOLD[i])) continue;
                const Mold& m = s.molds[i];
                std::string sign = format("%s mold", kind_name(m.type));
                if (m.cure >= 1.0f) sign += "\nCURED: pull the lever";
                else if (m.buckets >= tune::BUCKETS_PER_PANEL) sign += format("\ncuring %d%%  (jump on it!)", int(m.cure * 100));
                else sign += format("\nrebar %s   concrete %d/%d", m.rebar ? "yes" : "NO", m.buckets, tune::BUCKETS_PER_PANEL);
                ui.world_label(yard::MOLD[i] + glm::vec3(0, 1.4f, 0), 0.45f, m.cure >= 1.0f ? GREEN : WHITE, sign);
            }
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                if (v.driver != NOBODY || !near(v.pos) || s.players[app.local].vehicle == i) continue;
                std::string sign = vehicle_name(i);
                if (VehicleKind(i) == VehicleKind::Truck && (v.mixer.state != MixerState::Loading || v.mixer.count[IngCement] || v.mixer.count[IngSand]))
                    sign += "\n" + drum_text(v.mixer);
                ui.world_label(v.pos + glm::vec3(0, 2.9f, 0), 0.42f, MUSTARD, sign);
            }
            const struct { glm::vec3 at; const char* name; } signs[] = {
                {yard::CEMENT, "CEMENT"}, {yard::SAND, "SAND"}, {yard::GRAVEL, "GRAVEL"}, {yard::REBAR, "REBAR"},
                {yard::TAP, "WATER"}, {yard::SCRAP, "SCRAP"}, {yard::CONSOLE, "CRANE"},
                {HEAPS[2].pos, "SAND"}, {HEAPS[3].pos, "GRAVEL"}};
            for (const auto& sg : signs)
                if (near(sg.at)) ui.world_label(sg.at + glm::vec3(0, 1.55f, 0), 0.42f, MUSTARD, sg.name);
        }

        std::string driver_prompt(const Vehicle& v, int k) {
            std::string p;
            switch (VehicleKind(k)) {
                case VehicleKind::Crane:
                    p = v.working ? "BOOM   A/D swing   W/S lower, raise   Shift+W/S extend   Space/Ctrl hook up, down\n" : "";
                    if (v.working || v.hoist.attached) p += v.hoist.attached ? "[LMB] release   [R] turn the load   " : "[LMB] hook what is below   ";
                    break;
                case VehicleKind::Truck:
                    p = drum_text(v.mixer) + "\n";
                    if (v.working) p += "CHUTE   A/D swing   hold Space to pour   ";
                    else if (v.mixer.state == MixerState::Loading && v.mixer.count[IngCement]) p += "[R] start the drum   ";
                    break;
                case VehicleKind::Digger:
                    if (v.working) p = "ARM   A/D swing   W/S reach   Space/Ctrl up, down\n" + (v.loads ? format("[LMB] dump the %s   ", kind_name(v.load)) : std::string("[LMB] dig in a sand or gravel heap   "));
                    break;
            }
            if (!v.working) p += "WASD drive   Space brake   ";
            const char* tools[] = {"boom", "chute", "arm"};
            return p + (v.working ? "[RMB] drive" : std::string("[RMB] use the ") + tools[k]) + "   [E] get out   [F5] tow home";
        }

        void obituary(Ui& ui, const Player& me) {
            const char* titles[] = {"", "FLATTENED BY HOUSING", "RUN OVER", "GRAVITY WAS ON TIME", "SWIMMING WAS NOT APPROVED", "NOW PART OF THE BUILDING"};
            const char* notes[] = {"", "THE PANEL IS UNDAMAGED STOP WELL DONE STOP", "THE VEHICLE HAD PRIORITY STOP IT ALWAYS HAS STOP",
                                   "LADDERS ARE EXPECTED NEXT YEAR STOP", "THE RIVER BELONGS TO THE STATE STOP", "PLEASE DO NOT IMPROVE THE RECIPE STOP"};
            const int c = std::min(int(me.cause), int(Death::Count) - 1);
            const float w = 560 * ui.k, h = 128 * ui.k, x = ui.w / 2 - w / 2, y = ui.h * 0.16f;
            ui.rect(x, y, w, h, PAPER);
            ui.rect(x, y, w, 40 * ui.k, INK);
            ui.centred(ui.w / 2, y + 6 * ui.k, 0.8f, WHITE, titles[c]);
            ui.centred(ui.w / 2, y + 54 * ui.k, 0.5f, INK, notes[c]);
            ui.centred(ui.w / 2, y + 90 * ui.k, 0.55f, RED, format("A replacement rat arrives in %d", int(std::ceil(me.dead))));
        }

        void results(Ui& ui, const GameState& s) {
            const Contract& c = contracts()[s.contract.id];
            const float w = 520 * ui.k, h = 250 * ui.k, x = ui.w / 2 - w / 2, y = ui.h * 0.18f;
            ui.rect(x, y, w, h, PAPER);
            ui.rect(x, y, w, 44 * ui.k, RED);
            ui.centred(ui.w / 2, y + 8 * ui.k, 0.8f, WHITE, "STATE INSPECTION");
            for (int i = 0; i < 3; i++) {
                const float cx = ui.w / 2 + float(i - 1) * 70 * ui.k;
                ui.rect(cx - 24 * ui.k, y + 62 * ui.k, 48 * ui.k, 48 * ui.k,
                        i < s.contract.stars ? MUSTARD : glm::vec4(0.7f, 0.67f, 0.6f, 1));
                ui.centred(cx, y + 76 * ui.k, 0.6f, INK, "onion");
            }
            ui.centred(ui.w / 2, y + 126 * ui.k, 0.7f, INK,
                       format("%d bulbles    quality %d%%    time %s", s.contract.pay, int(s.contract.quality * 100),
                              clock_text(s.contract.time).c_str()));
            const char* verdict = s.contract.stars == 3 ? "EXEMPLARY RATS STOP THE MINISTER WEEPS STOP ONIONS NOT INVOLVED STOP"
                                : s.contract.stars == 0 ? "BUILDING TECHNICALLY STANDING STOP DO NOT LEAN ON IT STOP"
                                                        : "ACCEPTABLE STOP FAMILY WILL MOVE IN MONDAY STOP BRING OWN DOORKNOB STOP";
            ui.text(x + 18 * ui.k, y + 165 * ui.k, 0.5f, INK, wrap(verdict, 56));
            ui.centred(ui.w / 2, y + h - 28 * ui.k, 0.45f, RED,
                       s.contract.deaths ? format("Funeral costs for %d rat%s deducted.  ", s.contract.deaths, s.contract.deaths > 1 ? "s" : "") + "Esc: next order" :
                       c.deadline > 0 ? "Esc: back to the menu for the next order" : "");
        }

        struct Menu {
            std::string rows[5];
            float x, y, w, row_h;
        };

        Menu layout_menu(Ui& ui, const App& app) {
            Menu m;
            const Contract& c = contracts()[size_t(app.options.contract)];
            const bool blink = (SDL_GetTicks() / 500) % 2 == 0;
            const auto caret = [&](int row) { return app.menu_row == row && blink ? "_" : ""; };
            m.rows[0] = format("Host:  < %s >", c.name);
            m.rows[1] = format("Join a yard at:  %s%s", app.options.address.c_str(), caret(1));
            m.rows[2] = format("Your name:  %s%s", app.options.name.c_str(), caret(2));
            m.rows[3] = "Quit";
            m.w = 620 * ui.k;
            m.x = ui.w / 2 - m.w / 2;
            m.y = ui.h * 0.42f;
            m.row_h = 48 * ui.k;
            return m;
        }
    }

    void draw_hud(App* app, engine::Engine* e, const GameState& s) {
        Ui ui(e);
        const Player& me = s.players[app->local];

        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            if (i == app->local || !s.players[i].active) continue;
            ui.world_label(s.players[i].pos + glm::vec3(0, 1.05f, 0), 0.42f, WHITE, s.players[i].name);
        }
        station_signs(ui, *app, s);
        order_slip(ui, s);
        if (s.contract.done) results(ui, s);

        // prompts
        std::string prompt;
        if (me.flags & PlayerCrane) {
            prompt = "WASD move   Space / Ctrl hook up and down   R turn the load\n";
            prompt += s.crane.hoist.attached ? "[LMB] release" : "[LMB] hook what is below";
            prompt += "   [E] leave the crane";
        } else if (me.vehicle < tune::VEHICLES) {
            prompt = driver_prompt(s.vehicles[me.vehicle], me.vehicle);
        } else if (me.dead > 0.0f) {
        } else {
            const Interaction it = find_interaction(s, app->local);
            if (it.act != Act::None) prompt = "[E] " + interaction_prompt(s, it);
            const Prop* held = find_prop(s, me.held);
            const Prop* near = held ? nullptr : find_prop(s, find_grab_target(s, app->local));
            if (held) {
                prompt += (prompt.empty() ? "" : "\n") + format("[LMB] put down   [RMB] throw   [R] turn the %s", kind_name(held->kind));
                if (is_panel(held->kind)) prompt += "\nheavy: alone you can only drag it by one side";
            } else if (near) {
                prompt += (prompt.empty() ? "" : "\n") + format("[LMB] grab the %s", kind_name(near->kind));
                if (near->kind == Kind::Bucket)
                    prompt += near->content == Content::Water ? " (water)" : near->content == Content::Concrete ? " (concrete)" : " (empty)";
                if (is_panel(near->kind)) prompt += format(" (quality %d%%)", int(near->quality * 100));
            }
        }
        if (!prompt.empty()) ui.label(ui.w / 2, ui.h - 110 * ui.k, 0.55f, WHITE, prompt);
        const bool watching = me.dead > 0.0f;
        if (!watching) {
            const float r = 3 * ui.k;
            ui.rect(ui.w / 2 - r, ui.h / 2 - r, 2 * r, 2 * r, {0, 0, 0, 0.45f});
            ui.rect(ui.w / 2 - r / 2, ui.h / 2 - r / 2, r, r, {1, 1, 1, 0.9f});
        } else {
            obituary(ui, me);
        }
        if (app->camera.y < tune::WATER_LEVEL && ground_height(app->camera.x, app->camera.z) < tune::WATER_LEVEL)
            ui.rect(0, 0, ui.w, ui.h, {0.1f, 0.35f, 0.5f, 0.5f});
        if (me.breath < 0.98f && !watching) {
            const float w = 240 * ui.k;
            ui.rect(ui.w / 2 - w / 2 - 3, ui.h * 0.62f - 3, w + 6, 16 * ui.k + 6, SHADE);
            ui.rect(ui.w / 2 - w / 2, ui.h * 0.62f, w * me.breath, 16 * ui.k, me.breath < 0.35f ? RED : glm::vec4(0.5f, 0.8f, 0.95f, 1));
            ui.centred(ui.w / 2, ui.h * 0.62f - 24 * ui.k, 0.45f, WHITE, "rats cannot swim");
        }
        if (me.knocked > 0) ui.label(ui.w / 2, ui.h * 0.4f, 0.8f, MUSTARD, "Flattened!");

        if (app->show_help) {
            const char* help = "1. Fill the mixer: 1 cement, 2 sand, 2 gravel, 1 water\n"
                               "2. Pull the lever, fill empty buckets at the chute\n"
                               "3. Mold: drop in rebar, then 2 buckets of concrete\n"
                               "4. Jump on it, open the steam, demold\n"
                               "5. Haul or crane it into a blue ghost\n"
                               "6. Mortar it with a trowel\n"
                               "Vehicles are parked in the north, the quarry is over the bridge.\n"
                               "Heavy things kill. F1 hides this   F5 respawn   Esc menu";
            const float w = ui.width(0.45f, "Vehicles are parked in the north, the quarry is over the bridge.") + 20 * ui.k;
            ui.rect(ui.w - w - 14 * ui.k, 14 * ui.k, w, 148 * ui.k, SHADE);
            ui.text(ui.w - w - 4 * ui.k, 20 * ui.k, 0.45f, WHITE, help);
        }
        if (app->mode == Mode::Hosting && !app->options.staged())
            ui.text(14 * ui.k, ui.h - 24 * ui.k, 0.42f, WHITE,
                    format("Hosting on UDP port %d: friends join with your IP address", app->options.port));
    }

    void menu_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        constexpr int ROWS = 4;
        if (input::action_pressed(in, ActUp)) app->menu_row = (app->menu_row + ROWS - 1) % ROWS;
        if (input::action_pressed(in, ActMenuDown)) app->menu_row = (app->menu_row + 1) % ROWS;

        const Menu m = layout_menu(ui, *app);
        const bool moved = in->mouse_x != app->last_mouse_x || in->mouse_y != app->last_mouse_y;
        app->last_mouse_x = in->mouse_x;
        app->last_mouse_y = in->mouse_y;
        int hover = -1;
        for (int i = 0; i < ROWS; i++)
            if (in->mouse_x >= m.x && in->mouse_x <= m.x + m.w && in->mouse_y >= m.y + float(i) * m.row_h
                && in->mouse_y < m.y + float(i + 1) * m.row_h) hover = i;
        if (moved && hover >= 0) app->menu_row = hover;

        const int count = int(contracts().size());
        if (app->menu_row == 0) {
            if (input::action_pressed(in, ActLeft)) app->options.contract = (app->options.contract + count - 1) % count;
            if (input::action_pressed(in, ActRight)) app->options.contract = (app->options.contract + 1) % count;
        }
        std::string* field = app->menu_row == 1 ? &app->options.address : app->menu_row == 2 ? &app->options.name : nullptr;
        if (field) {
            const size_t limit = app->menu_row == 1 ? 40 : 15;
            for (const char* c = in->text; *c; c++)
                if (*c >= 32 && *c < 127 && field->size() < limit) field->push_back(*c);
            for (int i = 0; i < in->backspaces && !field->empty(); i++) field->pop_back();
        }

        const bool click = in->mouse_clicked && hover >= 0;
        if (click && hover == 0 && in->mouse_x < m.x + 90 * ui.k) app->options.contract = (app->options.contract + 1) % count;
        else if (input::action_pressed(in, ActAccept) || click) {
            if (app->menu_row == 0) { start_hosting(app, e); return; }
            if (app->menu_row == 1) { start_joining(app, e); return; }
            if (app->menu_row == 3) { spaghetti::engine::engine_quit(e); return; }
        }

        ui.centred(ui.w / 2, ui.h * 0.08f + 4 * ui.k, 2.6f, INK, "SOVIET RATS");
        ui.centred(ui.w / 2 - 4 * ui.k, ui.h * 0.08f, 2.6f, RED, "SOVIET RATS");
        ui.label(ui.w / 2, ui.h * 0.24f, 0.65f, MUSTARD, "Housing for the Soviet Onion. 2 to 4 comrades.");
        const Menu now = layout_menu(ui, *app);
        ui.rect(now.x - 10 * ui.k, now.y - 10 * ui.k, now.w + 20 * ui.k, float(ROWS) * now.row_h + 20 * ui.k, PAPER);
        for (int i = 0; i < ROWS; i++) {
            const float y = now.y + float(i) * now.row_h;
            if (app->menu_row == i) ui.rect(now.x, y, now.w, now.row_h - 4 * ui.k, RED);
            ui.text(now.x + 16 * ui.k, y + 10 * ui.k, 0.65f, app->menu_row == i ? WHITE : INK, now.rows[i]);
        }
        const Contract& c = contracts()[size_t(app->options.contract)];
        ui.label(ui.w / 2, now.y + float(ROWS) * now.row_h + 30 * ui.k, 0.48f, WHITE, wrap(c.order, 60));
        ui.label(ui.w / 2, ui.h - 50 * ui.k, 0.45f, WHITE,
                 "Up/Down choose   Left/Right change contract   Enter confirm   type to edit address and name");
        if (!app->message.empty()) ui.label(ui.w / 2, ui.h * 0.33f, 0.6f, RED, app->message);
    }

    void pause_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        ui.rect(0, 0, ui.w, ui.h, SHADE);
        ui.centred(ui.w / 2, ui.h * 0.32f, 1.4f, WHITE, "TEA BREAK");
        ui.centred(ui.w / 2, ui.h * 0.32f + 64 * ui.k, 0.5f, MUSTARD,
                   app->mode == Mode::Hosting ? "(the others keep working)" : "(the work goes on without you)");
        const char* rows[2] = {"Back to work", "Leave the yard"};
        if (input::action_pressed(in, ActUp) || input::action_pressed(in, ActMenuDown)) app->menu_row ^= 1;
        const float w = 300 * ui.k, h = 46 * ui.k, x = ui.w / 2 - w / 2;
        int hover = -1;
        for (int i = 0; i < 2; i++) {
            const float y = ui.h * 0.5f + float(i) * (h + 8 * ui.k);
            if (in->mouse_x >= x && in->mouse_x <= x + w && in->mouse_y >= y && in->mouse_y < y + h) {
                hover = i;
                app->menu_row = i;
            }
            ui.rect(x, y, w, h, app->menu_row == i ? RED : PAPER);
            ui.centred(ui.w / 2, y + 10 * ui.k, 0.65f, app->menu_row == i ? WHITE : INK, rows[i]);
        }
        if (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover >= 0)) {
            if (app->menu_row == 0) {
                app->paused = false;
                SDL_SetWindowRelativeMouseMode(renderer::renderer_window(&e->renderer), true);
            } else {
                leave_session(app, e, "");
            }
        }
    }
}
