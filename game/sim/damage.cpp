// ASM-07: what happens to a building when something runs into it, and to the parts above a hole.
#include <algorithm>
#include <cmath>

#include "sim_internal.hpp"

namespace rats::detail {
    using namespace tune;

    namespace {
        bool carries_something(const GameState& s, int slot) {
            const Contract& c = contract_of(s);
            const uint16_t part = s.slots[size_t(slot)].prop;
            for (int i = 0; i < int(c.slots.size()); i++) {
                if (!s.slots[size_t(i)].prop) continue;
                for (int below : carriers(c, i)) if (s.slots[size_t(below)].prop == part) return true;
            }
            return false;
        }

        // Energy of a blow. Coming down on a part hurts it less: that is what buildings are made for.
        float blow_energy(const physics::Impact& hit, float mass) {
            const float closing = glm::dot(hit.velocity, hit.normal);
            const float down = std::max(0.0f, -hit.normal.y), rest = std::sqrt(std::max(0.0f, 1.0f - down * down));
            const float speed = closing * std::sqrt(rest * rest + down * down * BREAK_FROM_ABOVE * BREAK_FROM_ABOVE);
            return 0.5f * mass * speed * speed;
        }

        // Back to an ordinary thing that falls, slides and kills.
        Prop* unseat(Sim* sim, int slot) {
            const uint16_t id = sim->state.slots[size_t(slot)].prop;
            Prop* panel = find_prop(sim->state, id);
            for (SlotState& state : sim->state.slots) if (state.prop == id) state = SlotState{};      // a wide one leaves two
            if (!panel) return nullptr;
            std::erase_if(sim->state.splats, [&](const Splat& m) { return glm::distance(closest_point(*panel, m.pos), m.pos) < 0.1f; });
            panel->flags &= uint8_t(~PropSlotted);
            rebuild_body(sim, *panel);
            sim->bodies[panel->id].fallen = true;
            emit(sim, Sound::Thud, panel->pos);
            return panel;
        }

        void push_over(Sim* sim, const Prop& panel, glm::vec3 blow, float share) {
            glm::vec3 flat(blow.x, 0.0f, blow.z);
            float speed = glm::length(flat) * share;
            const uint32_t body = sim->bodies[panel.id].handle;
            if (speed < 0.05f) return;
            glm::vec3 dir = glm::normalize(flat);
            speed = glm::clamp(speed, 0.8f, 4.0f);
            if (!is_slab(panel.kind) && panel.kind != Kind::PanelStairs) {
                // a wall tips over its long bottom edge, whichever way it was hit
                glm::vec3 face = panel.rot * glm::vec3(0, 0, 1);
                if (glm::dot(face, dir) < 0.0f) face = -face;
                dir = glm::normalize(dir + face * 0.6f);
                const float tip = std::max(0.8f, speed * std::max(0.4f, glm::dot(dir, face)));
                physics::body_set_angular_velocity(&sim->world, body, glm::cross(glm::vec3(0, 1, 0), face) * (tip / (PANEL_H / 2)));
            }
            physics::body_set_velocity(&sim->world, body, dir * speed);
        }
    }

    void damage(Sim* sim) {
        std::vector<physics::Impact> hits;
        physics::world_take_impacts(&sim->world, &hits);
        GameState& s = sim->state;
        for (Prop& p : s.props) {
            if (p.flags & (PropHeld | PropOnCrane)) sim->bodies[p.id].fallen = false;
        }
        if (hits.empty()) return;
        // the hardest blow of a thing counts, not every corner of it
        std::sort(hits.begin(), hits.end(), [](const physics::Impact& a, const physics::Impact& b) {
            return glm::dot(a.velocity, a.normal) > glm::dot(b.velocity, b.normal);
        });

        bool broke = false;
        for (const physics::Impact& hit : hits) {
            Prop* mover = nullptr;
            int target = -1;
            for (Prop& p : s.props) if (sim->bodies[p.id].handle == hit.body) mover = &p;
            if (!mover || (mover->flags & (PropSlotted | PropHeld))) continue;       // paws are gentle
            for (int i = 0; i < int(s.slots.size()); i++)
                if (s.slots[size_t(i)].prop && sim->bodies[s.slots[size_t(i)].prop].handle == hit.other) target = i;
            if (target < 0) continue;

            const float mass = sim->bodies[mover->id].mass;
            const float strength = s.slots[size_t(target)].mortared ? BREAK_MORTARED : carries_something(s, target) ? BREAK_LOADED : BREAK_LOOSE;
            if (blow_energy(hit, mass) < strength) continue;
            if (const Prop* panel = unseat(sim, target)) {
                const float share = 1.6f * mass / (mass + sim->bodies[panel->id].mass);
                push_over(sim, *panel, hit.velocity, share);
            }
            // the solver stopped the thing dead at what it took for a solid wall; half of its swing goes on
            const uint32_t body = sim->bodies[mover->id].handle;
            glm::vec3 after;
            physics::body_get_velocity(&sim->world, body, &after, nullptr);
            physics::body_set_velocity(&sim->world, body, glm::mix(after, hit.velocity, 0.4f));
            broke = true;
        }
        if (broke) collapse(sim);
    }

    // ASM-08: whatever has lost its footing comes down as well, storey by storey.
    void collapse(Sim* sim) {
        GameState& s = sim->state;
        const Contract& c = contract_of(s);
        for (bool again = true; again;) {
            again = false;
            for (int i = 0; i < int(s.slots.size()); i++) {
                if (!s.slots[size_t(i)].prop || slot_stands(c, s.slots, i)) continue;
                unseat(sim, i);
                again = true;
            }
        }
    }
}
