// Screen-space interface: order slip, prompts, station signs, menu and pause screen. The building blocks are in ui.cpp.
#include <algorithm>
#include <numeric>
#include <cmath>
#include <ctime>
#include <string>

#include "app.hpp"
#include "lang.hpp"
#include "ui.hpp"

namespace rats::client {
    namespace {
        std::string format(const char* fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
        std::string format(const char* fmt, ...) {
            char buffer[1024];
            va_list args;
            va_start(args, fmt);
            SDL_vsnprintf(buffer, sizeof(buffer), fmt, args);
            va_end(args);
            return buffer;
        }

        std::string clock_text(float seconds) {
            const int s = int(std::fabs(seconds));
            return s < 3600 ? format("%d:%02d", s / 60, s % 60) : format("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        }

        // A deadline: nobody wants to read 1254 minutes.
        std::string deadline_text(const Contract& c) {
            const int minutes = int(c.deadline / 60);
            return minutes < 120 ? trn(minutes, "%d minute", "%d minutes") : format(tr("%d h %d min"), minutes / 60, minutes % 60);
        }

        std::string floors_text(const Contract& c) {
            return trn(c.storeys, "%d floor", "%d floors") + (arm_needed(c) > tune::BOOM_MAX ? std::string(" (") + tr("an ordinary crane does not reach the top") + ")" : "");
        }

        // "2 walls, 1 door", counted by kind of panel
        std::string parts_text(const int (&n)[PART_KINDS]) {
            const std::string parts[PART_KINDS] = {trn(n[0], "%d wall", "%d walls"), trn(n[1], "%d window", "%d windows"),
                                          trn(n[2], "%d door", "%d doors"), trn(n[3], "%d slab", "%d slabs"),
                                                   trn(n[4], "%d flight of stairs", "%d flights of stairs"), trn(n[5], "%d stairwell", "%d stairwells")};
            std::string out;
            for (int i = 0; i < PART_KINDS; i++)
                if (n[i]) out += (out.empty() ? "" : ", ") + parts[i];
            return out;
        }

        // CON-09: generated contracts have a number behind the name and a last word in the telegram.
        std::string title_of(const Contract& c) { return c.number ? format(tr("%s No. %d"), tr(c.name), c.number) : std::string(tr(c.name)); }
        std::string telegram_of(const Contract& c) { return c.closing[0] ? std::string(tr(c.order)) + " " + tr(c.closing) : std::string(tr(c.order)); }

        // The land, and how far the site is from the yard the rats start in (WLD-10).
        std::string place_of(const Contract& c) {
            const std::string land = tr(land_info(c.land).name);
            if (!c.world) return land;
            const glm::vec3 home = c.world->yards.front().middle;
            return land + ", " + (c.world->away ? format(tr("site %d m from the yard"), int(std::lround(glm::length(glm::vec2(c.site.x - home.x, c.site.z - home.z)) / 10.0f)) * 10) : std::string(tr("site in the yard")));
        }

        std::string finished_text(const Ledger& book) {
            int finished = 0;
            for (uint8_t stars : book.stars) finished += stars > 0;
            const std::string all = format(tr("%d of %d finished"), finished, int(contracts().size()));
            return book.orders ? all + ", " + trn(book.orders, "%d special order", "%d special orders") : all;
        }

        // A small drawing of a panel, as seen from the front (slabs: from above, at an angle).
        void panel_icon(Ui& ui, Kind kind, float x, float y, float size, glm::vec4 c) {
            const float edge = 1.8f * ui.k;
            if (is_slab(kind)) {
                const auto lozenge = [&](float grow, float drop, glm::vec4 fill) {
                    ui.poly({{x, y - size * 0.3f - grow + drop}, {x + size * 0.56f + 1.5f * grow, y + drop}, {x, y + size * 0.3f + grow + drop}, {x - size * 0.56f - 1.5f * grow, y + drop}}, fill);
                };
                lozenge(edge, size * 0.14f, INK);
                lozenge(edge, 0, INK);
                lozenge(0, 0, c);
                if (kind == Kind::PanelWell) {                          // the hole
                    const float hx = x - size * 0.06f, hy = y - size * 0.05f;
                    ui.poly({{hx, hy - size * 0.17f}, {hx + size * 0.3f, hy}, {hx, hy + size * 0.17f}, {hx - size * 0.3f, hy}}, INK);
                }
                return;
            }
            if (kind == Kind::PanelStairs) {                            // three steps, from the side
                const float s = size / 3, low = y + size / 2, left = x - size / 2;
                for (int i = 0; i < 3; i++) ui.box(left + s * float(i) - edge, low - s * float(i + 1) - edge, s + 2 * edge, s * float(i + 1) + 2 * edge, 2 * ui.k, INK);
                for (int i = 0; i < 3; i++) ui.rect(left + s * float(i), low - s * float(i + 1), s + 0.5f * ui.k, s * float(i + 1), c);
                return;
            }
            const float half = size / 2;
            ui.box(x - half - edge, y - half - edge, size + 2 * edge, size + 2 * edge, 3 * ui.k, INK);
            ui.box(x - half, y - half, size, size, 1.5f * ui.k, c);
            if (kind == Kind::PanelWindow) {
                ui.rect(x - size * 0.26f, y - size * 0.28f, size * 0.52f, size * 0.44f, INK);
                ui.rect(x - size * 0.19f, y - size * 0.21f, size * 0.16f, size * 0.3f, {0.6f, 0.82f, 0.9f, 1});
                ui.rect(x + size * 0.03f, y - size * 0.21f, size * 0.16f, size * 0.3f, {0.6f, 0.82f, 0.9f, 1});
            } else if (kind == Kind::PanelDoor) {
                ui.rect(x - size * 0.2f, y - size * 0.24f, size * 0.4f, size * 0.74f, INK);
                ui.rect(x - size * 0.13f, y - size * 0.17f, size * 0.26f, size * 0.67f, {0.62f, 0.38f, 0.2f, 1});
            } else {
                ui.rect(x - half, y - ui.k * 0.7f, size, 1.4f * ui.k, faded(INK, 0.35f));
            }
        }

        // CON-02
        void order_slip(Ui& ui, const GameState& s) {
            const Contract& c = contract_of(s);
            const float k = ui.k, x = 18 * k, y = 18 * k, w = 340 * k, m = 14 * k;
            int left[PART_KINDS] = {}, all[PART_KINDS] = {}, loose = 0, missing = 0, kinds = 0;
            for (size_t i = 0; i < c.slots.size() && i < s.slots.size(); i++) {
                const int kind = part_index(c.slots[i].kind);
                all[kind]++;
                if (!s.slots[i].prop) { left[kind]++; missing++; }
                else if (!s.slots[i].mortared) loose++;
            }
            for (int n : all) kinds += n > 0;
            const std::string telegram = ui.wrap(telegram_of(c), 0.44f, w - 2 * m);
            const float lines = 1.0f + float(std::count(telegram.begin(), telegram.end(), '\n'));
            const int across = kinds > 4 ? (kinds + 1) / 2 : std::max(kinds, 1);          // two rows if there are stairs as well
            const float first = y + (44 + lines * 14.1f + 12) * k, chips = first + (kinds > across ? 52 * k : 0.0f);
            const int lamps = int(c.lamps.size()), lit = lamps_lit(s);
            const bool note = loose || !missing;
            const float bulbs = chips + (note ? 82 : 62) * k, below = chips + ((note ? 80 : 58) + (lamps ? 20 : 0)) * k, height = below + 44 * k - y;
            ui.busy = {x + w + 10 * k, y + height};

            ui.card(x, y, w, height);
            ui.box(x, y, w, 34 * k, 7 * k, RED);
            ui.rect(x, y + 20 * k, w, 14 * k, RED);
            ui.rect(x, y + 34 * k, w, 2 * k, INK);
            ui.onion(x + 20 * k, y + 18 * k, 10 * k, MUSTARD, INK);
            ui.at(x + 40 * k, y + 17 * k, w - 52 * k, 0.56f, CREAM, title_of(c), Face::Poster);
            ui.text(x + m, y + 44 * k, 0.44f, FADED, telegram);

            // what is up and what is planned, one chip for every kind of panel
            const float chip = (w - 2 * m - float(across - 1) * 6 * k) / float(across);
            float cx = x + m, cy = first;
            for (int i = 0, n = 0; i < PART_KINDS; i++) {
                if (!all[i]) continue;
                if (n++ == across) { cx = x + m; cy = chips; }
                const bool ready = left[i] == 0;
                ui.box(cx, cy, chip, 46 * k, 5 * k, ready ? faded(GREEN, 0.28f) : faded(INK, 0.08f));
                const float middle = cx + chip / 2;
                panel_icon(ui, part_kind(i), middle - 17 * k, cy + 23 * k, 24 * k, ready ? glm::vec4(0.66f, 0.8f, 0.58f, 1) : glm::vec4(0.76f, 0.73f, 0.67f, 1));
                if (ready) ui.tick(middle + 18 * k, cy + 23 * k, 18 * k, GREEN);
                else ui.at(middle + 2 * k, cy + 23 * k, chip / 2 - 5 * k, 0.55f, INK, format("%d/%d", all[i] - left[i], all[i]), Face::Poster);
                cx += chip + 6 * k;
            }
            if (loose) ui.at(x + m, chips + 62 * k, w - 2 * m, 0.5f, RED, format(tr("Loose panels to mortar: %d"), loose), Face::Poster);
            else if (note && lit == lamps) ui.at(x + m, chips + 62 * k, w - 2 * m, 0.5f, GREEN, format(tr("Still needed: %s"), tr("nothing")), Face::Poster);
            else if (note) ui.at(x + m, chips + 62 * k, w - 2 * m, 0.5f, RED, format(tr("Still needed: %s"), tr("light")), Face::Poster);
            if (lamps) ui.at(x + m, bulbs, w - 2 * m, 0.5f, lit == lamps ? GREEN : INK, format(tr("Lamps lit: %d/%d"), lit, lamps), Face::Poster);

            if (c.deadline > 0) {
                const float remaining = c.deadline - s.contract.time, half = (w - 2 * m - 16 * k) / 2, right = x + m + half + 16 * k;
                const bool late = remaining < 0, soon = remaining < 0.2f * c.deadline;
                ui.at(x + m, below + 6 * k, half, 0.46f, soon ? RED : INK, format(late ? tr("LATE by %s") : tr("Time left %s"), clock_text(remaining).c_str()));
                ui.bar(x + m, below + 20 * k, half, 9 * k, late ? 1.0f : remaining / c.deadline, soon ? RED : MUSTARD);
                const bool any = std::any_of(s.slots.begin(), s.slots.end(), [](const SlotState& slot) { return slot.prop != 0; });
                const bool good = !any || s.contract.quality >= c.min_quality;
                ui.at(right, below + 6 * k, half, 0.46f, good ? INK : RED,
                      any ? format(tr("Quality %d%% / %d%%"), int(s.contract.quality * 100), int(c.min_quality * 100))
                          : format(tr("Quality - / %d%%"), int(c.min_quality * 100)));
                ui.bar(right, below + 20 * k, half, 9 * k, any ? s.contract.quality : 0.0f, good ? GREEN : RED, c.min_quality);
            } else {
                ui.at(x + m, below + 14 * k, w - 2 * m, 0.5f, INK, tr("No deadline. Enjoy the holiday."));
            }
        }

        std::string drum_text(const Mixer& m) {
            if (m.state == MixerState::Loading)
                return format(tr("recipe 1 : 2 : 2 : 1\ncement %d  sand %d  gravel %d  water %d"), m.count[IngCement], m.count[IngSand], m.count[IngGravel], m.count[IngWater]);
            if (m.state == MixerState::Mixing) return format(tr("mixing %d%%"), int(m.progress * 100));
            return format(tr("concrete: %s, quality %d%%"), trn(m.buckets_left, "%d bucket", "%d buckets").c_str(), int(m.quality * 100));
        }

        const char* title_of(const Vehicle& v) {
            const int m = machine_of(v.kind, v.model);
            return m >= 0 ? machines()[size_t(m)].name : vehicle_name(v.kind);
        }

        void station_signs(Ui& ui, const App& app, const GameState& s) {
            const auto near = [&](glm::vec3 p) { return glm::distance(p, app.camera) < 17.0f; };
            for (int i = 0; i < tune::MOLDS; i++) {
                const Mold& m = s.molds[i];
                const Prop* body = find_prop(s, m.prop);
                if (!body || !near(body->pos)) continue;
                std::string sign = format(tr("%s mold"), tr(kind_name(m.type)));
                if (m.cure >= 1.0f) sign += std::string("\n") + tr("CURED: pull the lever");
                else if (m.buckets >= buckets_for(m)) sign += "\n" + format(tr("curing %d%%  (jump on it!)"), int(m.cure * 100));
                else sign += "\n" + format(m.rebar ? tr("rebar yes   concrete %d/%d") : tr("rebar NO   concrete %d/%d"), m.buckets, buckets_for(m));
                ui.world_label(body->pos + glm::vec3(0, 1.4f, 0), 0.45f, m.cure >= 1.0f ? LIME : WHITE, sign,
                               m.buckets >= buckets_for(m) ? m.cure : -1.0f);
            }
            if (const Prop* tub = find_prop(s, s.tub.prop); tub && near(tub->pos)) {      // ASM-11
                const Tub& t = s.tub;
                std::string sign = std::string(tr("mortar tub")) + "\n" + trn(t.dollops, "%d dollop", "%d dollops");
                const bool ready = t.cement == tune::TUB_CEMENT && t.sand == tune::TUB_SAND && t.water == tune::TUB_WATER;
                if (ready) sign += "\n" + format(tr("swirl a trowel in it: %d%%"), int(t.stirred * 100));
                else if (t.dollops <= tune::TUB_LOW)
                    sign += "\n" + format(tr("new batch: cement %d/%d  sand %d/%d  water %d/%d"), t.cement, tune::TUB_CEMENT, t.sand, tune::TUB_SAND, t.water, tune::TUB_WATER);
                ui.world_label(tub->pos + glm::vec3(0, 0.75f, 0), 0.42f, t.dollops ? WHITE : MUSTARD, sign, ready ? t.stirred : -1.0f);
            }
            if (const Prop* small = find_prop(s, s.mixer.prop); small && near(small->pos)) {   // PRD-02, PRD-17
                const Mixer& m = s.mixer.drum;
                ui.world_label(small->pos + glm::vec3(0, 1.75f, 0), 0.42f, m.state == MixerState::Ready ? LIME : WHITE, std::string(tr("small mixer")) + "\n" + drum_text(m),
                               m.state == MixerState::Mixing ? m.progress : -1.0f);
            }
            if (const Contract& c = contract_of(s); !c.lamps.empty()) {                    // ELE
                const PowerPlace place = power_place(c);
                if (near(place.post))
                    ui.world_label(place.post + glm::vec3(0, 2.15f, 0), 0.45f, s.power.on ? LIME : WHITE,
                                   std::string(s.power.on ? tr("main switch: ON") : tr("main switch: OFF")) + "\n" + format(tr("Lamps lit: %d/%d"), lamps_lit(s), int(c.lamps.size())));
                for (const Cable& cable : s.power.cables) {
                    const Prop* plug = cable.to == LOOSE ? find_prop(s, cable.plug) : nullptr;
                    if (plug && near(plug->pos) && live(s, cable)) ui.world_label(plug->pos + glm::vec3(0, 0.35f, 0), 0.42f, MUSTARD, tr("LIVE: do not touch"));
                }
            }
            for (int i = 0; i < tune::VEHICLES; i++) {
                const Vehicle& v = s.vehicles[i];
                if (!v.model || v.driver != NOBODY || !near(v.pos) || s.players[app.local].vehicle == i) continue;
                std::string sign = tr(title_of(v));
                if (v.kind == VehicleKind::Truck)      // PRD-02
                    sign += "\n" + drum_text(v.mixer);
                ui.world_label(v.pos + glm::vec3(0, 2.9f, 0), 0.42f, MUSTARD, sign);
            }
            const World& world = world_of(s);
            const Player& me = s.players[app.local];
            const auto point_out = [&](glm::vec3 at, const char* name) {       // WLD-10: where to go, from afar
                const float d = glm::length(glm::vec2(at.x - me.pos.x, at.z - me.pos.z));
                if (world.away && d > 30.0f) ui.world_label(at + glm::vec3(0, 7.0f, 0), 0.5f, MUSTARD, std::string(name) + "\n" + format(tr("%d m"), int(std::lround(d))));
            };
            if (!s.contract.done) {
                point_out(world.site, tr("BUILDING SITE"));
                if (std::max(std::fabs(me.pos.x - world.site.x), std::fabs(me.pos.z - world.site.z)) < tune::YARD_HALF) point_out(world.base.spawn, tr("PARKING LOT"));
            }
            const Base& base = base_of(s);
            const struct { glm::vec3 at; const char* name; } signs[] = {
                {base.cement, tr("CEMENT")}, {base.rebar, tr("REBAR")}, {base.tap, tr("WATER")}, {base.scrap, tr("SCRAP")}};
            for (const Heap& h : base.heaps)
                if (near(h.pos)) ui.world_label(h.pos + glm::vec3(0, 1.55f, 0), 0.42f, MUSTARD, h.kind == Kind::Sand ? tr("SAND") : tr("GRAVEL"));
            for (const auto& sg : signs)
                if (near(sg.at)) ui.world_label(sg.at + glm::vec3(0, 1.55f, 0), 0.42f, MUSTARD, sg.name);
        }

        std::string driver_prompt(const Vehicle& v) {
            std::string first, p;
            const auto add = [&](const std::string& key) { p += (p.empty() ? "" : "   ") + key; };
            switch (v.kind) {
                case VehicleKind::Crane:
                case VehicleKind::Titan:
                    if (v.working) first = tr("BOOM   A/D swing   W/S lower, raise   Shift+W/S extend   Space/Ctrl hook up, down");
                    if (v.hoist.attached) { add(tr("[LMB] release")); add(tr("[R] turn the load")); }
                    else if (v.working) add(tr("[LMB] hook what is below"));
                    break;
                case VehicleKind::Truck:
                    first = drum_text(v.mixer);
                    if (v.working) add(tr("CHUTE   A/D swing   hold Space to pour"));
                    else if (v.mixer.state == MixerState::Loading && v.mixer.count[IngCement]) add(tr("[R] start the drum"));
                    break;
                case VehicleKind::Cargo: break;
                case VehicleKind::Digger:
                    if (!v.working) break;
                    first = tr("ARM   A/D swing   W/S reach   Space/Ctrl up, down");
                    add(v.loads ? format(tr("[LMB] dump the %s"), tr(kind_name(v.load))) : tr("[LMB] dig in a sand or gravel heap"));
                    break;
            }
            if (!v.working) add(tr("WASD drive   Space brake"));
            const char* tool = is_crane(v.kind) ? tr("[RMB] use the boom") : v.kind == VehicleKind::Truck ? tr("[RMB] use the chute") : tr("[RMB] use the arm");
            if (v.kind != VehicleKind::Cargo) add(v.working ? tr("[RMB] drive") : tool);
            add(tr("[H] horn   [L] beacon   [E] get out   [F5] tow home"));
            return first.empty() ? p : first + "\n" + p;
        }

        // What Use would do right now.
        std::string interaction_text(const GameState& s, const Interaction& i) {
            const auto mold = [&] { return tr(kind_name(s.molds[i.index].type)); };
            switch (i.act) {
                case Act::TakeCement: return tr("take a cement sack");
                case Act::TakeSand: return tr("shovel some sand");
                case Act::TakeGravel: return tr("scoop some gravel");
                case Act::TakeRebar: return tr("take rebar");
                case Act::FillWater: return tr("fill the bucket with water");
                case Act::StartMixer: return tr("start the drum");
                case Act::FillConcrete: return tr("fill the bucket with concrete");
                case Act::MoldType: return format(tr("change mold (now: %s)"), mold());
                case Act::Demold: return format(tr("demold the %s"), mold());
                case Act::Steam: return tr("hold to open the steam valve");
                case Act::Scoop: return tr("scoop up mortar");
                case Act::TakeLamp: return tr("take a lamp");
                case Act::TakeCable: return i.index == MAINS ? tr("take a cable end from the drum") : tr("run a cable from this lamp");
                case Act::PlugIn: return i.index == MAINS ? tr("connect the cable to the mains") : tr("plug the cable in");
                case Act::Drill: return tr("hold to drill a cable canal");
                case Act::Feed: return tr("lead the cable through the canal");
                case Act::WindUp: return tr("wind the cable up again");
                case Act::MainSwitch: return s.power.on ? tr("switch the power OFF") : tr("switch the power ON");
                case Act::Cigarette: return format(tr("smoke a %s"), brand_name(Brand(i.index)));
                case Act::Computer: return tr("sit down at the computer");
                case Act::LockedDoor: return tr("try the door");
                case Act::Drive: return format(tr("drive the %s"), tr(title_of(s.vehicles[i.index])));
                default: return "";
            }
        }

        // The middle of a wide card: that of the window, or further right if the order slip is in the way.
        float beside_slip(const Ui& ui, float card) { return std::max(ui.w / 2, ui.busy.x + 12 * ui.k + card / 2); }

        void obituary(Ui& ui, const Player& me) {
            const char* titles[] = {"", tr("FLATTENED BY HOUSING"), tr("RUN OVER"), tr("GRAVITY WAS ON TIME"), tr("SWIMMING WAS NOT APPROVED"), tr("NOW PART OF THE BUILDING")};
            const char* notes[] = {"", tr("THE PANEL IS UNDAMAGED STOP WELL DONE STOP"), tr("THE VEHICLE HAD PRIORITY STOP IT ALWAYS HAS STOP"),
                                   tr("LADDERS ARE EXPECTED NEXT YEAR STOP"), tr("THE RIVER BELONGS TO THE STATE STOP"), tr("PLEASE DO NOT IMPROVE THE RECIPE STOP")};
            const int c = std::min(int(me.cause), int(Death::Count) - 1);
            const float k = ui.k, w = 580 * k, h = 142 * k, mid = beside_slip(ui, w), x = mid - w / 2, y = ui.h * 0.16f;
            ui.card(x, y, w, h);
            ui.rect(x + 9 * k, y + 9 * k, w - 18 * k, 1.5f * k, INK);              // a mourning border
            ui.rect(x + 9 * k, y + h - 10.5f * k, w - 18 * k, 1.5f * k, INK);
            ui.ribbon(mid, y - 14 * k, 470 * k, 46 * k, INK, CREAM, 0.85f, titles[c]);
            ui.at(mid, y + 62 * k, w - 48 * k, 0.52f, INK, notes[c], Face::Body, Side::Middle);
            ui.at(mid, y + 104 * k, w - 48 * k, 0.58f, RED, format(tr("A replacement rat arrives in %d"), int(std::ceil(me.dead))), Face::Poster, Side::Middle);
        }

        void results(Ui& ui, const GameState& s) {
            const float k = ui.k, w = 560 * k, h = 312 * k, mid = beside_slip(ui, w), x = mid - w / 2, y = ui.h * 0.17f;
            ui.card(x, y, w, h);
            ui.ribbon(mid, y - 18 * k, 440 * k, 52 * k, RED, CREAM, 0.95f, tr("STATE INSPECTION"));
            for (int i = 0; i < 3; i++) {
                const bool earned = i < s.contract.stars;
                const float cx = mid + float(i - 1) * 104 * k, cy = y + (i == 1 ? 86 : 94) * k;
                ui.onion(cx, cy, (i == 1 ? 38 : 32) * k, earned ? MUSTARD : glm::vec4(0.8f, 0.76f, 0.67f, 1), earned ? INK : glm::vec4(0.62f, 0.57f, 0.5f, 1));
            }
            ui.at(mid, y + 156 * k, w - 40 * k, 0.72f, INK,
                  format(tr("%s    quality %d%%    time %s"), trn(s.contract.pay, "%d bulble", "%d bulbles").c_str(), int(s.contract.quality * 100),
                         clock_text(s.contract.time).c_str()), Face::Poster, Side::Middle);
            ui.rect(x + 28 * k, y + 178 * k, w - 56 * k, 1.5f * k, faded(INK, 0.3f));
            const char* verdict = s.contract.stars == 3 ? tr("EXEMPLARY RATS STOP THE MINISTER WEEPS STOP ONIONS NOT INVOLVED STOP")
                                : s.contract.stars == 0 ? tr("BUILDING TECHNICALLY STANDING STOP DO NOT LEAN ON IT STOP")
                                                        : tr("ACCEPTABLE STOP FAMILY WILL MOVE IN MONDAY STOP BRING OWN DOORKNOB STOP");
            ui.paragraph(x + 28 * k, y + 190 * k, w - 56 * k, 2, 0.5f, FADED, verdict);
            if (s.contract.deaths)
                ui.at(mid, y + 252 * k, w - 56 * k, 0.48f, RED, format(tr("Funeral costs deducted: %s"), trn(s.contract.deaths, "%d rat", "%d rats").c_str()), Face::Body, Side::Middle);
            ui.at(mid, y + 284 * k, w - 56 * k, 0.5f, INK, format(tr("Back to the bureau in %d"), int(std::ceil(s.contract.home))), Face::Poster, Side::Middle);
        }

        const glm::vec4 PHOSPHOR{0.45f, 1.0f, 0.55f, 1}, DIM{0.25f, 0.62f, 0.33f, 1}, TUBE{0.02f, 0.09f, 0.04f, 1};

        std::string plan_text(const Contract& c, int from = 0, int to = PART_KINDS) {
            int n[PART_KINDS] = {};
            for (const Slot& slot : c.slots) if (const int i = part_index(slot.kind); i >= from && i < to) n[i]++;
            return parts_text(n);
        }

        // The tube: where its picture lies on the window, and the parts every page is made of.
        struct Tube {
            Ui& ui;
            float left, right, y0, u, t;                    // u: a hundredth of its height, t: text scale

            float width() const { return right - left; }
            void title(const char* name) const {
                ui.at(left, y0 + 15 * u, width(), 0.68f * t, PHOSPHOR, name, Face::Poster);
                ui.rect(left, y0 + 19.5f * u, width(), 0.4f * u, DIM);
            }
            // The bar behind the chosen line; returns the height of the middle of the line.
            float line(float y, float h, bool on, float room = 1.0f) const {   // room: part of the width
                const float top = y0 + y * u, middle = top + h * u / 2;
                if (on) {
                    ui.box(left, top, width() * room, (h - 0.5f) * u, 1.2f * u, {0.1f, 0.36f, 0.17f, 1});
                    ui.poly({{left + 1.6f * u, middle - 1.5f * u}, {left + 4 * u, middle}, {left + 1.6f * u, middle + 1.5f * u}}, PHOSPHOR);
                }
                return middle;
            }
            void keys(const char* text) const {
                ui.rect(left, y0 + 90 * u, width(), 0.4f * u, DIM);
                ui.rich_at(left, y0 + 94.6f * u, width(), 0.44f * t, PHOSPHOR, text);
            }
        };

        void page_home(const Tube& tube, const GameState& s) {            // BUR-05
            const Ledger& book = s.ledger;
            tube.title(tr("What will it be, comrade?"));
            const struct { const char* name; std::string what; } rows[HomeRows] = {
                {tr("CONTRACTS"), finished_text(book)},
                {tr("MOTOR POOL"), trn(int(pool_of(book).size()), "%d machine of our own", "%d machines of our own")},
                {tr("MOTOR SHOP"), trn(int(shop_list().size()), "%d machine for sale", "%d machines for sale")}};
            for (int i = 0; i < HomeRows; i++) {
                const bool on = s.desk.row == i;
                const float middle = tube.line(25 + 19 * float(i), 17, on);
                tube.ui.at(tube.left + 7 * tube.u, middle - 2.6f * tube.u, tube.width() - 9 * tube.u, 0.85f * tube.t, on ? PHOSPHOR : DIM, rows[i].name, Face::Poster);
                tube.ui.at(tube.left + 7 * tube.u, middle + 3.6f * tube.u, tube.width() - 9 * tube.u, 0.5f * tube.t, DIM, rows[i].what);
            }
            tube.keys(tr("W/S choose   [E] open   [RMB] stand up"));
        }

        void page_contracts(const Tube& tube, const GameState& s) {
            Ui& ui = tube.ui;
            // CON-07: categories
            const Contract& c = contract_at(s.desk.contract);
            const char* tabs[] = {tr("1 SMALL"), tr("2 MEDIUM"), tr("3 LARGE"), tr("4 GIGANTIC"), tr("HOLIDAY")};
            constexpr int TABS = int(Category::Count);
            static_assert(sizeof(tabs) / sizeof(tabs[0]) == TABS);
            const float tab = (tube.right - tube.left) / float(TABS);
            for (int i = 0; i < TABS; i++) {
                const bool on = int(c.category) == i;
                ui.box(tube.left + tab * float(i), tube.y0 + 11 * tube.u, tab - tube.u, 8 * tube.u, 1.2f * tube.u, on ? PHOSPHOR : faded(DIM, 0.22f));
                ui.at(tube.left + tab * (float(i) + 0.5f) - tube.u / 2, tube.y0 + 15 * tube.u, tab - 3 * tube.u, 0.5f * tube.t, on ? TUBE : DIM, tabs[i], Face::Poster, Side::Middle);
            }

            float y = tube.y0 + 22 * tube.u;
            // a window of the list that follows the cursor
            constexpr int SHOWN = 6;
            const std::vector<int> list = offers_in(s.ledger, c.category);
            const int n = int(list.size()), cursor = int(std::find(list.begin(), list.end(), s.desk.contract) - list.begin());
            const int first = std::clamp(cursor - SHOWN / 2, 0, std::max(0, n - SHOWN)), last = std::min(n, first + SHOWN);
            for (int row = first; row < last; row++) {
                const int id = list[size_t(row)];
                const Contract& k = contract_at(id);
                const bool on = id == s.desk.contract;
                const float middle = y + 2.7f * tube.u, ledge = 21 * tube.u;
                if (on) {
                    ui.box(tube.left, y - 0.4f * tube.u, tube.right - tube.left, 6.2f * tube.u, 1.2f * tube.u, {0.1f, 0.36f, 0.17f, 1});
                    ui.poly({{tube.left + 1.6f * tube.u, middle - 1.5f * tube.u}, {tube.left + 4 * tube.u, middle}, {tube.left + 1.6f * tube.u, middle + 1.5f * tube.u}}, PHOSPHOR);
                }
                ui.at(tube.left + 5.5f * tube.u, middle, tube.right - tube.left - 5.5f * tube.u - ledge, 0.52f * tube.t, on ? PHOSPHOR : DIM, title_of(k));
                const float marks = tube.right - 9 * tube.u;
                if (is_generated(id)) ui.at(marks, middle, 13 * tube.u, 0.44f * tube.t, on ? PHOSPHOR : DIM, tr("NEW"), Face::Poster, Side::Middle);
                else {
                    const int stars = int(s.ledger.stars[by_hand(id)]) - 1;              // -1: never finished
                    for (int i = 0; i < 3; i++)
                        ui.onion(marks + (float(i) - 1) * 5.5f * tube.u, middle + 0.2f * tube.u, 2.0f * tube.u, i < stars ? PHOSPHOR : faded(DIM, stars < 0 ? 0.25f : 0.5f), glm::vec4(0));
                }
                y += 6.4f * tube.u;
            }
            if (n > SHOWN) {                                                    // how far down the list we are
                const float top = tube.y0 + 22 * tube.u, room = 37.5f * tube.u;
                ui.rect(tube.right - 0.8f * tube.u, top, 0.8f * tube.u, room, faded(DIM, 0.3f));
                ui.rect(tube.right - 0.8f * tube.u, top + room * float(first) / float(n), 0.8f * tube.u, room * float(SHOWN) / float(n), PHOSPHOR);
            }

            ui.rect(tube.left, tube.y0 + 61 * tube.u, tube.right - tube.left, 0.4f * tube.u, DIM);
            float line_y = tube.y0 + 63 * tube.u;
            const auto fact = [&](const char* key, const std::string& value) {
                ui.text_in(tube.left, line_y, 15 * tube.u, 0.5f * tube.t, DIM, key);
                ui.text_in(tube.left + 16 * tube.u, line_y, tube.right - tube.left - 16 * tube.u, 0.5f * tube.t, PHOSPHOR, value);
                line_y += (arm_needed(c) > tune::BOOM_MAX ? 5.0f : 6.0f) * tube.u;
            };
            fact(tr("Place"), place_of(c));
            fact(tr("Building"), trn(c.storeys, "%d floor", "%d floors") + ", " + trn(int(c.slots.size()), "%d panel", "%d panels") + ": " + plan_text(c));
            fact(tr("Pay"), c.deadline > 0 ? format(tr("%s in %s"), trn(c.base_pay, "%d bulble", "%d bulbles").c_str(), deadline_text(c).c_str())
                                        : std::string(tr("none, but no deadline either")));
            fact(tr("Supplied"), format(tr("room for %s, hope"), trn(c.molds, "%d mold", "%d molds").c_str()));
            if (arm_needed(c) > tune::BOOM_MAX) fact(tr("Note"), tr("an ordinary crane does not reach the top"));
            tube.keys(tr("W/S contract   A/D category   [E] take the paper   [RMB] back"));
        }

        // What a machine can do, in numbers.
        std::string specs(const Machine& m) {
            Vehicle v;
            v.model = m.model;
            v.kind = m.kind;
            const std::string speed = format(tr("%d km/h"), int(std::lround(top_speed(v) * 3.6f)));
            switch (m.kind) {
                case VehicleKind::Crane:
                case VehicleKind::Titan: return format(tr("boom %d m, hook %d cm/s"), int(boom_max(v)), int(std::lround(lift_speed(v) * 100)));
                case VehicleKind::Truck: return format(tr("drum: %d ingredients, mixes in %d s"), drum_capacity(v), int(std::lround(tune::MIX_SECONDS / mix_speed(v))));
                case VehicleKind::Digger: return format(tr("bucket: %d sacks"), scoops_of(v)) + ", " + speed;
                default: return speed;
            }
        }

        // The same as bars: how a machine does beside the best one on its shelf.
        struct Stat { const char* name; std::string value; float number; };
        std::vector<Stat> stats_of(int machine) {
            const Machine& m = machines()[size_t(machine)];
            Vehicle v;
            v.model = m.model;
            v.kind = m.kind;
            std::vector<Stat> out;
            const float mixes = tune::MIX_SECONDS / mix_speed(v);
            switch (m.kind) {
                case VehicleKind::Crane:
                case VehicleKind::Titan:
                    out.push_back({tr("boom"), format(tr("%d m"), int(boom_max(v))), boom_max(v)});
                    out.push_back({tr("hook"), format(tr("%d cm/s"), int(std::lround(lift_speed(v) * 100))), lift_speed(v)});
                    out.push_back({tr("lifts"), format(tr("%d kg"), int(cable_force(v) / 1000.0f) * 100), cable_force(v)});
                    break;
                case VehicleKind::Truck:
                    out.push_back({tr("drum"), format(tr("%d ingredients"), drum_capacity(v)), float(drum_capacity(v))});
                    out.push_back({tr("mixing"), format(tr("%d s"), int(std::lround(mixes))), 1.0f / mixes});
                    break;
                case VehicleKind::Digger: out.push_back({tr("scoop"), format(tr("%d sacks"), scoops_of(v)), float(scoops_of(v))}); break;
                case VehicleKind::Cargo: break;
            }
            out.push_back({tr("speed"), format(tr("%d km/h"), int(std::lround(top_speed(v) * 3.6f))), top_speed(v)});
            return out;
        }

        const glm::vec4 TOO_DEAR{0.9f, 0.55f, 0.3f, 1};

        // SHOP-04: a tab for every shelf, what stands on it with its price, and how the chosen one does.
        void page_shop(const Tube& tube, const GameState& s, engine::Engine* e) {
            Ui& ui = tube.ui;
            const float u = tube.u, t = tube.t;
            tube.title(tr("MOTOR SHOP"));
            const std::vector<int> all = shop_list();
            const int chosen = all[std::min<size_t>(s.desk.row, all.size() - 1)], shelf = shelf_of(chosen);
            const Machine& m = machines()[size_t(chosen)];
            const char* const tabs[SHELVES] = {tr("CRANES"), tr("CEMENT TRUCKS"), tr("EXCAVATORS"), tr("CARGO TRUCKS")};
            const float tab = tube.width() / float(SHELVES);
            for (int i = 0; i < SHELVES; i++) {
                const bool on = i == shelf;
                ui.box(tube.left + tab * float(i), tube.y0 + 21.5f * u, tab - u, 7 * u, 1.2f * u, on ? PHOSPHOR : faded(DIM, 0.22f));
                ui.at(tube.left + tab * (float(i) + 0.5f) - u / 2, tube.y0 + 25 * u, tab - 3 * u, 0.48f * t, on ? TUBE : DIM, tabs[i], Face::Poster, Side::Middle);
            }

            constexpr float LIST = 0.54f;                                       // part of the width
            const float end = tube.left + tube.width() * LIST, name_x = tube.left + 6 * u;
            float y = 31.0f;
            std::vector<Stat> best;
            for (const int id : all) {
                if (shelf_of(id) != shelf) continue;
                const Machine& k = machines()[size_t(id)];
                const bool on = id == chosen, payable = s.ledger.bulbles >= k.price;
                const float middle = tube.line(y, 11.5f, on, LIST);
                const int own = owned_of(s.ledger, id);
                ui.at(name_x, middle - 2.4f * u, end - name_x - 2 * u, 0.58f * t, on ? PHOSPHOR : DIM, tr(k.name));
                ui.at(name_x, middle + 2.7f * u, (end - name_x) * 0.55f, 0.5f * t, payable ? (on ? PHOSPHOR : DIM) : TOO_DEAR, trn(k.price, "%d bulble", "%d bulbles"), Face::Poster);
                ui.at(end - 2 * u, middle + 2.7f * u, (end - name_x) * 0.38f, 0.44f * t, DIM, own ? format(tr("owned: %d"), own) : std::string(tr("none yet")), Face::Body, Side::Right);
                y += 11.5f;
                const std::vector<Stat> its = stats_of(id);
                if (best.empty()) best = its;
                for (size_t i = 0; i < its.size() && i < best.size(); i++) best[i].number = std::max(best[i].number, its[i].number);
            }

            const float x = end + 2 * u, top = tube.y0 + 31 * u, w = tube.right - x, h = 35 * u, edge = 0.4f * u;
            ui.rect(x, top, w, h, DIM);
            draw_miniature(e, x + edge, top + edge, w - 2 * edge, h - 2 * edge, chosen);

            ui.rect(tube.left, tube.y0 + 68 * u, tube.width(), 0.4f * u, DIM);
            const std::vector<Stat> stats = stats_of(chosen);
            for (size_t i = 0; i < stats.size(); i++) {
                const float line = tube.y0 + (71.2f + 4.9f * float(i)) * u, bar = tube.left + 17 * u, room = 24 * u, high = 2.4f * u;
                ui.at(tube.left, line, 16 * u, 0.46f * t, DIM, stats[i].name);
                ui.box(bar, line - high / 2, room, high, high / 2, faded(DIM, 0.3f));
                ui.box(bar, line - high / 2, std::max(high, room * stats[i].number / best[i].number), high, high / 2, PHOSPHOR);
                ui.at(bar + room + 2 * u, line, end - bar - room - 3 * u, 0.46f * t, PHOSPHOR, stats[i].value, Face::Poster);
            }
            const int left = s.ledger.bulbles - m.price;
            ui.paragraph(x, tube.y0 + 70 * u, w, 2, 0.46f * t, DIM, tr(m.text));
            ui.at(x, tube.y0 + 85.5f * u, w, 0.5f * t, left >= 0 ? PHOSPHOR : TOO_DEAR,
                  left >= 0 ? format(tr("leaves you %s"), trn(left, "%d bulble", "%d bulbles").c_str()) : format(tr("%s short"), trn(-left, "%d bulble", "%d bulbles").c_str()), Face::Poster);
            tube.keys(tr("W/S choose   A/D shelf   [E] buy one   [RMB] back"));
        }

        // SHOP-03, LOAD-05: our machines on the left, the chosen one turning on the right (SHOP-05), what it can do below.
        void page_machines(const Tube& tube, const GameState& s, engine::Engine* e) {
            Ui& ui = tube.ui;
            const float u = tube.u;
            const bool pick = s.desk.page == DeskPage::Machines;
            const std::vector<int> list = pool_of(s.ledger);
            if (pick) {
                const std::string whose = title_of(contract_at(s.desk.contract));
                ui.at(tube.left, tube.y0 + 15 * u, tube.width() * 0.6f, 0.68f * tube.t, PHOSPHOR, tr("MACHINES FOR THE CONTRACT"), Face::Poster);
                ui.at(tube.right, tube.y0 + 15 * u, tube.width() * 0.37f, 0.5f * tube.t, DIM, whose, Face::Body, Side::Right);
                ui.rect(tube.left, tube.y0 + 19.5f * u, tube.width(), 0.4f * u, DIM);
            } else tube.title(tr("MOTOR POOL"));

            constexpr float LIST = 0.56f;                                       // part of the width
            const float end = tube.left + tube.width() * LIST, name_x = tube.left + (pick ? 11.5f : 5.5f) * u, count = 13 * u;
            const float high = std::min(6.4f, 51.0f / float(std::max<size_t>(1, list.size())));
            for (size_t i = 0; i < list.size(); i++) {
                const Machine& m = machines()[size_t(list[i])];
                const int own = owned_of(s.ledger, list[i]), along = pick ? s.loadout.machine[list[i]] : 0;
                const bool on = s.desk.row == i;
                const float middle = tube.line(21.5f + high * float(i), high, on, LIST);
                if (pick) {
                    const float half = std::min(1.9f, high * 0.36f) * u, x = tube.left + 7.5f * u;
                    ui.box(x - half, middle - half, 2 * half, 2 * half, 0.7f * u, on ? PHOSPHOR : DIM);
                    ui.box(x - half + 0.45f * u, middle - half + 0.45f * u, 2 * half - 0.9f * u, 2 * half - 0.9f * u, 0.4f * u, TUBE);
                    if (along) ui.tick(x, middle, 1.5f * u, PHOSPHOR);
                }
                ui.at(name_x, middle, end - name_x - 2 * u - count, 0.52f * tube.t, on || along ? PHOSPHOR : DIM, tr(m.name));
                const std::string many = !pick ? format("x %d", own) : on && own > 1 ? format("< %d / %d >", along, own) : format("%d / %d", along, own);
                ui.at(end - 2 * u, middle, count - u, 0.48f * tube.t, on ? PHOSPHOR : DIM, many, Face::Poster, Side::Right);
            }
            if (s.desk.row < list.size()) {
                const Machine& m = machines()[size_t(list[s.desk.row])];
                const float x = end + 2 * u, y = tube.y0 + 22 * u, w = tube.right - x, h = 49 * u, edge = 0.4f * u;
                ui.rect(x, y, w, h, DIM);
                draw_miniature(e, x + edge, y + edge, w - 2 * edge, h - 2 * edge, list[s.desk.row]);
                ui.rect(tube.left, tube.y0 + 74 * u, tube.width(), 0.4f * u, DIM);
                ui.at(tube.left, tube.y0 + 78.5f * u, tube.width() * (pick ? 0.6f : 1.0f), 0.5f * tube.t, PHOSPHOR, specs(m), Face::Poster);
                ui.at(tube.left, tube.y0 + 85 * u, tube.width(), 0.5f * tube.t, DIM, tr(m.text));
            }
            if (pick) {
                const int along = machines_in(s.loadout);
                ui.at(tube.right, tube.y0 + 78.5f * u, tube.width() * 0.38f, 0.5f * tube.t, along < tune::VEHICLES ? DIM : TOO_DEAR, format(tr("%d of %d places taken"), along, tune::VEHICLES), Face::Poster, Side::Right);
            }
            tube.keys(pick ? tr("W/S choose   A/D fewer, more   [E] take along or leave   [RMB] done") : tr("W/S choose   [RMB] back"));
        }

        void page_packing(const Tube& tube, const GameState& s) {        // LOAD-01
            Ui& ui = tube.ui;
            const float u = tube.u;
            const Contract& c = contract_at(s.desk.contract);
            const Loadout& l = s.loadout;
            const int row = s.desk.row;
            tube.title(tr("PACKING LIST"));
            ui.at(tube.right, tube.y0 + 15 * u, tube.width() * 0.55f, 0.5f * tube.t, DIM, title_of(c), Face::Body, Side::Right);

            std::string along;
            const int coming = machines_in(l);
            for (int m = 0; m < tune::MACHINES; m++)
                if (l.machine[m]) along += (along.empty() ? "" : ", ") + (l.machine[m] > 1 ? format("%d x ", l.machine[m]) : std::string()) + tr(machines()[size_t(m)].name);
            const char* const names[] = {tr("machines"), tr("molds"), tr("wide molds (2x1)"), tr("buckets"), tr("trowels")};
            const int counts[] = {coming, l.molds, l.wide, l.buckets, l.trowels};
            for (int i = 0; i < LoadSign; i++) {
                const bool on = row == i;
                const float middle = tube.line(22 + 7.4f * float(i), 7.4f, on);
                const std::string value = format("%d", counts[i]);
                ui.at(tube.left + 5.5f * u, middle, tube.width() * 0.6f, 0.55f * tube.t, on ? PHOSPHOR : DIM, names[i]);
                ui.at(tube.right - 2 * u, middle, tube.width() * 0.3f, 0.53f * tube.t, on ? PHOSPHOR : DIM,
                      !on ? value : i == LoadMachines ? value + " >" : "< " + value + " >", Face::Poster, Side::Right);
            }
            const float w = tube.width() * 0.5f, x = (tube.left + tube.right - w) / 2, y = tube.y0 + 63 * u, h = 10 * u;
            const bool sign = row == LoadSign;
            ui.box(x, y, w, h, 1.5f * u, sign ? PHOSPHOR : DIM);
            if (!sign) ui.box(x + 0.4f * u, y + 0.4f * u, w - 0.8f * u, h - 0.8f * u, 1.2f * u, TUBE);
            ui.at(x + w / 2, y + h / 2, w - 4 * u, 0.62f * tube.t, sign ? TUBE : DIM, tr("SIGN THE CONTRACT"), Face::Poster, Side::Middle);

            const std::string note = row == LoadMachines || sign ? along
                                   : row == LoadWide ? std::string(tr("Casts two panels in one piece. Needs a crane or four rats."))
                                   : format(tr("%d of %d mold places taken"), l.molds + l.wide, c.molds);
            ui.at(tube.left, tube.y0 + 82 * u, tube.width(), 0.5f * tube.t, DIM, note);
            tube.keys(row == LoadMachines ? tr("W/S choose   [E] pick the machines   [RMB] back") : sign ? tr("W/S choose   [E] sign   [RMB] back")
                                          : tr("W/S choose   A/D change   [E] done   [RMB] back"));
        }

        // BUR-02: the picture on the tube, laid over the screen of the model. Scales with it.
        void computer(Ui& ui, const GameState& s, engine::Engine* e) {
            float x0, y0, x1, y1;
            const glm::vec3 half(0.0f, SCREEN_H / 2, -SCREEN_W / 2);      // seen from +X, -Z is on the right
            if (!renderer::renderer_project(ui.r, BUREAU_SCREEN + glm::vec3(0, half.y, -half.z), &x0, &y0)) return;
            if (!renderer::renderer_project(ui.r, BUREAU_SCREEN + glm::vec3(0, -half.y, half.z), &x1, &y1)) return;
            const float w = x1 - x0, h = y1 - y0;
            if (w < 200.0f) return;                                         // still walking up to it
            const float u = h / 100.0f, t = h / 720.0f / ui.k * 1.3f;       // a hundredth of the height; text scale
            ui.box(x0, y0, w, h, 5 * u, TUBE);
            ui.box(x0 + 8 * u, y0 + 8 * u, w - 16 * u, h - 16 * u, 30 * u, {0.1f, 0.4f, 0.2f, 0.3f}, 30 * u);      // the glow of the tube
            const float left = x0 + 4 * u, right = x1 - 4 * u;
            const std::string purse = trn(s.ledger.bulbles, "%d bulble", "%d bulbles");
            ui.text_in(left, y0 + 3 * u, right - left - ui.width(0.55f * t, purse) - 3 * u, 0.6f * t, PHOSPHOR, tr("ONION-86   MINISTRY OF HOUSING"), Face::Poster);
            ui.text(right - ui.width(0.55f * t, purse), y0 + 3.4f * u, 0.55f * t, DIM, purse);
            const Tube tube{ui, left, right, y0, u, t};
            switch (s.desk.page) {
                case DeskPage::Shop: page_shop(tube, s, e); break;
                case DeskPage::Pool:
                case DeskPage::Machines: page_machines(tube, s, e); break;
                case DeskPage::Packing: page_packing(tube, s); break;
                case DeskPage::Contracts:
                case DeskPage::Paper: page_contracts(tube, s); break;
                default: page_home(tube, s); break;
            }
            for (float line = 0; line < 100; line += 2.0f) ui.rect(x0, y0 + line * u, w, 0.5f * u, {0, 0, 0, 0.16f});     // scan lines
        }

        // BUR-03: the contract itself, on paper, to be signed.
        void contract_paper(Ui& ui, const GameState& s) {
            const Contract& c = contract_at(s.desk.contract);
            const float k = ui.k, w = 560 * k, h = 540 * k, x = ui.w / 2 - w / 2, y = ui.h / 2 - h / 2 + 6 * k, m = 34 * k;
            ui.card(x, y, w, h);
            for (float inset : {10.0f, 14.0f}) {                    // printed frame
                const float i = inset * k, thick = (inset < 12 ? 2.0f : 1.0f) * k;
                const glm::vec4 c4 = faded(RED, 0.55f);
                ui.rect(x + i, y + i, w - 2 * i, thick, c4);
                ui.rect(x + i, y + h - i - thick, w - 2 * i, thick, c4);
                ui.rect(x + i, y + i + thick, thick, h - 2 * (i + thick), c4);
                ui.rect(x + w - i - thick, y + i + thick, thick, h - 2 * (i + thick), c4);
            }
            ui.onion(x + w - 110 * k, y + 300 * k, 88 * k, faded(RED, 0.07f), glm::vec4(0));        // watermark
            ui.ribbon(ui.w / 2, y - 16 * k, 520 * k, 48 * k, RED, CREAM, 0.68f, tr("MINISTRY OF HOUSING OF THE SOVIET ONION"));
            ui.at(ui.w / 2, y + 54 * k, w - 2 * m, 0.48f, FADED, format(tr("CONTRACT No. %d   -   category: %s"), c.number ? c.number : by_hand(s.desk.contract) + 1, tr(category_name(c.category))), Face::Body, Side::Middle);
            ui.at(ui.w / 2, y + 86 * k, w - 2 * m, 0.88f, RED, title_of(c), Face::Poster, Side::Middle);
            ui.paragraph(x + m, y + 114 * k, w - 2 * m, 3, 0.5f, INK, telegram_of(c));
            const bool stairs = has_stairs(c);
            const float step = (stairs ? c.lamps.empty() ? 30 : 27 : c.lamps.empty() ? 34 : 30) * k;
            float line = y + 188 * k;
            const auto row = [&](const char* key, const std::string& value) {
                ui.at(x + m, line, 122 * k, 0.5f, FADED, key);
                ui.at(x + m + 130 * k, line, w - 2 * m - 130 * k, 0.54f, INK, value, Face::Poster);
                line += step;
                ui.rect(x + m, line - step / 2, w - 2 * m, k, faded(INK, 0.16f));
            };
            row(tr("Place"), place_of(c));
            row(tr("Building"), floors_text(c));
            row(tr("Panels"), plan_text(c, 0, stairs ? 3 : PART_KINDS));
            if (stairs) row("", plan_text(c, 3));                    // too much for one line
            row(tr("Concrete"), trn(int(c.slots.size()) * tune::BUCKETS_PER_PANEL, "%d bucket", "%d buckets"));
            if (!c.lamps.empty()) row(tr("Light"), trn(int(c.lamps.size()), "%d lamp", "%d lamps"));
            row(tr("Deadline"), c.deadline > 0 ? deadline_text(c) : std::string(tr("none")));
            row(tr("Quality"), c.deadline > 0 ? format(tr("at least %d%%"), int(std::lround(c.min_quality * 100))) : std::string(tr("as you like")));
            row(tr("Pay"), c.deadline > 0 ? trn(c.base_pay, "%d bulble", "%d bulbles") : std::string(tr("fresh air")));
            const float foot = y + h - 92 * k, sign_x = x + w - m - 200 * k;
            ui.rect(sign_x, foot + 36 * k, 200 * k, 2 * k, INK);
            ui.text_in(sign_x, foot + 42 * k, 200 * k, 0.42f, FADED, tr("signed, the rats"));
            if (s.desk.signing > 0.0f) {
                const glm::vec4 pen{0.13f, 0.24f, 0.62f, 1};
                const glm::vec2 hand(sign_x + 20 * k, foot + 20 * k);
                renderer::renderer_ui_rotate(ui.r, hand, -0.07f);
                ui.at(hand.x, hand.y, 170 * k, 0.8f, pen, s.players[std::min<int>(s.desk.user, tune::MAX_PLAYERS - 1)].name);
                ui.line(hand + glm::vec2(-6, 17) * k, hand + glm::vec2(150, 13) * k, 1.6f * k, pen);
                const float sw = 230 * k, sh = 58 * k, sx = x + m, sy = foot - 4 * k;
                renderer::renderer_ui_rotate(ui.r, {sx + sw / 2, sy + sh / 2}, -0.13f);
                const glm::vec4 stamp = faded(RED, 0.92f);
                ui.box(sx, sy, sw, sh, 8 * k, stamp);
                ui.box(sx + 4 * k, sy + 4 * k, sw - 8 * k, sh - 8 * k, 5 * k, PAPER);
                ui.box(sx + 7 * k, sy + 7 * k, sw - 14 * k, sh - 14 * k, 3 * k, faded(RED, 0.14f));
                ui.at(sx + sw / 2, sy + sh / 2, sw - 28 * k, 1.05f, stamp, tr("APPROVED"), Face::Poster, Side::Middle);
                renderer::renderer_ui_rotate(ui.r, {0, 0}, 0.0f);
            } else {
                ui.rich_at(x + m, foot + 30 * k, sign_x - x - m - 16 * k, 0.56f, INK, tr("[E] pack for it    [RMB] put it back"));
            }
        }

        // The red poster the menu and the pause screen are printed on: rays from the onion, a mustard stripe at the edge.
        constexpr float POSTER_X = 60, POSTER_W = 500;      // where its rows stand
        void poster(Ui& ui, glm::vec2 sun) {
            const float k = ui.k, top = 700 * k, foot = 588 * k;
            const auto slab = [&](float extra) {
                return std::vector<glm::vec2>{{-4 * k, -4 * k}, {top + extra * k, -4 * k}, {foot + extra * k, ui.h + 4 * k}, {-4 * k, ui.h + 4 * k}};
            };
            for (int i = 0; i < 12; i++) ui.poly(slab(33 + 3.5f * float(i)), {0, 0, 0, 0.04f});      // its shadow
            ui.poly(slab(30), INK);
            ui.poly(slab(25), MUSTARD);
            ui.poly(slab(10), INK);
            ui.poly(slab(5), DARK_RED);
            ui.burst(sun, 16, 0.1f, faded(RED, 0.85f), slab(5));
        }

        // The rows on the poster. `cursor` glides after the chosen row, given in rows.
        void poster_rows(Ui& ui, const std::vector<std::string>& rows, int chosen, float cursor, float x, float y, float w, float row_h) {
            const float k = ui.k, lean = 8 * k, bar_h = row_h - 6 * k;
            for (size_t i = 1; i < rows.size(); i++) ui.rect(x + 14 * k, y + float(i) * row_h - 3.5f * k, w - 28 * k, k, faded(CREAM, 0.22f));
            const float at = y + cursor * row_h;
            ui.slant(x - 8 * k, at + 4 * k, w + 12 * k, bar_h, lean, {0, 0, 0, 0.35f});
            ui.slant(x - 16 * k, at - 2.5f * k, w + 21 * k, bar_h + 5 * k, lean, INK);
            ui.slant(x - 12 * k, at, w + 13 * k, bar_h, lean, CREAM);
            ui.star(x + 10 * k, at + bar_h / 2, 10 * k, RED);
            for (size_t i = 0; i < rows.size(); i++) {
                const bool on = int(i) == chosen;
                ui.at(x + (on ? 32 : 18) * k, y + float(i) * row_h + bar_h / 2, w - 48 * k, 0.62f, on ? INK : CREAM, rows[i], Face::Poster);
            }
        }

        // Moves *cursor towards the chosen row; at once in screenshots.
        float glide(const App* app, float* cursor, int row) {
            const bool jump = app->options.staged() || std::fabs(*cursor - float(row)) > 20.0f;
            *cursor += (float(row) - *cursor) * (jump ? 1.0f : 1.0f - std::exp(-22.0f * app->frame_dt));
            return *cursor;
        }

        // UI-06. What a row of the menu does.
        enum class Do { Open, Continue, Pick, Resume, Erase, Begin, Connect, Nearby, Settings, Quit, Type };
        struct MenuRow {
            std::string text;
            Do act = Do::Type;
            Page to = Page::Main;                  // Open
            int which = 0;                         // Pick: save, Nearby: yard
            std::string* field = nullptr;          // can be typed into
            size_t limit = 0;
        };
        constexpr int LISTED = 6;                  // playthroughs visible at once

        std::vector<MenuRow> menu_rows(App& app) {
            std::vector<MenuRow> rows;
            const auto open = [&](const char* text, Page to) { rows.push_back({text, Do::Open, to}); };
            const auto type = [&](const char* text, std::string* field, size_t limit, Do act) {
                const bool blink = app.menu_row == int(rows.size()) && (SDL_GetTicks() / 500) % 2 == 0;
                rows.push_back({format(text, (*field + (blink ? "_" : "")).c_str()), act, Page::Main, 0, field, limit});
            };
            const auto save = [&](int i) {
                const SaveFile& f = app.saves[size_t(i)];
                return f.good ? f.top.info.name : f.top.info.name + "  " + tr("(damaged)");
            };
            switch (app.page) {
                case Page::Main:
                    open(tr("Play"), Page::Play);
                    rows.push_back({tr("Settings"), Do::Settings});
                    rows.push_back({tr("Quit"), Do::Quit});
                    break;
                case Page::Play:
                    if (!app.saves.empty() && app.saves[0].good)
                        rows.push_back({format(tr("Continue:  %s"), app.saves[0].top.info.name.c_str()), Do::Continue});
                    open(tr("New playthrough"), Page::New);
                    if (!app.saves.empty()) rows.push_back({format(tr("Load a playthrough  (%d)"), int(app.saves.size())), Do::Open, Page::Load});
                    open(tr("Join a yard"), Page::Join);
                    open(tr("Back"), Page::Main);
                    break;
                case Page::New:
                    type(tr("Name:  %s"), &app.new_name, 24, Do::Begin);
                    rows.push_back({tr("Go to the bureau"), Do::Begin});
                    open(tr("Back"), Page::Play);
                    break;
                case Page::Load:
                    for (int i = 0; i < int(app.saves.size()); i++) rows.push_back({save(i), Do::Pick, Page::Slot, i});
                    open(tr("Back"), Page::Play);
                    break;
                case Page::Slot:
                    rows.push_back({tr("Continue this playthrough"), Do::Resume});
                    rows.push_back({app.sure ? tr("Really? It is gone for good!") : tr("Delete"), Do::Erase});
                    rows.push_back({tr("Back"), Do::Open, Page::Load, app.slot});
                    break;
                case Page::Join:
                    type(tr("Join a yard at:  %s"), &app.options.address, 40, Do::Connect);
                    for (int i = 0; i < int(app.finder.yards.size()); i++) {       // NET-08
                        const Yard& y = app.finder.yards[size_t(i)];
                        rows.push_back({y.compatible ? format(tr("Nearby: join %s  (%d of %d rats)"), y.host.c_str(), y.players, tune::MAX_PLAYERS)
                                                     : format(tr("Nearby: %s has another version"), y.host.c_str()), Do::Nearby, Page::Main, i});
                    }
                    type(tr("Your name:  %s"), &app.options.name, 15, Do::Type);
                    open(tr("Back"), Page::Play);
                    break;
            }
            return rows;
        }

        // What was typed this frame, or pasted, goes into *field.
        void edit(input::Input* in, std::string* field, size_t limit) {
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
            for (int i = 0; i < in->backspaces; i++) {                  // a whole letter, however many bytes it has
                while (!field->empty() && ((unsigned char)field->back() & 0xC0) == 0x80) field->pop_back();
                if (!field->empty()) field->pop_back();
            }
        }

        std::string clock_text(double seconds) {
            const int minutes = int(seconds / 60.0);
            return format(tr("%d h %d min"), minutes / 60, minutes % 60);
        }

        // The file of a playthrough, on paper beside the poster (SAV-05).
        void save_card(Ui& ui, const SaveFile& f) {
            const float k = ui.k, w = 430 * k, x = 720 * k + (ui.w - 720 * k - w) / 2, y = ui.h * 0.4f, h = 262 * k;
            ui.card(x, y, w, h);
            ui.ribbon(x + w / 2, y - 24 * k, w - 30 * k, 48 * k, RED, CREAM, 0.85f, f.top.info.name);
            if (!f.good) { ui.paragraph(x + 24 * k, y + 50 * k, w - 48 * k, 5, 0.55f, INK, tr("This playthrough is damaged or from a newer version of the game.")); return; }
            const Ledger& book = f.top.ledger;
            int stars = 0;
            for (uint8_t s : book.stars) if (s) stars += s - 1;
            char date[32] = "-";
            const std::time_t saved = std::time_t(f.top.info.saved);
            if (const std::tm* t = std::localtime(&saved)) std::strftime(date, sizeof(date), "%Y-%m-%d  %H:%M", t);
            const bool site = f.top.level != BUREAU;
            const std::pair<const char*, std::string> lines[] = {
                {tr("Place"), site ? title_of(contract_at(f.top.level)) : std::string(tr("in the bureau"))},
                {site ? tr("Standing") : tr("Contracts"), site ? format("%d / %d", f.top.placed, int(contract_at(f.top.level).slots.size())) : finished_text(book)},
                {tr("Stars"), format("%d", stars)}, {tr("Cash"), trn(book.bulbles, "%d bulble", "%d bulbles")},
                {tr("Machines"), format("%d", std::accumulate(book.owned.begin(), book.owned.end(), 0))}, {tr("Played"), clock_text(f.top.info.played)}, {tr("Saved"), date}};
            float at = y + 52 * k;
            for (const auto& [name, value] : lines) {
                ui.at(x + 22 * k, at, 130 * k, 0.48f, FADED, name);
                ui.at(x + 160 * k, at, w - 182 * k, 0.5f, INK, value, Face::Poster);
                ui.rect(x + 22 * k, at + 13 * k, w - 44 * k, k, faded(INK, 0.15f));
                at += 29 * k;
            }
        }
    }

    namespace {
        // F1: numbered steps get a red number, the rest is small print.
        void help_card(Ui& ui, const std::string& help) {
            std::vector<std::string> rows{""};
            for (char c : help) {
                if (c == '\n') rows.emplace_back();
                else rows.back() += c;
            }
            const float k = ui.k, scale = ui.fit(0.45f, 500 * k, help), step = 21 * k;
            const float w = ui.width(scale, help) + 46 * k, x = ui.w - w - 18 * k, y = 18 * k;
            ui.box(x, y, w, float(rows.size()) * step + 16 * k, 9 * k, GLASS);
            float line = y + 8 * k + step / 2;
            for (const std::string& row : rows) {
                const bool numbered = row.size() > 3 && row[0] >= '0' && row[0] <= '9' && row[1] == '.';
                if (numbered) {
                    ui.circle(x + 19 * k, line, 8.5f * k, RED);
                    ui.at(x + 19 * k, line, 1e9f, 0.38f, CREAM, row.substr(0, 1), Face::Poster, Side::Middle);
                }
                ui.at(x + (numbered ? 35 : 12) * k, line, 1e9f, scale, numbered ? WHITE : MUSTARD, numbered ? row.substr(3) : row);
                line += step;
            }
        }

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
            const std::string forward = " " + format(tr("Forward UDP port %d to %s in the router, or share a virtual LAN."), port,
                                               v.local.empty() ? tr("this computer") : net::to_text({app.own_host, 0}, 0).c_str());
            switch (s.state) {
                case net::PortMapState::Idle: v.advice = tr("The router was not asked.") + forward; break;
                case net::PortMapState::Searching: v.advice = tr("Asking the router to let friends in..."); break;
                case net::PortMapState::NoRouter: v.advice = tr("No router offered to open the port (UPnP may be off).") + forward; break;
                case net::PortMapState::Refused: v.advice = tr("The router refused to open the port.") + forward; break;
                case net::PortMapState::Open:
                    if (net::is_public(s.external.host)) {
                        v.internet = net::to_text(s.external, tune::NET_PORT);
                        v.advice = tr("The router lets friends in. Send them the internet address.");
                    } else if (s.external.host) {
                        v.advice = tr("Your provider shares one internet address among customers: friends cannot reach you directly. Share a virtual LAN.");
                    } else {
                        v.advice = format(tr("The router opened UDP port %d but did not tell your internet address. Look it up and send it to friends."), s.external.port);
                    }
                    break;
            }
            return v;
        }
    }

    namespace {
        // ASM-13: mortar in the eyes. It covers most of the view, slides down and thins out.
        void mud(Ui& ui, float left) {
            const float gone = 1.0f - left / tune::MUD_SECONDS, alpha = 0.97f * (1.0f - glm::smoothstep(0.55f, 1.0f, gone));
            for (int i = 0; i < 26; i++) {
                const float a = float(i) * 2.4f, out = std::sqrt((float(i) + 0.4f) / 26.0f);      // a sunflower: even, not regular
                const float r = ui.h * (0.13f + 0.05f * std::sin(float(i) * 1.7f)) * (1.0f - 0.35f * gone);
                const float x = ui.w / 2 + std::cos(a) * out * ui.w * 0.36f, y = ui.h * 0.47f + std::sin(a) * out * ui.h * 0.4f + gone * gone * ui.h * (0.12f + 0.05f * float(i % 4));
                const float grey = 0.62f + 0.04f * float(i % 3);
                ui.circle(x, y, r, {grey, grey * 0.98f, grey * 0.91f, alpha});
                ui.circle(x - r * 0.25f, y - r * 0.3f, r * 0.45f, {grey + 0.1f, grey + 0.09f, grey + 0.03f, alpha * 0.7f});
            }
        }
    }

    void draw_hud(App* app, engine::Engine* e, const GameState& s) {
        Ui ui(e);
        const Player& me = s.players[app->local];
        if (me.muddy > 0.0f && me.dead <= 0.0f) mud(ui, me.muddy);

        if (s.bureau) {
            if (s.desk.user == app->local) {
                computer(ui, s, e);
                if (s.desk.page == DeskPage::Paper || s.desk.signing > 0.0f) contract_paper(ui, s);
                return;
            }
            if (s.desk.user != NOBODY) {               // everybody hears what is being decided
                const Desk& d = s.desk;
                const bool about = d.page == DeskPage::Contracts || d.page == DeskPage::Paper || d.page == DeskPage::Packing || d.page == DeskPage::Machines;
                const char* doing = d.signing > 0.0f ? tr("SIGNED. Get your hats.") : d.page == DeskPage::Paper ? tr("reading the contract")
                                  : d.page == DeskPage::Packing || d.page == DeskPage::Machines ? tr("packing") : d.page == DeskPage::Pool ? tr("MOTOR POOL") : d.page == DeskPage::Shop ? tr("MOTOR SHOP") : "";
                const std::string first = about ? title_of(contract_at(d.contract)) : *doing ? doing : tr("reading the front page");
                ui.world_label(BUREAU_SCREEN + glm::vec3(0, 0.35f, 0), 0.45f, LIME, first + (about && *doing ? std::string("\n") + doing : std::string()));
            }
            else
                ui.label(ui.w / 2, 20 * ui.k, 0.55f, WHITE, tr("Choose the next contract at the computer."));
        } else {
            order_slip(ui, s);                 // first: the signs keep clear of it
            station_signs(ui, *app, s);
        }
        for (int i = 0; i < tune::MAX_PLAYERS; i++) {
            if (i == app->local || !s.players[i].active) continue;
            ui.world_label(s.players[i].pos + glm::vec3(0, 1.05f, 0), 0.42f, WHITE, s.players[i].name, -1.0f, HAT_COLOURS[i]);
        }
        // prompts
        std::string prompt;
        if (me.vehicle < tune::VEHICLES) {
            prompt = driver_prompt(s.vehicles[me.vehicle]);
        } else if (me.dead > 0.0f) {
        } else {
            const Interaction it = find_interaction(s, app->local);
            if (it.act != Act::None) prompt = "[E] " + interaction_text(s, it);
            if (it.act == Act::TakeCable && it.index >= 0 && cable_at(s, it.index) >= 0) prompt += std::string("   ") + tr("[R] pull the cable out");
            const Prop* held = find_prop(s, me.held);
            const Prop* near = held ? nullptr : find_prop(s, find_grab_target(s, app->local));
            if (held && trowel_load(*held)) {
                prompt += (prompt.empty() ? "" : "\n") + format(tr("[RMB] fling mortar at a joint (%d left)   [LMB] put down"), trowel_load(*held));
            } else if (held && cable_of(s, held->id)) {
                prompt += (prompt.empty() ? "" : "\n") + format(tr("[RMB] pin it here   [R] take the last pin back   [LMB] put down   %d m left"), int(cable_left(s, *cable_of(s, held->id))));
            } else if (held && held->kind == Kind::Drill) {
                prompt += (prompt.empty() ? "" : "\n") + std::string(tr("Drill through walls and ceilings   [LMB] put down   [RMB] throw"));
            } else if (held && held->kind == Kind::Lamp) {
                prompt += (prompt.empty() ? "" : "\n") + std::string(tr("[LMB] let go under a ceiling, at the blue ghost   [RMB] throw"));
            } else if (held) {
                prompt += (prompt.empty() ? "" : "\n") + format(rolls(held->kind) ? tr("[LMB] let go: the casters brake   [R] turn: %s") : tr("[LMB] put down   [RMB] throw   [R] turn: %s"), tr(kind_name(held->kind)));
                if (is_panel(held->kind)) prompt += std::string("\n") + tr("heavy: alone you can only drag it by one side");
            } else if (near) {
                prompt += (prompt.empty() ? "" : "\n") + format(rolls(near->kind) ? tr("[LMB] push the %s") : tr("[LMB] grab the %s"), tr(kind_name(near->kind)));
                if (near->kind == Kind::Bucket)
                    prompt += std::string(" ") + (near->content == Content::Water ? tr("(water)") : near->content == Content::Concrete ? tr("(concrete)") : tr("(empty)"));
                if (is_panel(near->kind)) prompt += " " + format(tr("(quality %d%%)"), int(near->quality * 100));
            }
        }
        if (!prompt.empty()) {
            const int lines = 1 + int(std::count(prompt.begin(), prompt.end(), '\n'));
            ui.label(ui.w / 2, ui.h - (40 + float(lines) * 24) * ui.k, 0.54f, WHITE, prompt);
        }
        const bool watching = me.dead > 0.0f;
        if (!watching && me.vehicle == NOBODY) {
            const bool ready = !prompt.empty();        // something to grab or use
            ui.circle(ui.w / 2, ui.h / 2, (ready ? 5.5f : 3.6f) * ui.k, {0, 0, 0, 0.55f});
            ui.circle(ui.w / 2, ui.h / 2, (ready ? 3.8f : 2.1f) * ui.k, ready ? MUSTARD : WHITE);
        } else if (watching) {
            obituary(ui, me);
        }
        if (s.contract.done && !watching) results(ui, s);      // over the crosshair
        if (app->camera.y < tune::WATER_LEVEL && ground_height(world_of(s), app->camera.x, app->camera.z) < tune::WATER_LEVEL)
            ui.rect(0, 0, ui.w, ui.h, {0.1f, 0.35f, 0.5f, 0.5f});
        if (me.breath < 0.98f && !watching) {
            const float w = 240 * ui.k, y = ui.h * 0.62f;
            ui.label(ui.w / 2, y - 34 * ui.k, 0.48f, WHITE, tr("rats cannot swim"));
            ui.bar(ui.w / 2 - w / 2, y + 6 * ui.k, w, 14 * ui.k, me.breath, me.breath < 0.35f ? RED : glm::vec4(0.45f, 0.78f, 0.95f, 1));
        }
        if (me.knocked > 0) {
            const std::string flat = tr("Flattened!");
            renderer::renderer_ui_rotate(ui.r, {ui.w / 2, ui.h * 0.4f}, -0.06f);
            ui.outlined(ui.w / 2 - ui.width(1.5f, flat, Face::Poster) / 2, ui.h * 0.4f - 24 * ui.k, 1.5f, MUSTARD, INK, 3.5f * ui.k, flat);
            renderer::renderer_ui_rotate(ui.r, {0, 0}, 0.0f);
        }

        if (app->show_help && !s.bureau) {
            std::string help = tr("1. Small mixer (or cement truck): 1 cement, 2 sand, 2 gravel, 1 water\n"
                               "2. Start the drum, then fill buckets there. A truck pours from its chute\n"
                               "3. Mold: drop in rebar, then 2 buckets of concrete\n"
                               "4. Jump on it, open the steam, demold\n"
                               "5. Haul or crane it into a blue ghost. Molds roll, hang and ride along\n"
                               "6. Scoop mortar with a trowel and fling it at the yellow marks\n"
                               "Loads that crash into the building knock parts out, mortar or not.\n"
                               "Heavy things kill. F1 hides this   F5 respawn   Esc menu");
            if (!contract_of(s).lamps.empty()) {               // after the six steps
                size_t at = 0;
                for (int i = 0; i < 6 && at != std::string::npos; i++) at = help.find('\n', at + 1);
                if (at != std::string::npos) help.insert(at, std::string("\n") + tr("7. Hang lamps, pin cables along the walls or drill through, then the main switch. Power bites!"));
            }
            help_card(ui, with_keys(help));
        }
        if (app->mode == Mode::Hosting && !app->options.staged())
            ui.outlined(16 * ui.k, ui.h - 28 * ui.k, 0.42f, WHITE, faded(INK, 0.5f), 1.3f * ui.k,
                        net::portmap_status(&app->portmap).state == net::PortMapState::Searching ? tr("Asking the router to let friends in...") : tr("Esc: how friends join"), Face::Body);
    }

    void draw_waiting(engine::Engine* e, const char* text) {
        Ui ui(e);
        const float k = ui.k, cy = ui.h / 2;
        const std::vector<glm::vec2> all{{0, 0}, {ui.w, 0}, {ui.w, ui.h}, {0, ui.h}};
        ui.rect(0, 0, ui.w, ui.h, DARK_RED);
        ui.burst({ui.w / 2, cy - 60 * k}, 18, float(SDL_GetTicks() % 100000) * 0.00025f, faded(RED, 0.85f), all);
        ui.onion(ui.w / 2, cy - 60 * k, 64 * k, MUSTARD, INK);
        ui.ribbon(ui.w / 2, cy + 40 * k, 620 * k, 60 * k, CREAM, INK, 0.9f, text);
    }

    void open_settings(App* app, input::Input* in, Screen screen) {
        app->screen = screen;
        app->set_row = screen == Screen::Language ? int(language()) : 0;
        app->capturing = -1;
        app->sure = false;
        app->set_drag = -1;
        app->set_cursor = float(app->set_row);
        in->mouse_clicked = false;           // this click is used up, it must not hit what appears under it
    }

    void menu_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        if (input::action_pressed(in, ActMenu) && app->page != Page::Main) {
            if (app->page == Page::Slot) open_page(app, Page::Load, app->slot);
            else open_page(app, app->page == Page::Play ? Page::Main : Page::Play);
        }
        std::vector<MenuRow> rows = menu_rows(*app);
        const int count = int(rows.size()), before = app->menu_row;
        app->menu_row = std::min(app->menu_row, count - 1);
        if (input::action_pressed(in, ActUp)) app->menu_row = (app->menu_row + count - 1) % count;
        if (input::action_pressed(in, ActMenuDown)) app->menu_row = (app->menu_row + 1) % count;

        // a long list scrolls with the chosen row
        const int shown = std::min(count, app->page == Page::Load ? LISTED + 1 : 9);
        const float row_h = (shown <= 5 ? 50 : 41) * ui.k, left = POSTER_X * ui.k, top = ui.h * 0.43f, width = POSTER_W * ui.k;
        const int first = std::clamp(app->menu_row - shown / 2, 0, count - shown);
        const bool moved = in->mouse_x != app->last_mouse_x || in->mouse_y != app->last_mouse_y;
        app->last_mouse_x = in->mouse_x;
        app->last_mouse_y = in->mouse_y;
        int hover = -1;
        for (int i = 0; i < shown; i++)
            if (in->mouse_x >= left && in->mouse_x <= left + width && in->mouse_y >= top + float(i) * row_h && in->mouse_y < top + float(i + 1) * row_h) hover = first + i;
        // where the list scrolls, only a click moves the choice, or it would run away under the mouse
        if (hover >= 0 && (count == shown ? moved : in->mouse_clicked)) app->menu_row = hover;
        if (app->menu_row != before) app->sure = false;

        const MenuRow& row = rows[size_t(app->menu_row)];
        if (row.field) edit(in, row.field, row.limit);
        if (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover >= 0)) {
            app->message.clear();
            switch (row.act) {
                case Do::Open:
                    if (row.to == Page::New) app->new_name = suggest_name(app->saves);
                    open_page(app, row.to, row.to == Page::Load ? row.which : 0);
                    break;
                case Do::Continue: start_playthrough(app, e, app->saves[0].path, ""); return;
                case Do::Pick:
                    app->slot = row.which;
                    open_page(app, Page::Slot);
                    break;
                case Do::Resume: start_playthrough(app, e, app->saves[size_t(app->slot)].path, ""); return;
                case Do::Erase:
                    if (!app->sure) { app->sure = true; break; }
                    if (!delete_save(app->saves[size_t(app->slot)].path)) app->message = "Could not delete it.";
                    app->saves = list_saves(app->options);
                    open_page(app, app->saves.empty() ? Page::Play : Page::Load);
                    break;
                case Do::Begin:
                    if (app->new_name.find_first_not_of(' ') == std::string::npos) app->new_name = suggest_name(app->saves);
                    start_playthrough(app, e, "", app->new_name);
                    return;
                case Do::Connect: start_joining(app, e, app->options.address); return;
                case Do::Nearby: start_joining(app, e, net::to_text(app->finder.yards[size_t(row.which)].address, app->options.port)); return;
                case Do::Settings: open_settings(app, in, Screen::Settings); return;
                case Do::Quit: spaghetti::engine::engine_quit(e); return;
                case Do::Type: break;
            }
            rows = menu_rows(*app);
        }

