// ELE: electricity. Lamps are hung under the ceilings and joined to the mains with cables that are dragged along by paw,
// around every corner, pinned to walls and led through drilled canals. Whoever holds the end of a cable while there is power on it is told so by the cable.
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "sim_internal.hpp"

namespace rats {
    using namespace tune;

    PowerPlace power_place(const Contract& c) {
        // west of the foundation, facing away from the building; the stairs are at the other end
        const float half = c.pads.empty() ? (c.rooms > 2 ? 5.09f : 3.74f) : float(c.rooms) * PANEL_PITCH / 2 + 0.78f;
        PowerPlace p;
        p.post = c.site + glm::vec3(-half - 0.55f, 0.0f, 0.0f);
        p.drum = p.post + glm::vec3(0.0f, 0.0f, 1.1f);
        p.crate = p.post - glm::vec3(0.0f, 0.0f, 1.1f);
        p.yaw = -glm::half_pi<float>();
        return p;
    }

    glm::vec3 lamp_spot(const Contract& c, int lamp) {
        return c.slots[size_t(c.lamps[size_t(lamp)])].pos - glm::vec3(0.0f, SLAB_T / 2 + LAMP_DROP, 0.0f);
    }

    bool lamp_open(const GameState& s, int lamp) {
        const size_t slab = size_t(contract_of(s).lamps[size_t(lamp)]);
        return !lamp_hung(s, lamp) && slab < s.slots.size() && s.slots[slab].prop;
    }

    glm::vec3 socket_at(const GameState& s, int end) {
        const Contract& c = contract_of(s);
        return end >= 0 && end < int(c.lamps.size()) ? lamp_spot(c, end) : power_place(c).drum + glm::vec3(0.0f, 0.95f, 0.0f);
    }

    bool joined(const GameState& s, int a, int b) {
        // bit 0 is the mains, bit i + 1 lamp i
        uint32_t reached = 1u << (a + 1);
        for (bool more = true; more;) {
            more = false;
            for (const Cable& c : s.power.cables) {
                if (c.to == LOOSE) continue;
                const uint32_t ends = 1u << (c.from + 1) | 1u << (c.to + 1);
                if ((reached & ends) && (reached & ends) != ends) { reached |= ends; more = true; }
            }
        }
        return reached >> (b + 1) & 1;
    }

    bool lamp_lit(const GameState& s, int lamp) { return s.power.on && lamp_hung(s, lamp) && joined(s, MAINS, lamp); }

    int lamps_lit(const GameState& s) {
        int n = 0;
        for (int i = 0; i < int(contract_of(s).lamps.size()); i++) n += lamp_lit(s, i);
        return n;
    }

    const Cable* cable_of(const GameState& s, uint16_t plug) {
        for (const Cable& c : s.power.cables) if (plug && c.plug == plug) return &c;
        return nullptr;
    }

    bool live(const GameState& s, const Cable& c) { return s.power.on && joined(s, MAINS, c.from); }

    bool can_plug(const GameState& s, const Cable& c, int end) {
        return (end == MAINS || lamp_hung(s, end)) && !joined(s, c.from, end);
    }

    std::vector<glm::vec3> cable_path(const GameState& s, const Cable& c) {
        std::vector<glm::vec3> out = {socket_at(s, c.from)};
        for (const Bend& b : c.bends) out.push_back(b.pos);
        const Prop* plug = find_prop(s, c.plug);
        if (c.to != LOOSE) out.push_back(socket_at(s, c.to));
        else if (plug) out.push_back(plug->pos + plug->rot * PLUG_TAIL);
        return out;
    }

    float cable_left(const GameState& s, const Cable& c) {
        float used = 0.0f;
        const std::vector<glm::vec3> path = cable_path(s, c);
        for (size_t i = 1; i < path.size(); i++) used += glm::distance(path[i - 1], path[i]);
        return std::max(0.0f, CABLE_LENGTH - used);
    }

    int cable_at(const GameState& s, int lamp) {
        int found = -1;
        for (int i = 0; i < int(s.power.cables.size()); i++) {
            const Cable& c = s.power.cables[size_t(i)];
            if (c.to == LOOSE || (c.to != lamp && c.from != lamp)) continue;
            if (found < 0 || c.to == lamp) found = i;              // rather the one that leads here
        }
        return found;
    }

    glm::vec3 drill_spot(const Contract& c) { return power_place(c).crate + glm::vec3(0.0f, 0.15f, -0.85f); }

