// ASM-11 to ASM-13: mortar. It is mixed by paw in a tub, scooped onto a trowel and flung at the joints of the building.
#include <algorithm>
#include <cmath>

#include "sim_internal.hpp"

namespace rats {
    using namespace tune;

    std::vector<glm::vec3> joint_points(const GameState& s, int slot) {
        const Contract& c = contract_of(s);
        const Slot& at = c.slots[size_t(slot)];
        std::vector<glm::vec3> out;
        if (is_slab(at.kind)) {
            for (int wall : carriers(c, slot)) out.push_back({c.slots[size_t(wall)].pos.x, at.pos.y, c.slots[size_t(wall)].pos.z});
            return out;
        }
        if (at.kind == Kind::PanelStairs) {                             // the first step, and the half landing at the walls
            for (const glm::vec3& p : {glm::vec3(-0.6f, 0.1f - STAIRS_MIDDLE, 0.56f), glm::vec3(-1.12f, LANDING - STAIRS_MIDDLE, -1.1f), glm::vec3(1.12f, LANDING - STAIRS_MIDDLE, -1.1f)})
                out.push_back(at.pos + yaw_quat(at.yaw) * p);
            return out;
        }
        // the end where a wide wall goes on into its other half has no joint
        const Prop* panel = find_prop(s, s.slots[size_t(slot)].prop);
        const glm::quat rot = yaw_quat(at.yaw);
        for (float side : {-1.0f, 1.0f}) {
            const glm::vec3 end = at.pos + rot * glm::vec3(side * PANEL_W / 2, -0.2f, 0);
            if (panel && is_wide(panel->kind) && glm::length(glm::vec2(end.x - panel->pos.x, end.z - panel->pos.z)) < 0.3f) continue;
            out.push_back(end);
        }
        if (at.kind != Kind::PanelDoor) out.push_back(at.pos - glm::vec3(0, PANEL_H / 2 - 0.05f, 0));
        return out;
    }

    int trowel_load(const Prop& trowel) {
        return trowel.kind == Kind::Trowel && trowel.content == Content::Mortar ? int(std::lround(trowel.quality * float(TROWEL_DOLLOPS))) : 0;
    }

    bool over_tub(const Prop& tub, glm::vec3 p) {
        const glm::vec3 d = p - tub.pos;
        return std::max(std::fabs(d.x), std::fabs(d.z)) < 0.55f && d.y > -0.1f && d.y < 0.75f;
    }
}

namespace rats::detail {
    using namespace tune;

    namespace {
        void load_trowel(Prop& trowel, int dollops) {
            trowel.content = dollops > 0 ? Content::Mortar : Content::Empty;
            trowel.quality = float(std::max(0, dollops)) / float(TROWEL_DOLLOPS);
        }

        // Where the surface that was hit faces: three rays side by side span it.
        glm::vec3 surface_normal(Sim* sim, glm::vec3 from, glm::vec3 dir, float reach, uint32_t ignore) {
            const glm::vec3 side = glm::normalize(glm::cross(dir, std::fabs(dir.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0))), up = glm::cross(side, dir);
            glm::vec3 at[3];
            const glm::vec3 shift[3] = {glm::vec3(0.0f), side * 0.03f, up * 0.03f};
            for (int i = 0; i < 3; i++) {
                physics::RayHit hit{};
                if (!physics::world_raycast(&sim->world, from + shift[i], dir, reach + 0.3f, &hit, ignore)) return -dir;
                at[i] = from + shift[i] + dir * hit.distance;
            }
            const glm::vec3 n = glm::cross(at[1] - at[0], at[2] - at[0]);
            if (glm::length(n) < 1e-7f) return -dir;
            return glm::normalize(glm::dot(n, dir) > 0.0f ? -n : n);
        }