        const float k = ui.k;
        const glm::vec2 sun(478 * k, ui.h * 0.2f);
        poster(ui, sun);
        ui.circle(sun.x, sun.y, 85 * k, INK);
        ui.circle(sun.x, sun.y, 81 * k, MUSTARD);
        ui.circle(sun.x, sun.y, 72 * k, DARK_RED);
        ui.onion(sun.x, sun.y + 8 * k, 46 * k, MUSTARD, INK);
        const glm::vec2 title(POSTER_X * k, ui.h * 0.2f);
        renderer::renderer_ui_rotate(ui.r, title, -0.06f);
        ui.outlined(title.x - 8 * k, title.y - 92 * k, 3.1f, CREAM, INK, 5 * k, "SOVIET");
        ui.outlined(title.x - 8 * k, title.y - 6 * k, 3.1f, MUSTARD, INK, 5 * k, "RATS");
        renderer::renderer_ui_rotate(ui.r, {0, 0}, 0.0f);
        ui.at(POSTER_X * k, ui.h * 0.38f, POSTER_W * k, 0.56f, CREAM, tr("Housing for the Soviet Onion. 2 to 4 comrades."));

        rows = menu_rows(*app);                          // as they are after what has just been done
        const int total = int(rows.size()), visible = std::min(total, app->page == Page::Load ? LISTED + 1 : 9);
        app->menu_row = std::min(app->menu_row, total - 1);
        const int from = std::clamp(app->menu_row - visible / 2, 0, total - visible);
        std::vector<std::string> names;
        for (int i = from; i < from + visible; i++) names.push_back(rows[size_t(i)].text);
        poster_rows(ui, names, app->menu_row - from, glide(app, &app->cursor, app->menu_row - from), left, top, width, (visible <= 5 ? 50 : 41) * k);
        if (from > 0) ui.at(left + width, top - 12 * k, width, 0.42f, MUSTARD, format(tr("%d more above"), from), Face::Body, Side::Right);
        if (from + visible < total) ui.at(left + width, top + float(visible) * 41 * k + 8 * k, width, 0.42f, MUSTARD, format(tr("%d more below"), total - from - visible), Face::Body, Side::Right);