    namespace {
        bool ray_static(physics::World* w, glm::vec3 from, glm::vec3 dir, float reach, float* distance) {
            for (float at = 0.0f; at < reach;) {
                physics::RayHit hit{};
                if (!physics::world_raycast(w, from + dir * at, dir, reach - at, &hit)) return false;
                if (hit.user == STATIC_USER) { *distance = at + hit.distance; return true; }
                at += hit.distance + 0.05f;
            }
            return false;
        }
        int thin(const Prop& panel) { return is_slab(panel.kind) ? 1 : 2; }
        float half_thick(const Prop& panel) { return is_slab(panel.kind) ? SLAB_T / 2 : PANEL_T / 2; }
    }

    bool aimed_surface(physics::World* w, const Player& p, float reach, glm::vec3* pos, glm::vec3* normal) {
        const glm::vec3 eye = eye_of(p), dir = look_dir(p.yaw, p.pitch);
        const glm::vec3 side = glm::normalize(glm::cross(dir, std::fabs(dir.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0))), up = glm::cross(side, dir);
        float d[3];
        if (!w->impl || !ray_static(w, eye, dir, reach, &d[0])) return false;
        *normal = -dir;
        const glm::vec3 at = eye + dir * d[0];
        if (ray_static(w, eye + side * 0.02f, dir, reach + 0.3f, &d[1]) && ray_static(w, eye + up * 0.02f, dir, reach + 0.3f, &d[2])) {
            const glm::vec3 n = glm::cross(side * 0.02f + dir * (d[1] - d[0]), up * 0.02f + dir * (d[2] - d[0]));
            if (glm::length(n) > 1e-8f) *normal = glm::normalize(glm::dot(n, dir) > 0.0f ? -n : n);
        }
        *pos = at + *normal * PIN_LIFT;
        return true;
    }

    glm::vec3 canal_axis(const Prop& panel) {
        glm::vec3 a(0.0f);
        a[thin(panel)] = 1.0f;
        return panel.rot * a;
    }
    glm::vec3 canal_end(const Prop& panel, const Canal& canal, int side) {
        return panel.pos + panel.rot * canal.at + canal_axis(panel) * ((side ? 1.0f : -1.0f) * (half_thick(panel) + PIN_LIFT));
    }
    int canal_side(const Prop& panel, glm::vec3 eye) { return glm::dot(eye - panel.pos, canal_axis(panel)) > 0.0f ? 1 : 0; }

    bool aimed_canal(const GameState& s, int player, Canal* out) {
        const Player& p = s.players[player];
        const glm::vec3 eye = eye_of(p), dir = look_dir(p.yaw, p.pitch);
        const Prop* panel = nullptr;
        float best = DRILL_REACH;
        for (const Prop& q : s.props) {
            if (!(q.flags & PropSlotted) || glm::distance(q.pos, eye) > DRILL_REACH + PANEL_PITCH + 0.5f) continue;
            const glm::quat inv = glm::inverse(q.rot);
            const float d = ray_boxes(prop_shape(q.kind), inv * (eye - q.pos), inv * dir, best);
            if (d >= 0.0f) { best = d; panel = &q; }
        }
        if (!panel || panel->kind == Kind::PanelStairs) return false;
        out->panel = panel->id;
        out->at = glm::inverse(panel->rot) * (eye + dir * best - panel->pos);
        const int axis = thin(*panel);
        out->at[axis] = 0.0f;
        // concrete all around it, not the edge of a window
        bool solid = false;
        for (const physics::BoxPart& b : prop_shape(panel->kind)) {
            bool in = true;
            for (int k = 0; k < 3; k++) if (k != axis) in = in && std::fabs(out->at[k] - b.center[k]) < b.half[k] - 0.07f;
            solid = solid || in;
        }
        if (!solid) return false;
        for (const Canal& other : s.power.canals) if (other.panel == panel->id && glm::distance(other.at, out->at) < 0.2f) return false;
        // and nothing right behind it that the drill would run into
        const glm::vec3 behind = canal_end(*panel, *out, 1 - canal_side(*panel, eye));
        for (const Prop& q : s.props)
            if (&q != panel && (q.flags & PropSlotted) && glm::distance(q.pos, behind) < PANEL_PITCH + 1.0f && glm::distance(closest_point(q, behind), behind) < 0.05f) return false;
        return behind.y > contract_of(s).site.y + yard::FOUNDATION_TOP;
    }
}

namespace rats::detail {
    using namespace tune;