        // ASM-13: whom the blob meets on its way from a to b. Its thrower stands behind it.
        int rat_in_the_way(const GameState& s, const Blob& blob, glm::vec3 a, glm::vec3 b) {
            for (int i = 0; i < MAX_PLAYERS; i++) {
                const Player& p = s.players[i];
                if (!p.active || p.dead > 0.0f || p.vehicle != NOBODY || i == blob.by) continue;
                const glm::vec3 body = p.pos + glm::vec3(0, 0.1f, 0), way = b - a;
                const float t = glm::clamp(glm::dot(body - a, way) / std::max(1e-6f, glm::dot(way, way)), 0.0f, 1.0f);
                const glm::vec3 d = a + way * t - body;
                if (glm::length(glm::vec2(d.x, d.z)) < RAT_RADIUS + 0.08f && std::fabs(d.y) < RAT_HEIGHT / 2 + 0.05f) return i;
            }
            return -1;
        }

        void stir(Sim* sim) {
            Tub& t = sim->state.tub;
            const Prop* tub = find_prop(sim->state, t.prop);
            if (!tub || t.cement < TUB_CEMENT || t.sand < TUB_SAND || t.water < TUB_WATER) return;
            for (const Prop& p : sim->state.props) {
                if (p.kind != Kind::Trowel || !(p.flags & PropHeld) || !over_tub(*tub, p.pos)) continue;
                glm::vec3 v, tub_v;
                physics::body_get_velocity(&sim->world, sim->bodies[p.id].handle, &v, nullptr);
                physics::body_get_velocity(&sim->world, sim->bodies[tub->id].handle, &tub_v, nullptr);
                const float speed = std::min(6.0f, glm::length(glm::vec2(v.x - tub_v.x, v.z - tub_v.z)));
                if (speed < 0.25f) continue;
                const float before = t.stirred;
                t.stirred += speed * DT / STIR_METRES;
                if (int(t.stirred * 6.0f) != int(before * 6.0f)) emit(sim, Sound::Slap, tub->pos);
                if (t.stirred < 1.0f) continue;
                t.cement = t.sand = t.water = 0;
                t.stirred = 0.0f;
                t.dollops = uint8_t(t.dollops + TUB_DOLLOPS);
                emit(sim, Sound::Ding, tub->pos);
                return;
            }
        }
    }

    void tub_fill(Sim* sim) {
        Tub& t = sim->state.tub;
        t = Tub{};
        t.prop = sim_spawn_prop(sim, Kind::Tub, tub_spot(base_of(sim->state)));
        t.dollops = uint8_t(TUB_DOLLOPS);
    }

    bool tub_take(Sim* sim, Prop& prop, bool* consumed) {
        Tub& t = sim->state.tub;
        const Prop* tub = find_prop(sim->state, t.prop);
        if (!tub || t.dollops > TUB_LOW || !over_tub(*tub, prop.pos)) return false;
        uint8_t* count = prop.kind == Kind::Cement && t.cement < TUB_CEMENT ? &t.cement
                       : prop.kind == Kind::Sand && t.sand < TUB_SAND ? &t.sand
                       : prop.kind == Kind::Bucket && prop.content == Content::Water && t.water < TUB_WATER ? &t.water : nullptr;
        if (!count) return false;
        ++*count;
        *consumed = prop.kind != Kind::Bucket;
        emit(sim, Sound::Splash, tub->pos);
        if (!*consumed) set_content(sim, prop, Content::Empty, 0.0f);
        return true;
    }

    void scoop(Sim* sim, int player) {
        Prop* trowel = find_prop(sim->state, sim->state.players[player].held);
        Tub& t = sim->state.tub;
        if (!trowel || trowel->kind != Kind::Trowel) return;
        const int had = trowel_load(*trowel), more = std::min<int>(TROWEL_DOLLOPS - had, t.dollops);
        load_trowel(*trowel, had + more);
        t.dollops = uint8_t(t.dollops - more);
        emit(sim, Sound::Slap, trowel->pos);
    }

