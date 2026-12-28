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
            const Contract& c = contract_of(s);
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
                return format("recipe 1 : 2 : 2 : 1\ncement %d  sand %d  gravel %d  water %d", m.count[IngCement], m.count[IngSand], m.count[IngGravel], m.count[IngWater]);
            if (m.state == MixerState::Mixing) return format("mixing %d%%", int(m.progress * 100));
            return format("concrete: %d buckets, quality %d%%", m.buckets_left, int(m.quality * 100));
        }

        void station_signs(Ui& ui, const App& app, const GameState& s) {
            const auto near = [&](glm::vec3 p) { return glm::distance(p, app.camera) < 17.0f; };
            for (int i = 0; i < tune::MOLDS; i++) {
                const Mold& m = s.molds[i];
                const Prop* body = find_prop(s, m.prop);
                if (!body || !near(body->pos)) continue;
                std::string sign = format("%s mold", kind_name(m.type));
                if (m.cure >= 1.0f) sign += "\nCURED: pull the lever";
                else if (m.buckets >= tune::BUCKETS_PER_PANEL) sign += format("\ncuring %d%%  (jump on it!)", int(m.cure * 100));
                else sign += format("\nrebar %s   concrete %d/%d", m.rebar ? "yes" : "NO", m.buckets, tune::BUCKETS_PER_PANEL);
                ui.world_label(body->pos + glm::vec3(0, 1.4f, 0), 0.45f, m.cure >= 1.0f ? GREEN : WHITE, sign);
            }
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                if (v.driver != NOBODY || !near(v.pos) || s.players[app.local].vehicle == i) continue;
                std::string sign = vehicle_name(i);
                if (VehicleKind(i) == VehicleKind::Truck)      // PRD-02
                    sign += "\n" + drum_text(v.mixer);
                ui.world_label(v.pos + glm::vec3(0, 2.9f, 0), 0.42f, MUSTARD, sign);
            }
            const Base& base = base_of(s);
            const struct { glm::vec3 at; const char* name; } signs[] = {
                {base.cement, "CEMENT"}, {base.rebar, "REBAR"}, {base.tap, "WATER"}, {base.scrap, "SCRAP"}};
            for (const Heap& h : base.heaps)
                if (near(h.pos)) ui.world_label(h.pos + glm::vec3(0, 1.55f, 0), 0.42f, MUSTARD, h.kind == Kind::Sand ? "SAND" : "GRAVEL");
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
                case VehicleKind::Cargo: p = "[LMB] horn   "; break;
                case VehicleKind::Digger:
                    if (v.working) p = "ARM   A/D swing   W/S reach   Space/Ctrl up, down\n" + (v.loads ? format("[LMB] dump the %s   ", kind_name(v.load)) : std::string("[LMB] dig in a sand or gravel heap   "));
                    break;
            }
            if (!v.working) p += "WASD drive   Space brake   ";
            const char* tools[] = {"boom", "chute", "arm"};
            if (VehicleKind(k) != VehicleKind::Cargo) p += (v.working ? "[RMB] drive" : std::string("[RMB] use the ") + tools[k]) + "   ";
            return p + "[L] beacon   [E] get out   [F5] tow home";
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
            ui.centred(ui.w / 2, y + h - 50 * ui.k, 0.45f, INK, format("Back to the bureau in %d", int(std::ceil(s.contract.home))));
            ui.centred(ui.w / 2, y + h - 28 * ui.k, 0.45f, RED,
                       s.contract.deaths ? format("Funeral costs for %d rat%s deducted.  ", s.contract.deaths, s.contract.deaths > 1 ? "s" : "") : std::string());
        }

        const glm::vec4 PHOSPHOR{0.45f, 1.0f, 0.55f, 1}, DIM{0.25f, 0.62f, 0.33f, 1}, TUBE{0.02f, 0.09f, 0.04f, 1};

        std::string star_text(uint8_t stars) { return stars == 0 ? "-" : format("%d/3", stars - 1); }

        std::string plan_text(const Contract& c) {
            int n[4] = {};
            for (const Slot& slot : c.slots) n[int(slot.kind) - int(Kind::PanelWall)]++;
            std::string out;
            const char* names[4] = {"wall", "window", "door", "slab"};
            for (int i = 0; i < 4; i++)
                if (n[i]) out += format("%s%d %s%s", out.empty() ? "" : ", ", n[i], names[i], n[i] > 1 ? "s" : "");
            return out;
        }

        // BUR-02: the picture on the tube, laid over the screen of the model. Scales with it.
        void computer(Ui& ui, const GameState& s) {
            float x0, y0, x1, y1;
            const glm::vec3 half(0.0f, SCREEN_H / 2, -SCREEN_W / 2);      // seen from +X, -Z is on the right
            if (!renderer::renderer_project(ui.r, BUREAU_SCREEN + glm::vec3(0, half.y, -half.z), &x0, &y0)) return;
            if (!renderer::renderer_project(ui.r, BUREAU_SCREEN + glm::vec3(0, -half.y, half.z), &x1, &y1)) return;
            const float w = x1 - x0, h = y1 - y0;
            if (w < 200.0f) return;                                         // still walking up to it
            const float u = h / 100.0f, t = h / 720.0f / ui.k * 1.3f;       // a hundredth of the height; text scale
            ui.rect(x0, y0, w, h, TUBE);
            const float left = x0 + 4 * u, right = x1 - 4 * u;
            ui.text(left, y0 + 3 * u, 0.62f * t, PHOSPHOR, "ONION-86   MINISTRY OF HOUSING");
            const std::string purse = format("%d bulbles", s.ledger.bulbles);
            ui.text(right - ui.width(0.55f * t, purse), y0 + 3.4f * u, 0.55f * t, DIM, purse);

            // CON-07: categories
            const Contract& c = contracts()[s.desk.contract];
            const char* tabs[] = {"1 SMALL", "2 MEDIUM", "3 GIANT", "HOLIDAY"};
            const float tab = (right - left) / 4;
            for (int i = 0; i < 4; i++) {
                const bool on = int(c.category) == i;
                if (on) ui.rect(left + tab * float(i), y0 + 11 * u, tab - u, 8 * u, PHOSPHOR);
                ui.centred(left + tab * (float(i) + 0.5f) - u / 2, y0 + 12.4f * u, 0.55f * t, on ? TUBE : DIM, tabs[i]);
            }
            ui.rect(left, y0 + 19 * u, right - left, 0.4f * u, PHOSPHOR);

            float y = y0 + 22 * u;
            for (int id : contracts_in(c.category)) {
                const Contract& k = contracts()[size_t(id)];
                const bool on = id == s.desk.contract;
                if (on) ui.rect(left, y - 0.8f * u, right - left, 7.4f * u, {0.1f, 0.34f, 0.16f, 1});
                ui.text(left + u, y, 0.52f * t, on ? PHOSPHOR : DIM, (on ? "> " : "  ") + std::string(k.name));
                const std::string best = star_text(s.ledger.stars[id]);
                ui.text(right - u - ui.width(0.52f * t, best), y, 0.52f * t, on ? PHOSPHOR : DIM, best);
                y += 7.8f * u;
            }

            ui.rect(left, y0 + 61 * u, right - left, 0.4f * u, DIM);
            float line_y = y0 + 63 * u;
            const auto fact = [&](const char* key, const std::string& value) {
                ui.text(left, line_y, 0.5f * t, DIM, key);
                ui.text(left + 16 * u, line_y, 0.5f * t, PHOSPHOR, value);
                line_y += 6 * u;
            };
            fact("Place", land_info(c.land).name);
            fact("Building", format("%d floor%s, %d panels: %s", c.storeys, c.storeys > 1 ? "s" : "", int(c.slots.size()), plan_text(c).c_str()));
            fact("Pay", c.deadline > 0 ? format("%d bulbles in %d minutes", c.base_pay, int(c.deadline / 60)) : std::string("none, but no deadline either"));
            fact("Supplied", format("%d molds, 1 truck of each kind, hope", c.molds));
            ui.rect(left, y0 + 90 * u, right - left, 0.4f * u, DIM);
            ui.text(left, y0 + 92 * u, 0.46f * t, DIM, "W/S contract   A/D category   [E] take the paper   [RMB] stand up");
            for (float line = 0; line < 100; line += 2.0f) ui.rect(x0, y0 + line * u, w, 0.5f * u, {0, 0, 0, 0.16f});     // scan lines
        }

        // BUR-03: the contract itself, on paper, to be signed.
        void contract_paper(Ui& ui, const GameState& s) {
            const Contract& c = contracts()[s.desk.contract];
            const float w = 560 * ui.k, h = 520 * ui.k, x = ui.w / 2 - w / 2, y = ui.h / 2 - h / 2, m = 28 * ui.k;
            ui.rect(x + 8 * ui.k, y + 10 * ui.k, w, h, {0, 0, 0, 0.45f});
            ui.rect(x, y, w, h, {0.95f, 0.92f, 0.83f, 1});
            ui.rect(x, y, w, 46 * ui.k, RED);
            ui.centred(ui.w / 2, y + 10 * ui.k, 0.72f, WHITE, "MINISTRY OF HOUSING OF THE SOVIET ONION");
            ui.centred(ui.w / 2, y + 60 * ui.k, 0.5f, INK, format("CONTRACT No. %d   -   category %s", int(s.desk.contract) + 1, category_name(c.category)));
            ui.centred(ui.w / 2, y + 86 * ui.k, 0.72f, RED, c.name);
            ui.text(x + m, y + 128 * ui.k, 0.52f, INK, wrap(c.order, 58));
            float line = y + 200 * ui.k;
            const auto row = [&](const char* key, const std::string& value) {
                ui.text(x + m, line, 0.52f, {0.45f, 0.38f, 0.32f, 1}, key);
                ui.text(x + m + 130 * ui.k, line, 0.52f, INK, value);
                line += 27 * ui.k;
            };
            row("Place", land_info(c.land).name);
            row("Building", format("%d floor%s", c.storeys, c.storeys > 1 ? "s" : ""));
            row("Panels", plan_text(c));
            row("Concrete", format("%d buckets", int(c.slots.size()) * tune::BUCKETS_PER_PANEL));
            row("Deadline", c.deadline > 0 ? clock_text(c.deadline) + " minutes" : std::string("none"));
            row("Quality", c.deadline > 0 ? format("at least %d%%", int(std::lround(c.min_quality * 100))) : std::string("as you like"));
            row("Pay", c.deadline > 0 ? format("%d bulbles", c.base_pay) : std::string("fresh air"));
            const float foot = y + h - 74 * ui.k;
            ui.rect(x + w - 240 * ui.k, foot + 24 * ui.k, 210 * ui.k, 2 * ui.k, INK);
            ui.text(x + w - 240 * ui.k, foot + 30 * ui.k, 0.42f, INK, "signed, the rats");
            if (s.desk.signing > 0.0f) {
                ui.text(x + w - 215 * ui.k, foot - 8 * ui.k, 0.75f, {0.15f, 0.25f, 0.6f, 1}, s.players[std::min<int>(s.desk.user, tune::MAX_PLAYERS - 1)].name);
                const float sw = 230 * ui.k, sx = x + m, sy = foot - 16 * ui.k;
                ui.rect(sx, sy, sw, 60 * ui.k, RED);
                ui.rect(sx + 4 * ui.k, sy + 4 * ui.k, sw - 8 * ui.k, 52 * ui.k, {0.95f, 0.92f, 0.83f, 1});
                ui.centred(sx + sw / 2, sy + 14 * ui.k, 0.9f, RED, "APPROVED");
            } else {
                ui.text(x + m, foot + 10 * ui.k, 0.6f, RED, "[E] sign    [RMB] put it back");
            }
        }

        struct Menu {
            std::vector<std::string> rows;
            float x, y, w, row_h;
        };

        Menu layout_menu(Ui& ui, const App& app) {
            Menu m;
            const bool blink = (SDL_GetTicks() / 500) % 2 == 0;
            const auto caret = [&](int row) { return app.menu_row == row && blink ? "_" : ""; };
            m.rows.push_back("Go to the bureau  (host)");
            m.rows.push_back(format("Join a yard at:  %s%s", app.options.address.c_str(), caret(1)));
            m.rows.push_back(format("Your name:  %s%s", app.options.name.c_str(), caret(2)));
            m.rows.push_back("Sound");
            m.rows.push_back("Quit");
            for (const Yard& y : app.finder.yards)       // NET-08
                m.rows.push_back(format("Join %s's yard nearby  (%d of %d rats%s)", y.host.c_str(), y.players, tune::MAX_PLAYERS,
                                        y.compatible ? "" : ", other version"));
            m.w = 620 * ui.k;
            m.x = ui.w / 2 - m.w / 2;
            m.y = ui.h * 0.42f;
            m.row_h = (m.rows.size() <= 5 ? 44 : 36) * ui.k;
            return m;
        }
    }

    namespace {
        // What a host has to tell friends (NET-11). internet is empty when nobody can come in that way.
        struct Invite {
            std::string internet, local, advice;
        };
        Invite invite(const App& app) {
            const uint16_t port = app.options.port;
            Invite v;
            if (app.own_host) v.local = net::to_text({app.own_host, port}, tune::NET_PORT);
            net::PortMapStatus s = net::portmap_status(&app.portmap);
            if (app.options.staged()) s = {net::PortMapState::Open, {0x0A7100CBu, port}};     // 203.0.113.10, an example address
            const std::string forward = format("Forward UDP port %d to %s in the router, or share a virtual LAN.", port,
                                               v.local.empty() ? "this computer" : net::to_text({app.own_host, 0}, 0).c_str());
            switch (s.state) {
                case net::PortMapState::Idle: v.advice = "The router was not asked. " + forward; break;
                case net::PortMapState::Searching: v.advice = "Asking the router to let friends in..."; break;
                case net::PortMapState::NoRouter: v.advice = "No router offered to open the port (UPnP may be off). " + forward; break;
                case net::PortMapState::Refused: v.advice = "The router refused to open the port. " + forward; break;
                case net::PortMapState::Open:
                    if (net::is_public(s.external.host)) {
                        v.internet = net::to_text(s.external, tune::NET_PORT);
                        v.advice = "The router lets friends in. Send them the internet address.";
                    } else if (s.external.host) {
                        v.advice = "Your provider shares one internet address among customers: friends cannot reach you directly. Share a virtual LAN.";
                    } else {
                        v.advice = format("The router opened UDP port %d but did not tell your internet address. Look it up and send it to friends.", s.external.port);
                    }
                    break;
            }
            return v;
        }
    }

    void draw_hud(App* app, engine::Engine* e, const GameState& s) {
        Ui ui(e);
        const Player& me = s.players[app->local];

        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            if (i == app->local || !s.players[i].active) continue;
            ui.world_label(s.players[i].pos + glm::vec3(0, 1.05f, 0), 0.42f, WHITE, s.players[i].name);
        }
        if (s.bureau) {
            if (s.desk.user == app->local) {
                computer(ui, s);
                if (s.desk.paper) contract_paper(ui, s);
                return;
            }
            if (s.desk.user != NOBODY)                 // everybody hears what is being decided
                ui.world_label(BUREAU_SCREEN + glm::vec3(0, 0.35f, 0), 0.45f, GREEN,
                               std::string(contracts()[s.desk.contract].name) + (s.desk.signing > 0.0f ? "\nSIGNED. Get your hats." : s.desk.paper ? "\nreading the contract" : ""));
            else
                ui.label(ui.w / 2, 20 * ui.k, 0.55f, WHITE, "Choose the next contract at the computer.");
        } else {
            station_signs(ui, *app, s);
            order_slip(ui, s);
        }
        if (s.contract.done) results(ui, s);

        // prompts
        std::string prompt;
        if (me.vehicle < tune::VEHICLES) {
            prompt = driver_prompt(s.vehicles[me.vehicle], me.vehicle);
        } else if (me.dead > 0.0f) {
        } else {
            const Interaction it = find_interaction(s, app->local);
            if (it.act != Act::None) prompt = "[E] " + interaction_prompt(s, it);
            const Prop* held = find_prop(s, me.held);
            const Prop* near = held ? nullptr : find_prop(s, find_grab_target(s, app->local));
            if (held) {
                prompt += (prompt.empty() ? "" : "\n") + format(held->kind == Kind::Mold ? "[LMB] let go: the casters brake   [R] turn the %s" : "[LMB] put down   [RMB] throw   [R] turn the %s", kind_name(held->kind));
                if (is_panel(held->kind)) prompt += "\nheavy: alone you can only drag it by one side";
            } else if (near) {
                prompt += (prompt.empty() ? "" : "\n") + format(near->kind == Kind::Mold ? "[LMB] push the %s" : "[LMB] grab the %s", kind_name(near->kind));
                if (near->kind == Kind::Bucket)
                    prompt += near->content == Content::Water ? " (water)" : near->content == Content::Concrete ? " (concrete)" : " (empty)";
                if (is_panel(near->kind)) prompt += format(" (quality %d%%)", int(near->quality * 100));
            }
        }
        if (!prompt.empty()) ui.label(ui.w / 2, ui.h - 110 * ui.k, 0.55f, WHITE, prompt);
        const bool watching = me.dead > 0.0f;
        if (!watching && me.vehicle == NOBODY) {
            const float r = 3 * ui.k;
            ui.rect(ui.w / 2 - r, ui.h / 2 - r, 2 * r, 2 * r, {0, 0, 0, 0.45f});
            ui.rect(ui.w / 2 - r / 2, ui.h / 2 - r / 2, r, r, {1, 1, 1, 0.9f});
        } else if (watching) {
            obituary(ui, me);
        }
        if (app->camera.y < tune::WATER_LEVEL && ground_height(land_of(s), app->camera.x, app->camera.z) < tune::WATER_LEVEL)
            ui.rect(0, 0, ui.w, ui.h, {0.1f, 0.35f, 0.5f, 0.5f});
        if (me.breath < 0.98f && !watching) {
            const float w = 240 * ui.k;
            ui.rect(ui.w / 2 - w / 2 - 3, ui.h * 0.62f - 3, w + 6, 16 * ui.k + 6, SHADE);
            ui.rect(ui.w / 2 - w / 2, ui.h * 0.62f, w * me.breath, 16 * ui.k, me.breath < 0.35f ? RED : glm::vec4(0.5f, 0.8f, 0.95f, 1));
            ui.centred(ui.w / 2, ui.h * 0.62f - 24 * ui.k, 0.45f, WHITE, "rats cannot swim");
        }
        if (me.knocked > 0) ui.label(ui.w / 2, ui.h * 0.4f, 0.8f, MUSTARD, "Flattened!");

        if (app->show_help && !s.bureau) {
            const char* help = "1. Cement truck, hopper at the back: 1 cement, 2 sand, 2 gravel, 1 water\n"
                               "2. Start the drum, then pour from the chute or fill buckets there\n"
                               "3. Mold: drop in rebar, then 2 buckets of concrete\n"
                               "4. Jump on it, open the steam, demold\n"
                               "5. Haul or crane it into a blue ghost. Molds roll, hang and ride along\n"
                               "6. Mortar it with a trowel\n"
                               "Loads that crash into the building knock parts out, mortar or not.\n"
                               "Heavy things kill. F1 hides this   F5 respawn   Esc menu";
            const float w = ui.width(0.45f, "1. Cement truck, hopper at the back: 1 cement, 2 sand, 2 gravel, 1 water") + 20 * ui.k;
            ui.rect(ui.w - w - 14 * ui.k, 14 * ui.k, w, 148 * ui.k, SHADE);
            ui.text(ui.w - w - 4 * ui.k, 20 * ui.k, 0.45f, WHITE, help);
        }
        if (app->mode == Mode::Hosting && !app->options.staged())
            ui.text(14 * ui.k, ui.h - 24 * ui.k, 0.42f, WHITE,
                    net::portmap_status(&app->portmap).state == net::PortMapState::Searching ? "Asking the router to let friends in..." : "Esc: how friends join");
    }

    namespace {
        void open_sound(App* app, input::Input* in) {
            app->sound_open = true;
            app->sound_row = 0;
            in->mouse_clicked = false;       // this click is used up, it must not hit what appears under it
        }
    }

    void menu_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        const int ROWS = 5 + int(app->finder.yards.size());
        app->menu_row = std::min(app->menu_row, ROWS - 1);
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

        std::string* field = app->menu_row == 1 ? &app->options.address : app->menu_row == 2 ? &app->options.name : nullptr;
        if (field) {
            const size_t limit = app->menu_row == 1 ? 40 : 15;
            for (const char* c = in->text; *c; c++)
                if (*c >= 32 && *c < 127 && field->size() < limit) field->push_back(*c);
            if (input::action_pressed(in, ActPaste) && (SDL_GetModState() & SDL_KMOD_CTRL)) {
                char* pasted = SDL_GetClipboardText();
                std::string text;
                for (const char* c = pasted; c && *c && text.size() < limit; c++)
                    if (*c > 32 && *c < 127) text += *c;
                SDL_free(pasted);
                if (!text.empty()) *field = text;
            }
            for (int i = 0; i < in->backspaces && !field->empty(); i++) field->pop_back();
        }

        const bool click = in->mouse_clicked && hover >= 0;
        if (input::action_pressed(in, ActAccept) || click) {
            if (app->menu_row == 0) { start_hosting(app, e); return; }
            if (app->menu_row == 1) { start_joining(app, e, app->options.address); return; }
            if (app->menu_row == 3) { open_sound(app, in); return; }
            if (app->menu_row == 4) { spaghetti::engine::engine_quit(e); return; }
            if (app->menu_row >= 5) {
                const net::Address at = app->finder.yards[size_t(app->menu_row - 5)].address;
                start_joining(app, e, net::to_text(at, app->options.port));
                return;
            }
        }

        ui.centred(ui.w / 2, ui.h * 0.08f + 4 * ui.k, 2.6f, INK, "SOVIET RATS");
        ui.centred(ui.w / 2 - 4 * ui.k, ui.h * 0.08f, 2.6f, RED, "SOVIET RATS");
        ui.label(ui.w / 2, ui.h * 0.24f, 0.65f, MUSTARD, "Housing for the Soviet Onion. 2 to 4 comrades.");
        const Menu now = layout_menu(ui, *app);
        ui.rect(now.x - 10 * ui.k, now.y - 10 * ui.k, now.w + 20 * ui.k, float(ROWS) * now.row_h + 20 * ui.k, PAPER);
        for (int i = 0; i < ROWS; i++) {
            const float y = now.y + float(i) * now.row_h;
            if (app->menu_row == i) ui.rect(now.x, y, now.w, now.row_h - 4 * ui.k, RED);
            ui.text(now.x + 16 * ui.k, y + (now.row_h - 26 * ui.k) / 2, 0.65f, app->menu_row == i ? WHITE : INK, now.rows[size_t(i)]);
        }
        ui.label(ui.w / 2, ui.h - 50 * ui.k, 0.45f, WHITE,
                 "Up/Down choose   Enter confirm   type or Ctrl+V to edit address and name");
        if (!app->message.empty()) ui.label(ui.w / 2, ui.h * 0.33f, 0.6f, RED, app->message);
    }

    void pause_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        ui.rect(0, 0, ui.w, ui.h, SHADE);
        ui.centred(ui.w / 2, ui.h * 0.32f, 1.4f, WHITE, "TEA BREAK");
        ui.centred(ui.w / 2, ui.h * 0.32f + 64 * ui.k, 0.5f, MUSTARD,
                   app->mode == Mode::Hosting ? "(the others keep working)" : "(the work goes on without you)");
        enum Choice { Back, Bureau, CopyInternet, CopyLocal, SoundScreen, Leave };
        std::vector<std::pair<Choice, std::string>> rows{{Back, "Back to work"}};
        Invite v;
        if (app->mode == Mode::Hosting) {
            v = invite(*app);
            if (!app->current.bureau) rows.push_back({Bureau, app->current.contract.done ? "Back to the bureau" : "Give up this contract: back to the bureau"});
            if (!v.internet.empty()) rows.push_back({CopyInternet, "Copy internet address:  " + v.internet});
            if (!v.local.empty()) rows.push_back({CopyLocal, "Copy same-network address:  " + v.local});
        }
        rows.push_back({SoundScreen, "Sound"});
        rows.push_back({Leave, "Leave the yard"});
        const int count = int(rows.size());
        if (input::action_pressed(in, ActUp)) app->menu_row = (app->menu_row + count - 1) % count;
        if (input::action_pressed(in, ActMenuDown)) app->menu_row = (app->menu_row + 1) % count;
        app->menu_row = std::min(app->menu_row, count - 1);
        const float w = 560 * ui.k, h = 46 * ui.k, x = ui.w / 2 - w / 2;
        int hover = -1;
        for (int i = 0; i < count; i++) {
            const float y = ui.h * 0.46f + float(i) * (h + 8 * ui.k);
            if (in->mouse_x >= x && in->mouse_x <= x + w && in->mouse_y >= y && in->mouse_y < y + h) {
                hover = i;
                app->menu_row = i;
            }
            ui.rect(x, y, w, h, app->menu_row == i ? RED : PAPER);
            ui.centred(ui.w / 2, y + 10 * ui.k, 0.65f, app->menu_row == i ? WHITE : INK, rows[size_t(i)].second);
        }
        const float below = ui.h * 0.46f + float(count) * (h + 8 * ui.k) + 14 * ui.k;
        if (!v.advice.empty()) ui.label(ui.w / 2, below, 0.5f, WHITE, wrap(v.advice, 70));
        if (!app->notice.empty()) ui.label(ui.w / 2, below + 70 * ui.k, 0.5f, GREEN, app->notice);
        if (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover >= 0)) {
            const Choice choice = rows[size_t(app->menu_row)].first;
            if (choice == CopyInternet || choice == CopyLocal) {
                app->notice = SDL_SetClipboardText((choice == CopyInternet ? v.internet : v.local).c_str())
                            ? "Copied. Friends paste it into \"Join a yard at\" with Ctrl+V." : "Could not copy it.";
            } else if (choice == SoundScreen) {
                open_sound(app, in);
            } else if (choice == Back || choice == Bureau) {
                if (choice == Bureau) sim_load(app->sim.get(), BUREAU);
                app->paused = false;
                SDL_SetWindowRelativeMouseMode(renderer::renderer_window(&e->renderer), true);
            } else {
                leave_session(app, e, "");
            }
        }
    }

    void sound_update(App* app, engine::Engine* e) {   // UI-01
        Ui ui(e);
        input::Input* in = &e->input;
        const struct { const char* name; const char* what; } rows[VolCount] = {
            {"Everything", ""}, {"Engines", "motors, tyres, tracks, brakes"}, {"Machines", "drum, hydraulics, steam, digging"},
            {"Signals", "horn, reversing beep, bell, fanfare"}, {"Rats and things", "jumps, thuds, pouring, squeaks"},
            {"Surroundings", "wind and birds"}};
        constexpr int BACK = VolCount, ROWS = VolCount + 1;
        const float w = 760 * ui.k, h = 56 * ui.k, x = ui.w / 2 - w / 2, top = ui.h * 0.22f;
        const float bar_x = x + 400 * ui.k, bar_w = 260 * ui.k;
        int* const volume = app->options.volume;

        if (input::action_pressed(in, ActUp)) app->sound_row = (app->sound_row + ROWS - 1) % ROWS;
        if (input::action_pressed(in, ActMenuDown)) app->sound_row = (app->sound_row + 1) % ROWS;
        const bool moved = in->mouse_x != app->last_mouse_x || in->mouse_y != app->last_mouse_y;
        app->last_mouse_x = in->mouse_x;
        app->last_mouse_y = in->mouse_y;
        const int under = int(std::floor((in->mouse_y - top) / h));
        const int hover = in->mouse_x >= x && in->mouse_x <= x + w && under >= 0 && under < ROWS ? under : -1;
        if ((moved || in->mouse_clicked) && hover >= 0 && app->sound_drag < 0) app->sound_row = hover;

        // keys and gamepad: one step at a time
        if (app->sound_row < BACK) {
            const int step = int(input::action_pressed(in, ActRight)) - int(input::action_pressed(in, ActLeft));
            const int wanted = std::clamp(volume[app->sound_row] + step, 0, 10);
            if (wanted != volume[app->sound_row]) {
                volume[app->sound_row] = wanted;
                preview_volume(app, Volume(app->sound_row));
            }
        }
        // mouse: click into the bar, or hold and drag; the example plays when it is let go
        if (in->mouse_clicked && hover >= 0 && hover < BACK && in->mouse_x >= bar_x - 16 * ui.k && in->mouse_x <= bar_x + bar_w + 16 * ui.k)
            app->sound_drag = hover;
        if (app->sound_drag >= 0) {
            volume[app->sound_drag] = std::clamp(int(std::lround((in->mouse_x - bar_x) / bar_w * 10.0f)), 0, 10);
            if (!(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) {
                preview_volume(app, Volume(app->sound_drag));
                app->sound_drag = -1;
            }
        }

        ui.rect(0, 0, ui.w, ui.h, SHADE);
        ui.centred(ui.w / 2, ui.h * 0.09f, 1.4f, WHITE, "SOUND");
        ui.rect(x - 10 * ui.k, top - 10 * ui.k, w + 20 * ui.k, float(ROWS) * h + 16 * ui.k, PAPER);
        for (int i = 0; i < ROWS; i++) {
            const float y = top + float(i) * h;
            const bool chosen = app->sound_row == i;
            if (chosen) ui.rect(x, y, w, h - 4 * ui.k, RED);
            const glm::vec4 ink = chosen ? WHITE : INK;
            if (i == BACK) { ui.text(x + 16 * ui.k, y + 13 * ui.k, 0.65f, ink, "Back"); break; }
            ui.text(x + 16 * ui.k, y + (rows[i].what[0] ? 5 : 13) * ui.k, 0.65f, ink, rows[i].name);
            ui.text(x + 16 * ui.k, y + 31 * ui.k, 0.42f, ink, rows[i].what);
            for (int k = 0; k < 10; k++)
                ui.rect(bar_x + float(k) * bar_w / 10, y + 14 * ui.k, bar_w / 10 - 4 * ui.k, 24 * ui.k,
                        k < volume[i] ? MUSTARD : glm::vec4(0.0f, 0.0f, 0.0f, 0.22f));
            ui.text(bar_x + bar_w + 16 * ui.k, y + 13 * ui.k, 0.6f, ink, volume[i] ? format("%d%%", volume[i] * 10) : "off");
        }
        ui.label(ui.w / 2, ui.h - 60 * ui.k, 0.45f, WHITE, "Up/Down choose   Left/Right change   or drag with the mouse   Esc back");
        if (app->sound_row == BACK && (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover == BACK))) close_sound(app);
    }
}