    namespace {
        // Whether nothing that is built or grown stands between two points. Rats, sacks and trucks do not count.
        bool in_sight(Sim* sim, glm::vec3 a, glm::vec3 b, uint32_t ignore) {
            const float far = glm::distance(a, b);
            if (far < 0.02f) return true;
            const glm::vec3 dir = (b - a) / far;
            for (float at = 0.0f; at < far;) {
                physics::RayHit hit{};
                if (!physics::world_raycast(&sim->world, a + dir * at, dir, far - at, &hit, ignore)) return true;
                if (hit.user == STATIC_USER) return false;
                at += hit.distance + 0.1f;                      // a step into whatever it is, and on
            }
            return true;
        }

        Cable* cable_with(Sim* sim, uint16_t plug) { return const_cast<Cable*>(cable_of(sim->state, plug)); }

        void erase_cable(Sim* sim, uint16_t plug) {
            sim_remove_prop(sim, plug);
            std::erase_if(sim->state.power.cables, [plug](const Cable& c) { return c.plug == plug; });
        }

        // A lamp whose ceiling came down: it falls, and so do the ends of the cables that were in it.
        void lamp_falls(Sim* sim, int lamp) {
            Power& power = sim->state.power;
            const glm::vec3 at = lamp_spot(contract_of(sim->state), lamp);
            power.hung &= uint16_t(~(1u << lamp));
            for (size_t i = 0; i < power.cables.size();) {
                Cable& c = power.cables[i];
                if (c.from == lamp && c.to == LOOSE) { const uint16_t plug = c.plug; erase_cable(sim, plug); continue; }
                if (c.from == lamp || c.to == lamp) {
                    if (c.from == lamp) {
                        c.from = c.to;
                        std::reverse(c.bends.begin(), c.bends.end());
                    }
                    c.to = LOOSE;
                    c.seen = at;
                    c.plug = sim_spawn_prop(sim, Kind::Plug, at);
                }
                i++;
            }
            sim_spawn_prop(sim, Kind::Lamp, at);
            emit(sim, Sound::Clunk, at);
        }

        // How many bends at the start stay as they are: up to the last pin or canal.
        size_t fixed_bends(const Cable& c) {
            size_t n = c.bends.size();
            while (n > 0 && c.bends[n - 1].kind == BendKind::Auto) n--;
            return n;
        }

        // Pulls the part behind the last pin tight between there and `end`: bends slide towards the straight line until
        // the corner they go round holds them, and those that hold nothing are gone.
        void tighten(Sim* sim, Cable& c, glm::vec3 end, uint32_t own) {
            const size_t first = fixed_bends(c);
            const auto at = [&](size_t i) { return i >= c.bends.size() ? end : c.bends[i].pos; };
            for (size_t i = first; i < c.bends.size();) {
                const glm::vec3 before = i ? c.bends[i - 1].pos : socket_at(sim->state, c.from), after = at(i + 1), here = c.bends[i].pos;
                if (in_sight(sim, before, after, own)) { c.bends.erase(c.bends.begin() + long(i)); continue; }
                const glm::vec3 way = after - before;
                const glm::vec3 straight = before + way * glm::clamp(glm::dot(here - before, way) / std::max(1e-6f, glm::dot(way, way)), 0.0f, 1.0f);
                for (const float step : {0.5f, 0.1f}) {
                    const glm::vec3 to = glm::mix(here, straight, step);
                    if (glm::distance(here, to) < 0.004f || !in_sight(sim, here, to, own) || !in_sight(sim, before, to, own) || !in_sight(sim, to, after, own)) continue;
                    c.bends[i].pos = to;
                    break;
                }
                i++;
            }
        }

        // ELE-04: lays the cable round corners behind the plug, and picks it up again on the way back.
        void lay(Sim* sim, Cable& c) {
            const Prop* plug = find_prop(sim->state, c.plug);
            if (!plug) return;
            const glm::vec3 end = plug->pos + plug->rot * PLUG_TAIL, last = c.bends.empty() ? socket_at(sim->state, c.from) : c.bends.back().pos;
            const uint32_t own = sim->bodies[plug->id].handle;
            if (in_sight(sim, last, end, own)) c.seen = end;
            else if (c.bends.size() < size_t(CABLE_BENDS) && glm::distance(c.seen, last) > 0.05f) c.bends.push_back({c.seen});
            tighten(sim, c, end, own);
        }