    bool fling(Sim* sim, int player) {
        GameState& s = sim->state;
        const Player& p = s.players[player];
        Prop* trowel = find_prop(s, p.held);
        const int load = trowel ? trowel_load(*trowel) : 0;
        if (!load) return false;
        PlayerRuntime& rt = sim->players[player];
        if (rt.flung > 0.0f || s.blobs.size() >= size_t(BLOBS)) return true;
        rt.flung = FLING_SECONDS;
        load_trowel(*trowel, load - 1);
        s.blobs.push_back({eye_of(p) - glm::vec3(0, 0.08f, 0), look_dir(p.yaw, p.pitch) * FLING_SPEED + glm::vec3(0, FLING_LIFT, 0) + p.vel * 0.5f, uint8_t(player)});
        emit(sim, Sound::Throw, p.pos);
        return true;
    }

    void splash(Sim* sim, glm::vec3 at) {
        GameState& s = sim->state;
        for (int i = 0; i < int(s.slots.size()); i++) {
            SlotState& slot = s.slots[size_t(i)];
            if (!slot.prop || slot.mortared || glm::distance(contract_of(s).slots[size_t(i)].pos, at) > PANEL_W) continue;
            const std::vector<glm::vec3> joints = joint_points(s, i);
            const uint8_t before = slot.joints;
            for (size_t k = 0; k < joints.size(); k++)
                if (glm::distance(joints[k], at) < MORTAR_SPLASH) slot.joints |= uint8_t(1 << k);
            if (slot.joints == before) continue;
            // the panel holds once every joint of it is filled, in both slots if it is a wide one
            bool full = true;
            for (int j = 0; j < int(s.slots.size()); j++)
                if (s.slots[size_t(j)].prop == slot.prop) {
                    const int all = (1 << joint_points(s, j).size()) - 1;
                    full = full && (s.slots[size_t(j)].joints & all) == all;
                }
            if (!full) continue;
            for (SlotState& other : s.slots) if (other.prop == slot.prop) other.mortared = true;
            emit(sim, Sound::Tamp, at);
        }
    }

    void mortar_tick(Sim* sim) {
        GameState& s = sim->state;
        stir(sim);
        for (size_t i = 0; i < s.blobs.size();) {
            Blob& b = s.blobs[i];
            const glm::vec3 from = b.pos;
            b.vel.y -= 9.81f * DT;
            b.pos += b.vel * DT;
            const float step = glm::distance(b.pos, from);
            const glm::vec3 dir = step > 1e-6f ? (b.pos - from) / step : glm::vec3(0, -1, 0);
            const Prop* own = b.by < MAX_PLAYERS ? find_prop(s, s.players[b.by].held) : nullptr;
            const uint32_t ignore = own ? sim->bodies[own->id].handle : physics::INVALID_BODY;
            physics::RayHit hit{};
            const bool wall = physics::world_raycast(&sim->world, from, dir, step, &hit, ignore);
            const int rat = rat_in_the_way(s, b, from, wall ? from + dir * hit.distance : b.pos);
            bool gone = b.pos.y < WATER_LEVEL - 5.0f;
            if (rat >= 0) {
                Player& p = s.players[rat];
                p.muddy = MUD_SECONDS;
                emit(sim, Sound::Slap, p.pos);
                emit(sim, Sound::Squeak, p.pos);
                gone = true;
            } else if (wall) {
                const glm::vec3 at = from + dir * hit.distance;
                if (hit.user == STATIC_USER) {
                    if (s.splats.size() >= size_t(SPLATS)) s.splats.erase(s.splats.begin());
                    s.splats.push_back({at, surface_normal(sim, from, dir, step, ignore)});
                }
                emit(sim, Sound::Slap, at);
                splash(sim, at);
                gone = true;
            }
            if (gone) s.blobs.erase(s.blobs.begin() + long(i));
            else i++;
        }
    }
}
