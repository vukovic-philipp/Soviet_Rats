// ELE: electricity. Lamps are hung under the ceilings and joined to the mains with cables that are dragged along by paw,
// around every corner. Whoever holds the end of a cable while there is power on it is told so by the cable.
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
        out.insert(out.end(), c.bends.begin(), c.bends.end());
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

        // ELE-04: lays the cable round corners behind the plug, and picks it up again on the way back.
        void lay(Sim* sim, Cable& c) {
            const Prop* plug = find_prop(sim->state, c.plug);
            if (!plug) return;
            const glm::vec3 end = plug->pos + plug->rot * PLUG_TAIL;
            const uint32_t own = sim->bodies[plug->id].handle;
            const auto anchor = [&](int back) {
                const int i = int(c.bends.size()) - 1 - back;
                return i >= 0 ? c.bends[size_t(i)] : socket_at(sim->state, c.from);
            };
            if (in_sight(sim, anchor(0), end, own)) {
                while (!c.bends.empty() && in_sight(sim, anchor(1), end, own)) c.bends.pop_back();
                c.seen = end;
            } else if (c.bends.size() < size_t(CABLE_BENDS) && glm::distance(c.seen, anchor(0)) > 0.1f) {
                c.bends.push_back(c.seen);
            }
        }

        void connect(Sim* sim, uint16_t plug, int end) {
            Cable* c = cable_with(sim, plug);
            if (!c) return;
            const Prop* prop = find_prop(sim->state, plug);
            const glm::vec3 last = c->bends.empty() ? socket_at(sim->state, c->from) : c->bends.back(), at = socket_at(sim->state, end);
            if (prop && c->bends.size() < size_t(CABLE_BENDS) && !in_sight(sim, last, at, sim->bodies[plug].handle)) c->bends.push_back(prop->pos);
            c->to = int8_t(end);
            c->plug = 0;
            sim_remove_prop(sim, plug);
            emit(sim, Sound::Click, at);
            if (sim->state.power.on && joined(sim->state, MAINS, end)) emit(sim, Sound::Ding, at);
        }
    }

    void cable_take(Sim* sim, int player, int from) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        int loose = 0;
        uint16_t forgotten = 0;                                  // the oldest one nobody holds makes room, wherever it got to
        for (const Cable& c : s.power.cables) {
            if (c.to != LOOSE) continue;
            loose++;
            const Prop* plug = find_prop(s, c.plug);
            if (!forgotten && plug && !(plug->flags & PropHeld)) forgotten = c.plug;
        }
        if (loose >= LOOSE_CABLES && forgotten) erase_cable(sim, forgotten);
        else if (loose >= LOOSE_CABLES) { emit(sim, Sound::Buzzer, p.pos); return; }
        Cable c;
        c.from = int8_t(from);
        c.plug = sim_spawn_prop(sim, Kind::Plug, eye_of(p) + forward_of(p.yaw) * 0.25f, yaw_quat(p.yaw));
        c.seen = socket_at(s, from);
        s.power.cables.push_back(c);
        grab(sim, player, c.plug, PLUG_TAIL);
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
        *anchor = c->bends.empty() ? socket_at(sim->state, c->from) : c->bends.back();
        const float last = glm::distance(*anchor, plug.pos + plug.rot * PLUG_TAIL), left = cable_left(sim->state, *c);
        *length = std::max(0.3f, last + left);
        if (left <= 0.0f) {                                      // pulled too far: what the bends before use up counts
            float used = 0.0f;
            glm::vec3 from = socket_at(sim->state, c->from);
            for (const glm::vec3& b : c->bends) { used += glm::distance(from, b); from = b; }
            *length = std::max(0.3f, CABLE_LENGTH - used);
        }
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