        // Fixes the end of what is laid so far at a point: a pin, a canal, a lamp.
        void lead_to(Sim* sim, Cable& c, glm::vec3 at) {
            const Prop* plug = find_prop(sim->state, c.plug);
            if (!plug) return;
            const uint32_t own = sim->bodies[plug->id].handle;
            const glm::vec3 last = c.bends.empty() ? socket_at(sim->state, c.from) : c.bends.back().pos;
            if (!in_sight(sim, last, at, own) && c.bends.size() < size_t(CABLE_BENDS)) c.bends.push_back({plug->pos + plug->rot * PLUG_TAIL});
            for (int i = 0; i < 12; i++) tighten(sim, c, at, own);
        }

        float laid(const GameState& s, const Cable& c) {
            float sum = 0.0f;
            glm::vec3 from = socket_at(s, c.from);
            for (const Bend& b : c.bends) { sum += glm::distance(from, b.pos); from = b.pos; }
            return sum;
        }

        void connect(Sim* sim, uint16_t plug, int end) {
            Cable* c = cable_with(sim, plug);
            if (!c) return;
            const glm::vec3 at = socket_at(sim->state, end);
            lead_to(sim, *c, at);
            c->to = int8_t(end);
            c->plug = 0;
            sim_remove_prop(sim, plug);
            emit(sim, Sound::Click, at);
            if (sim->state.power.on && joined(sim->state, MAINS, end)) emit(sim, Sound::Ding, at);
        }

        // Room for one more loose end. The oldest one nobody holds makes it, wherever it got to.
        bool room_for_end(Sim* sim) {
            GameState& s = sim->state;
            int loose = 0;
            uint16_t forgotten = 0;
            for (const Cable& c : s.power.cables) {
                if (c.to != LOOSE) continue;
                loose++;
                const Prop* plug = find_prop(s, c.plug);
                if (!forgotten && plug && !(plug->flags & PropHeld)) forgotten = c.plug;
            }
            if (loose < LOOSE_CABLES) return true;
            if (forgotten) erase_cable(sim, forgotten);
            return forgotten != 0;
        }

        uint16_t plug_for(Sim* sim, const Player& p) {
            return sim_spawn_prop(sim, Kind::Plug, eye_of(p) + forward_of(p.yaw) * 0.25f, yaw_quat(p.yaw));
        }

        // Leaves the plug sticking out of a canal until somebody takes it.
        void stick_out(Sim* sim, uint16_t id, glm::vec3 at, glm::vec3 out) {
            for (int i = 0; i < MAX_PLAYERS; i++) if (sim->state.players[i].held == id) release(sim, i, false);
            const glm::vec3 up = std::fabs(out.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
            sim_move_prop(sim, id, at + out * PLUG_TAIL.z, glm::quatLookAt(out, up));
            Prop* plug = find_prop(sim->state, id);
            plug->flags |= PropHung;
            rebuild_body(sim, *plug);
        }

        // Back out of the canal the cable went through last; `side` is the one its end is on.
        void draw_back(Sim* sim, Cable& c) {
            c.bends.resize(fixed_bends(c));
            const glm::vec3 exit = c.bends.back().pos, entry = c.bends[c.bends.size() - 2].pos;
            c.bends.resize(c.bends.size() - 2);
            c.seen = entry;
            emit(sim, Sound::Click, entry);
            stick_out(sim, c.plug, entry, glm::normalize(entry - exit));
        }
        bool in_canal(const Cable& c) {
            const size_t n = fixed_bends(c);
            return n > 1 && c.bends[n - 1].kind == BendKind::Canal && c.bends[n - 2].kind == BendKind::Canal;
        }

        // Pins and canals go down with their panel; what is left of the cable hangs where it can.
        void panels_lost(Sim* sim) {
            GameState& s = sim->state;
            const auto stands = [&](uint16_t id) { const Prop* p = find_prop(s, id); return p && (p->flags & PropSlotted); };
            for (Cable& c : s.power.cables) {
                std::erase_if(c.bends, [&](const Bend& b) { return b.on && !stands(b.on); });
                Prop* plug = find_prop(s, c.plug);
                if (!plug || !(plug->flags & PropHung) || in_canal(c)) continue;
                plug->flags &= uint8_t(~PropHung);
                rebuild_body(sim, *plug);
            }
            std::erase_if(s.power.canals, [&](const Canal& c) { return !find_prop(s, c.panel); });
        }
    }