        const MenuRow& chosen = rows[size_t(app->menu_row)];
        const int about = chosen.act == Do::Pick ? chosen.which : app->page == Page::Slot ? app->slot : chosen.act == Do::Continue ? 0 : -1;
        if (about >= 0 && about < int(app->saves.size())) save_card(ui, app->saves[size_t(about)]);
        ui.at(POSTER_X * k, ui.h - 30 * k, POSTER_W * k, 0.42f, faded(CREAM, 0.8f),
              chosen.field ? tr("Type to change it, Ctrl+V pastes   Enter confirm   Esc back") : tr("Up/Down choose   Enter confirm   Esc back"));
        if (!app->message.empty()) {
            const float room = ui.w - 740 * k, middle = 720 * k + room / 2;
            const std::string message = ui.wrap(tr(app->message), 0.55f, room - 70 * k);
            const float lines = 1.0f + float(std::count(message.begin(), message.end(), '\n')), mw = ui.width(0.55f, message) + 40 * k;
            ui.card(middle - mw / 2, 28 * k, mw, (lines * 18 + 24) * k);
            ui.text(middle - mw / 2 + 20 * k, 40 * k, 0.55f, RED, message);
        }
    }

    void pause_update(App* app, engine::Engine* e) {
        Ui ui(e);
        input::Input* in = &e->input;
        ui.rect(0, 0, ui.w, ui.h, SHADE);
        enum Choice { Back, Save, Bureau, CopyInternet, CopyLocal, SettingsScreen, Leave };
        std::vector<std::pair<Choice, std::string>> rows{{Back, tr("Back to work")}};
        Invite v;
        if (app->mode == Mode::Hosting) {
            v = invite(*app);
            if (!app->save_path.empty()) rows.push_back({Save, tr("Save")});
            if (!app->current.bureau) rows.push_back({Bureau, app->current.contract.done ? tr("Back to the bureau") : tr("Give up this contract: back to the bureau")});
            if (!v.internet.empty()) rows.push_back({CopyInternet, format(tr("Copy internet address:  %s"), v.internet.c_str())});
            if (!v.local.empty()) rows.push_back({CopyLocal, format(tr("Copy same-network address:  %s"), v.local.c_str())});
        }
        rows.push_back({SettingsScreen, tr("Settings")});
        rows.push_back({Leave, tr("Leave the yard")});
        const int count = int(rows.size());
        const float top = ui.h * 0.32f;
        const float k = ui.k;
        poster(ui, {POSTER_X * k + 480 * k, ui.h * 0.15f});
        ui.onion(POSTER_X * k + 466 * k, ui.h * 0.15f, 40 * k, MUSTARD, INK);
        const std::string title = tr("TEA BREAK");
        const float size = ui.fit(1.9f, 400 * k, title, Face::Poster);
        ui.outlined(POSTER_X * k, ui.h * 0.14f - 16 * size * k, size, CREAM, INK, 4 * k, title);
        ui.at(POSTER_X * k, ui.h * 0.24f, 400 * k, 0.54f, MUSTARD,
              app->mode == Mode::Hosting ? tr("(the others keep working)") : tr("(the work goes on without you)"));
        if (input::action_pressed(in, ActUp)) app->menu_row = (app->menu_row + count - 1) % count;
        if (input::action_pressed(in, ActMenuDown)) app->menu_row = (app->menu_row + 1) % count;
        app->menu_row = std::min(app->menu_row, count - 1);
        const float w = POSTER_W * k, h = 50 * k, x = POSTER_X * k;
        int hover = -1;
        for (int i = 0; i < count; i++) {
            const float y = top + float(i) * h;
            if (in->mouse_x >= x && in->mouse_x <= x + w && in->mouse_y >= y && in->mouse_y < y + h) {
                hover = i;
                app->menu_row = i;
            }
        }
        std::vector<std::string> names;
        for (const auto& row : rows) names.push_back(row.second);
        poster_rows(ui, names, app->menu_row, glide(app, &app->cursor, app->menu_row), x, top, w, h);
        float below = top + float(count) * h + 14 * k;
        if (!v.advice.empty()) below += ui.paragraph(x, below, w, 4, 0.48f, CREAM, v.advice) + 10 * k;
        if (!app->notice.empty()) ui.paragraph(x, below, w, 2, 0.48f, LIME, app->notice);
        if (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover >= 0)) {
            const Choice choice = rows[size_t(app->menu_row)].first;
            if (choice == CopyInternet || choice == CopyLocal) {
                app->notice = SDL_SetClipboardText((choice == CopyInternet ? v.internet : v.local).c_str())
                            ? tr("Copied. Friends paste it into the join row of the menu with Ctrl+V.") : tr("Could not copy it.");
            } else if (choice == Save) {
                app->notice = save_playthrough(app) ? tr("Saved. It also happens by itself every minute and when you leave.") : tr("Could not save. Is the disk full?");
            } else if (choice == SettingsScreen) {
                open_settings(app, in, Screen::Settings);
            } else if (choice == Back || choice == Bureau) {
                if (choice == Bureau) sim_load(app->sim.get(), BUREAU);
                app->paused = false;
                SDL_SetWindowRelativeMouseMode(renderer::renderer_window(&e->renderer), true);
            } else {
                leave_session(app, e, "");
            }
        }
    }

    namespace {
        // One line of a settings screen: a link or choice, or (bar) ten blocks to slide.
        struct SetRow {
            std::string name, what, value;
            int* bar = nullptr;
            int low = 0;                      // smallest value of the bar
            int unit = 10;                    // percent per block
            bool flips = false;               // left and right work like Enter
            enum Mark { None, Arrow, Chosen, Off, On, Pick, Press } mark = None;   // drawn at the right end; Pick and Press show the value
            std::string* field = nullptr;     // can be typed into
        };

        // Draws the rows with a Back row below and handles keys, gamepad and mouse. Returns the row that was
        // chosen (rows.size() = Back) or -1; *changed is the bar that has just been set.
        int settings_rows(App* app, engine::Engine* e, const char* title, const std::vector<SetRow>& rows, int* changed) {
            Ui ui(e);
            input::Input* in = &e->input;
            const int back = int(rows.size()), count = back + 1;
            const float top = ui.h * 0.21f, w = 760 * ui.k, x = ui.w / 2 - w / 2;
            const float h = std::min(56 * ui.k, (ui.h - top - 78 * ui.k) / float(count)), letters = std::min(0.62f, 0.62f * h / (38 * ui.k));      // many rows: smaller ones
            app->set_step = 1;
            const float bar_x = x + 400 * ui.k, bar_w = 260 * ui.k;
            *changed = -1;

            app->set_row = std::min(app->set_row, back);
            const bool waits = app->capturing >= 0;              // for a key: nothing else moves
            const int before = app->set_row;
            if (!waits && input::action_pressed(in, ActUp)) app->set_row = (app->set_row + count - 1) % count;
            if (!waits && input::action_pressed(in, ActMenuDown)) app->set_row = (app->set_row + 1) % count;
            const bool moved = in->mouse_x != app->last_mouse_x || in->mouse_y != app->last_mouse_y;
            app->last_mouse_x = in->mouse_x;
            app->last_mouse_y = in->mouse_y;
            const int under = int(std::floor((in->mouse_y - top) / h));
            const int hover = !waits && in->mouse_x >= x && in->mouse_x <= x + w && under >= 0 && under < count ? under : -1;
            if ((moved || in->mouse_clicked) && hover >= 0 && app->set_drag < 0) app->set_row = hover;

            if (app->set_row != before) app->sure = false;
            int chosen = -1;
            if (!waits) if (input::action_pressed(in, ActAccept) || (in->mouse_clicked && hover >= 0)) chosen = app->set_row;
            const int step = int(input::action_pressed(in, ActRight)) - int(input::action_pressed(in, ActLeft));
            if (app->set_row < back) {
                const SetRow& row = rows[size_t(app->set_row)];
                if (row.bar) {
                    chosen = -1;
                    const int wanted = std::clamp(*row.bar + step, row.low, 10);
                    if (wanted != *row.bar) { *row.bar = wanted; *changed = app->set_row; }
                } else if (row.flips && step) {
                    chosen = app->set_row;
                    app->set_step = step;
                } else if (row.field) {
                    edit(in, row.field, 15);
                }
            }
            // mouse: click into the bar, or hold and drag; it counts as changed when it is let go
            if (in->mouse_clicked && hover >= 0 && hover < back && rows[size_t(hover)].bar
                && in->mouse_x >= bar_x - 16 * ui.k && in->mouse_x <= bar_x + bar_w + 16 * ui.k) app->set_drag = hover;
            if (app->set_drag >= back) app->set_drag = -1;
            if (app->set_drag >= 0) {
                const SetRow& row = rows[size_t(app->set_drag)];
                *row.bar = std::clamp(int(std::lround((in->mouse_x - bar_x) / bar_w * 10.0f)), row.low, 10);
                if (!(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) {
                    *changed = app->set_drag;
                    app->set_drag = -1;
                }
            }

            const float k = ui.k, bar_h = h - 6 * k;
            ui.rect(0, 0, ui.w, ui.h, SHADE);
            ui.card(x - 16 * k, top - 34 * k, w + 32 * k, float(count) * h + 46 * k);
            ui.ribbon(ui.w / 2, top - 72 * k, 480 * k, 56 * k, RED, CREAM, 1.05f, title);
            for (int i = 1; i < count; i++) ui.rect(x + 8 * k, top + float(i) * h - 3.5f * k, w - 16 * k, k, faded(INK, 0.18f));
            const float at = top + glide(app, &app->set_cursor, app->set_row) * h;
            ui.box(x - 2.5f * k, at - 2.5f * k, w + 5 * k, bar_h + 5 * k, 7.5f * k, INK);
            ui.box(x, at, w, bar_h, 5 * k, RED);
            for (int i = 0; i < count; i++) {
                const float y = top + float(i) * h, middle = y + bar_h / 2;
                const bool on = app->set_row == i;
                const glm::vec4 ink = on ? CREAM : INK;
                if (i == back) {
                    ui.poly({{x + 28 * k, middle - 8 * k}, {x + 28 * k, middle + 8 * k}, {x + 16 * k, middle}}, ink);
                    ui.at(x + 40 * k, middle, 500 * k, letters, ink, tr("Back"), Face::Poster);
                    break;
                }
                const SetRow& row = rows[size_t(i)];
                const float room = (row.bar ? 366 : row.mark == SetRow::Pick || row.mark == SetRow::Press ? 440 : 560) * k;
                ui.at(x + 16 * k, middle - (row.what.empty() ? 0 : 9) * k, room, letters, ink, row.name, Face::Poster);
                if (!row.what.empty()) ui.at(x + 16 * k, middle + 13 * k, room, 0.42f, on ? CREAM : FADED, row.what);
                const float end = x + w - 18 * k;
                if (row.bar) {
                    for (int n = 0; n < 10; n++) {                       // blocks that grow, like a volume sign
                        const float bw = bar_w / 10 - 5 * k, bh = (12 + 1.6f * float(n)) * k, bx = bar_x + float(n) * bar_w / 10, by = middle + 14 * k - bh;
                        const bool lit = n < *row.bar;
                        if (lit) ui.box(bx - 1.5f * k, by - 1.5f * k, bw + 3 * k, bh + 3 * k, 3.5f * k, INK);
                        ui.box(bx, by, bw, bh, 2.5f * k, lit ? MUSTARD : faded(INK, on ? 0.35f : 0.16f));
                    }
                    ui.at(end, middle, end - bar_x - bar_w - 6 * k, 0.56f, ink, !row.value.empty() ? row.value : *row.bar ? format("%d%%", *row.bar * row.unit) : tr("off"), Face::Poster, Side::Right);
                } else if (row.mark == SetRow::Arrow) {
                    ui.poly({{end - 12 * k, middle - 8 * k}, {end, middle}, {end - 12 * k, middle + 8 * k}}, ink);
                } else if (row.mark == SetRow::Chosen) {
                    ui.star(end - 10 * k, middle, 12 * k, on ? MUSTARD : RED);
                } else if (row.mark == SetRow::Pick) {
                    ui.at(end, middle, 270 * k, 0.56f, ink, on && row.flips ? "< " + row.value + " >" : row.value, Face::Poster, Side::Right);
                } else if (row.mark == SetRow::Press) {
                    if (app->capturing == i) ui.at(end, middle, 270 * k, letters, MUSTARD, row.value, Face::Poster, Side::Right);
                    else ui.rich_at(end, middle, 270 * k, letters * 0.8f, ink, "[" + row.value + "]", Side::Right);
                } else if (row.mark != SetRow::None) {
                    const bool lit = row.mark == SetRow::On;
                    const float sw = 46 * k, sh = 22 * k, sx = end - sw, sy = middle - sh / 2;
                    ui.box(sx - 2 * k, sy - 2 * k, sw + 4 * k, sh + 4 * k, sh, INK);
                    ui.box(sx, sy, sw, sh, sh, lit ? GREEN : glm::vec4(0.6f, 0.54f, 0.47f, 1));
                    ui.circle(lit ? sx + sw - sh / 2 : sx + sh / 2, middle, sh / 2 - 2 * k, CREAM);
                    ui.at(sx - 14 * k, middle, 110 * k, 0.56f, ink, row.value, Face::Poster, Side::Right);
                }
            }
            ui.label(ui.w / 2, ui.h - 56 * k, 0.45f, WHITE, app->capturing >= 0 ? tr("Press the new key or mouse button   Esc keeps the old one") : tr("Up/Down choose   Left/Right change   or use the mouse   Esc back"));
            return chosen;
        }
    }

    // UI-02: settings with a screen of their own for every subject.
    void settings_update(App* app, engine::Engine* e) {
        Options& o = app->options;
        std::vector<SetRow> rows;
        int changed = -1, chosen = -1;
        const auto link = [&](const char* name, const std::string& what, SetRow::Mark mark) {
            SetRow r;
            r.name = name;
            r.what = what;
            r.mark = mark;
            rows.push_back(r);
        };
        const auto bar = [&](const char* name, const char* what, int* value, int low, int unit) {
            SetRow r;
            r.name = name;
            r.what = what;
            r.bar = value;
            r.low = low;
            r.unit = unit;
            rows.push_back(r);
        };
        const auto toggle = [&](const char* name, const char* what, bool on) {
            link(name, what, on ? SetRow::On : SetRow::Off);
            rows.back().flips = true;
            rows.back().value = on ? tr("on") : tr("off");
        };
        const auto pick = [&](const char* name, const char* what, const std::string& value) {
            link(name, what, SetRow::Pick);
            rows.back().flips = true;
            rows.back().value = value;
        };
        SDL_Window* window = renderer::renderer_window(&e->renderer);
        switch (app->screen) {
            case Screen::Settings: {
                const Screen screens[] = {Screen::Game, Screen::Picture, Screen::Sound, Screen::Controls, Screen::Language};
                link(tr("Game"), tr("your name, help, saved files"), SetRow::Arrow);
                link(tr("Picture"), tr("full screen, smooth edges, shadows, width of view"), SetRow::Arrow);
                link(tr("Sound"), tr("volume of engines, machines, surroundings..."), SetRow::Arrow);
                link(tr("Controls"), tr("mouse and keys"), SetRow::Arrow);
                link(tr("Language"), language_name(language()), SetRow::Arrow);
                link(app->sure ? tr("Really reset? Press again") : tr("Reset all settings"), tr("everything but name and language"), SetRow::None);
                chosen = settings_rows(app, e, tr("SETTINGS"), rows, &changed);
                if (chosen >= 0 && chosen < 5) {
                    open_settings(app, &e->input, screens[chosen]);
                    if (screens[chosen] == Screen::Game) SDL_StartTextInput(window);
                    return;
                }
                if (chosen == 5) {
                    if (app->sure) { settings_reset(&o); apply_settings(app, e); }
                    app->sure = !app->sure;
                }
                break;
            }
            case Screen::Game: {
                const bool blink = app->set_row == 0 && (SDL_GetTicks() / 500) % 2 == 0;
                link(tr("Your name"), tr("type to change it; others see it from the next visit on"), SetRow::Pick);
                rows[0].value = o.name + (blink ? "_" : "");
                rows[0].field = &o.name;
                toggle(tr("Help at the start"), tr("the card with the steps, F1 on the site"), o.help);
                link(tr("Open the userData folder"), user_folder(o), SetRow::Arrow);
                chosen = settings_rows(app, e, tr("GAME"), rows, &changed);
                if (chosen == 1) app->show_help = o.help = !o.help;
                if (chosen == 2 && !o.hidden()) SDL_OpenURL(("file://" + user_folder(o)).c_str());
                break;
            }
            case Screen::Picture: {
                const char* const shadows[SHADOW_STEPS] = {tr("off"), tr("low"), tr("medium"), tr("high")};
                const int most = renderer::renderer_max_samples(&e->renderer), samples = std::min(o.samples, most);
                toggle(tr("Full screen"), "", o.fullscreen);
                toggle(tr("Wait for the screen"), tr("no torn pictures (vertical sync)"), o.vsync);
                pick(tr("Smooth edges"), tr("anti-aliasing; more costs more"), samples > 1 ? format("%dx", samples) : std::string(tr("off")));
                pick(tr("Shadows"), "", shadows[o.shadows]);
                toggle(tr("Ink outlines"), "", o.outlines);
                bar(tr("Width of view"), "", &o.view_width, 1, 0);
                rows.back().value = format("%d\u00b0", int(view_degrees(o.view_width)));
                chosen = settings_rows(app, e, tr("PICTURE"), rows, &changed);
                if (chosen == 0) o.fullscreen = !o.fullscreen;
                if (chosen == 1) o.vsync = !o.vsync;
                if (chosen == 2) o.samples = app->set_step > 0 ? (samples >= most ? 1 : samples * 2) : (samples <= 1 ? most : samples / 2);
                if (chosen == 3) o.shadows = (o.shadows + app->set_step + SHADOW_STEPS) % SHADOW_STEPS;
                if (chosen == 4) o.outlines = !o.outlines;
                if ((chosen >= 0 && chosen < 5) || changed >= 0 || app->set_drag >= 0) apply_settings(app, e);
                break;
            }
            case Screen::Sound:                          // UI-01
                bar(tr("Everything"), "", &o.volume[VolEverything], 0, 10);
                bar(tr("Engines"), tr("motors, tyres, tracks, brakes"), &o.volume[VolEngines], 0, 10);
                bar(tr("Machines"), tr("drum, hydraulics, steam, digging"), &o.volume[VolMachines], 0, 10);
                bar(tr("Signals"), tr("horn, reversing beep, bell, fanfare"), &o.volume[VolSignals], 0, 10);
                bar(tr("Rats and things"), tr("jumps, thuds, pouring, squeaks"), &o.volume[VolEffects], 0, 10);
                bar(tr("Surroundings"), tr("wind and birds"), &o.volume[VolSurroundings], 0, 10);
                chosen = settings_rows(app, e, tr("SOUND"), rows, &changed);
                if (changed >= 0) preview_volume(app, Volume(changed));
                break;
            case Screen::Language:                       // UI-03: every language is written in itself
                for (int i = 0; i < int(Lang::Count); i++) link(language_name(Lang(i)), "", Lang(i) == language() ? SetRow::Chosen : SetRow::None);
                chosen = settings_rows(app, e, tr("LANGUAGE"), rows, &changed);
                if (chosen >= 0 && chosen < int(Lang::Count)) {
                    set_language(Lang(chosen));
                    apply_settings(app, e);              // the names of the mouse buttons
                    save_settings(app);
                }
                break;
            case Screen::Controls:
                bar(tr("Mouse speed"), "", &o.mouse, 1, 20);
                toggle(tr("Invert up and down"), "", o.invert);
                link(tr("Keys"), tr("choose your own"), SetRow::Arrow);
                chosen = settings_rows(app, e, tr("CONTROLS"), rows, &changed);
                if (chosen == 1) o.invert = !o.invert;
                if (chosen == KEYS_ROW) { open_settings(app, &e->input, Screen::Keys); return; }
                break;
            case Screen::Keys: {                         // UI-05
                if (app->capturing >= 0) {
                    const input::Source now = e->input.newest;
                    const bool escape = now.type == input::SourceType::Key && now.code == SDL_SCANCODE_ESCAPE;
                    if (now.type != input::SourceType::None) {
                        if (!escape) { rebind(&o, app->capturing, now); apply_settings(app, e); }
                        app->capturing = -1;
                        for (input::ActionState& a : e->input.actions) a.pressed = false;      // this press is used up
                        e->input.mouse_clicked = false;
                    }
                }
                for (int i = 0; i < KeyCount; i++) {
                    link(tr(key_info(i).name), "", SetRow::Press);
                    rows.back().value = app->capturing == i ? std::string(tr("press a key...")) : source_name(o.keys[i]);
                }
                chosen = settings_rows(app, e, tr("KEYS"), rows, &changed);
                if (chosen >= 0 && chosen < KeyCount) app->capturing = chosen;
                break;
            }
            default: return;
        }
        if (chosen == int(rows.size())) settings_back(app, e);
    }
}