    void cable_take(Sim* sim, int player, int from) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        if (!room_for_end(sim)) { emit(sim, Sound::Buzzer, p.pos); return; }
        Cable c;
        c.from = int8_t(from);
        c.plug = plug_for(sim, p);
        c.seen = socket_at(s, from);
        s.power.cables.push_back(c);
        grab(sim, player, c.plug, PLUG_TAIL);
    }

    void cable_pin(Sim* sim, int player) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        Cable* c = cable_with(sim, p.held);
        Bend pin;
        pin.kind = BendKind::Pinned;
        if (!c) return;
        const Cable before = *c;
        if (!aimed_surface(&sim->world, p, PIN_REACH, &pin.pos, &pin.normal)) { emit(sim, Sound::Buzzer, p.pos); return; }
        const glm::vec3 wall = pin.pos - pin.normal * PIN_LIFT;
        for (const Prop& q : s.props) if ((q.flags & PropSlotted) && glm::distance(q.pos, wall) < PANEL_PITCH + 1.0f && glm::distance(closest_point(q, wall), wall) < 0.04f) pin.on = q.id;
        lead_to(sim, *c, pin.pos);
        c->bends.push_back(pin);
        if (c->bends.size() > size_t(CABLE_BENDS) || laid(s, *c) > CABLE_LENGTH) { *c = before; emit(sim, Sound::Buzzer, p.pos); return; }
        c->seen = pin.pos;
        emit(sim, Sound::Tamp, pin.pos);
    }

    void cable_unpin(Sim* sim, int player) {
        const Player& p = sim->state.players[player];
        Cable* c = cable_with(sim, p.held);
        if (!c) return;
        const size_t n = fixed_bends(*c);
        if (!n || (in_canal(*c) && glm::distance(c->bends[n - 1].pos, eye_of(p)) > PIN_REACH)) { emit(sim, Sound::Buzzer, p.pos); return; }
        if (in_canal(*c)) { draw_back(sim, *c); return; }
        // the bends stay for now: tightening sorts out which of them still hold something
        c->bends[n - 1].kind = BendKind::Auto;
        emit(sim, Sound::Click, c->bends[n - 1].pos);
    }

    void cable_unplug(Sim* sim, int player, int lamp) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        if (cable_at(s, lamp) < 0) return;
        if (!room_for_end(sim)) { emit(sim, Sound::Buzzer, p.pos); return; }
        Cable& c = s.power.cables[size_t(cable_at(s, lamp))];
        if (c.to != lamp) {
            c.from = c.to;
            std::reverse(c.bends.begin(), c.bends.end());
        }
        c.to = LOOSE;
        c.plug = plug_for(sim, p);
        c.seen = socket_at(s, lamp);
        emit(sim, Sound::Click, c.seen);
        grab(sim, player, c.plug, PLUG_TAIL);
    }

    void cable_feed(Sim* sim, int player, int canal) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        Cable* c = cable_with(sim, p.held);
        if (!c || canal < 0 || canal >= int(s.power.canals.size())) return;
        const Prop* panel = find_prop(s, s.power.canals[size_t(canal)].panel);
        if (!panel) return;
        const int side = canal_side(*panel, eye_of(p));
        const glm::vec3 entry = canal_end(*panel, s.power.canals[size_t(canal)], side), exit = canal_end(*panel, s.power.canals[size_t(canal)], 1 - side);
        if (in_canal(*c) && glm::distance(c->bends[fixed_bends(*c) - 1].pos, entry) < 0.02f) { draw_back(sim, *c); return; }
        const Cable before = *c;
        lead_to(sim, *c, entry);
        c->bends.push_back({entry, BendKind::Canal, panel->id});
        c->bends.push_back({exit, BendKind::Canal, panel->id});
        if (c->bends.size() > size_t(CABLE_BENDS) || laid(s, *c) > CABLE_LENGTH - 0.3f) { *c = before; emit(sim, Sound::Buzzer, p.pos); return; }
        c->seen = exit;
        emit(sim, Sound::Click, exit);
        stick_out(sim, c->plug, exit, glm::normalize(exit - entry));
    }

    // ELE-10: called for every step a rat keeps the drill running.
    bool drill_run(Sim* sim, int player) {
        GameState& s = sim->state;
        Prop* drill = find_prop(s, s.players[player].held);
        Canal canal;
        if (!drill || drill->kind != Kind::Drill || !aimed_canal(s, player, &canal)) return false;
        drill->quality += DT / DRILL_SECONDS;
        if (drill->quality < 1.0f) return true;
        drill->quality = 0.0f;
        if (s.power.canals.size() >= size_t(MAX_CANALS)) {        // filled in again: the oldest without a cable
            const auto used = [&](const Canal& k) {
                const glm::vec3 at = canal_end(*find_prop(s, k.panel), k, 0);
                for (const Cable& c : s.power.cables) for (const Bend& b : c.bends) if (glm::distance(b.pos, at) < 0.02f) return true;
                return false;
            };
            const auto old = std::find_if_not(s.power.canals.begin(), s.power.canals.end(), used);
            if (old == s.power.canals.end()) { emit(sim, Sound::Buzzer, drill->pos); return false; }
            s.power.canals.erase(old);
        }
        s.power.canals.push_back(canal);
        emit(sim, Sound::Clunk, drill->pos);
        return false;
    }

    void cable_use(Sim* sim, int player, int end) {
        const uint16_t plug = sim->state.players[player].held;
        const Cable* c = cable_of(sim->state, plug);
        if (!c) return;
        if (can_plug(sim->state, *c, end)) { connect(sim, plug, end); return; }
        emit(sim, Sound::Clunk, socket_at(sim->state, end));      // back onto the drum
        erase_cable(sim, plug);
    }

    void power_switch(Sim* sim) {
        GameState& s = sim->state;
        s.power.on = !s.power.on;
        emit(sim, Sound::Clunk, power_place(contract_of(s)).post);
        if (lamps_lit(s)) emit(sim, Sound::Ding, contract_of(s).site);
    }

    bool cable_pull(const Sim* sim, const Prop& plug, glm::vec3* anchor, float* length) {
        const Cable* c = cable_of(sim->state, plug.id);
        if (!c || c->to != LOOSE) return false;
        if (plug.flags & PropHung) return false;
        *anchor = c->bends.empty() ? socket_at(sim->state, c->from) : c->bends.back().pos;
        const float last = glm::distance(*anchor, plug.pos + plug.rot * PLUG_TAIL), left = cable_left(sim->state, *c);
        *length = std::max(0.3f, last + left);
        if (left <= 0.0f) *length = std::max(0.3f, CABLE_LENGTH - laid(sim->state, *c));       // pulled too far: what the bends before use up counts
        return left < 0.5f;
    }

    void power_tick(Sim* sim) {
        GameState& s = sim->state;
        const Contract& contract = contract_of(s);
        const int lamps = int(contract.lamps.size());
        if (!lamps) return;

        for (int i = 0; i < lamps; i++)
            if (lamp_hung(s, i) && !s.slots[size_t(contract.lamps[size_t(i)])].prop) lamp_falls(sim, i);
        // ELE-02: a lamp let go of close to its place clicks in, thrown ones as well
        for (int i = 0; i < lamps; i++) {
            if (!lamp_open(s, i)) continue;
            for (const Prop& p : s.props) {
                if (p.kind != Kind::Lamp || (p.flags & (PropHeld | PropOnCrane)) || glm::distance(p.pos, lamp_spot(contract, i)) > LAMP_SNAP) continue;
                s.power.hung |= uint16_t(1u << i);
                emit(sim, Sound::Click, p.pos);
                sim_remove_prop(sim, p.id);
                break;
            }
        }

        panels_lost(sim);
        // the plug went into the river or the scrap
        std::erase_if(s.power.cables, [&](const Cable& c) { return c.to == LOOSE && !find_prop(s, c.plug); });
        for (size_t i = 0; i < s.power.cables.size(); i++) {
            if (s.power.cables[i].to != LOOSE) continue;
            lay(sim, s.power.cables[i]);
            // ELE-03: a loose plug that lands beside a lamp finds the socket by itself
            const Prop* plug = find_prop(s, s.power.cables[i].plug);
            if (plug->flags & (PropHeld | PropOnCrane)) continue;
            for (int k = 0; k < lamps; k++)
                if (can_plug(s, s.power.cables[i], k) && glm::distance(plug->pos, lamp_spot(contract, k)) < PLUG_SNAP) { connect(sim, plug->id, k); break; }
        }

        // ELE-05
        for (int i = 0; i < MAX_PLAYERS; i++) {
            const Player& p = s.players[i];
            const Cable* c = p.active ? cable_of(s, p.held) : nullptr;
            if (!c || !live(s, *c)) continue;
            emit(sim, Sound::Zap, p.pos);
            knock(sim, i);
        }
    }
}
