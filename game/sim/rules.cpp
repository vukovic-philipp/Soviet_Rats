#include "rules.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

namespace rats {
    using physics::BoxPart;
    using namespace tune;

    // --- the yard ---------------------------------------------------------------------------------
    namespace {
        void block(physics::World* w, glm::vec3 center, glm::vec3 half) {
            const BoxPart part{glm::vec3(0.0f), half};
            physics::BoxBodyDesc d;
            d.parts = &part;
            d.part_count = 1;
            d.pos = center;
            d.type = physics::Static;
            d.friction = 0.8f;
            d.user = STATIC_USER;
            physics::body_create(w, d);
        }
    }

    void build_level(physics::World* w) {
        const std::vector<glm::vec3>& land = terrain_mesh().verts;
        std::vector<uint32_t> index(land.size());
        for (size_t i = 0; i < index.size(); i++) index[i] = uint32_t(i);
        physics::body_create_from_mesh(w, land.data(), sizeof(glm::vec3), uint32_t(land.size()), index.data(),
                                       uint32_t(index.size()), glm::vec3(0.0f), glm::quat(1, 0, 0, 0),
                                       physics::Static, 1.0f, 0.8f, STATIC_USER);
        // the edge of the world
        for (float s : {-WORLD_HALF, WORLD_HALF}) {
            block(w, {s, 20.0f, 0}, {1.0f, 30.0f, WORLD_HALF});
            block(w, {0, 20.0f, s}, {WORLD_HALF, 30.0f, 1.0f});
        }
        for (const Placed& p : scenery()) {
            switch (p.kind) {
                case Decor::Fence: block(w, p.pos + glm::vec3(0, 0.6f, 0), p.yaw == 0.0f ? glm::vec3(1.25f, 0.9f, 0.08f) : glm::vec3(0.08f, 0.9f, 1.25f)); break;
                case Decor::Block: block(w, p.pos + glm::vec3(0, 4.0f, 0), {6.0f, 4.0f, 1.5f}); break;
                case Decor::Pine:
                case Decor::Birch: block(w, p.pos + glm::vec3(0, 1.5f, 0), glm::vec3(0.17f * p.scale, 1.7f, 0.17f * p.scale)); break;
                case Decor::Rock: block(w, p.pos + glm::vec3(0, 0.3f * p.scale, 0), glm::vec3(0.5f, 0.4f, 0.45f) * p.scale); break;
                default: break;
            }
        }
        const glm::vec3 bridge = bridge_centre();
        block(w, bridge + glm::vec3(0, BRIDGE_TOP - 0.2f, 0), {BRIDGE_HALF, 0.2f, BRIDGE_WIDTH});
        for (float s : {-1.0f, 1.0f}) block(w, bridge + glm::vec3(0, 0.5f, s * BRIDGE_WIDTH), {BRIDGE_HALF, 0.4f, 0.08f});
        for (int i = 2; i < 4; i++) block(w, HEAPS[i].pos + glm::vec3(0, 0.5f, 0), {1.1f, 0.5f, 1.1f});

        block(w, yard::CEMENT + glm::vec3(0, 0.45f, 0), {0.75f, 0.45f, 0.65f});
        block(w, yard::SAND + glm::vec3(0, 0.35f, 0), {0.55f, 0.35f, 0.55f});
        block(w, yard::GRAVEL + glm::vec3(0, 0.25f, 0), {0.55f, 0.25f, 0.55f});
        block(w, yard::REBAR + glm::vec3(0, 0.32f, 0), {0.65f, 0.32f, 0.35f});
        block(w, yard::TAP + glm::vec3(0, 0.6f, 0.1f), {0.12f, 0.6f, 0.12f});
        block(w, yard::MIXER + glm::vec3(0, 0.55f, 0), {0.6f, 0.55f, 0.55f});
        block(w, yard::CONSOLE + glm::vec3(0, 0.45f, 0), {0.25f, 0.45f, 0.2f});
        block(w, yard::HUT + glm::vec3(0, 0.6f, 0.72f), {1.2f, 0.6f, 0.08f});

        for (const glm::vec3& m : yard::MOLD) {
            block(w, m + glm::vec3(0, 0.04f, 0), {1.45f, 0.04f, 1.45f});
            for (float s : {-1.4f, 1.4f}) {
                block(w, m + glm::vec3(s, 0.14f, 0), {0.05f, 0.07f, 1.45f});
                block(w, m + glm::vec3(0, 0.14f, s), {1.35f, 0.07f, 0.05f});
            }
        }
        for (const glm::vec3& v : yard::VALVE) block(w, v + glm::vec3(0, 0.4f, 0), {0.2f, 0.4f, 0.2f});

        for (const glm::vec3& site : {yard::FOUNDATION, yard::DACHA}) block(w, site + glm::vec3(0, 0.0f, 0), {3.6f, 0.2f, 2.1f});

        for (float x : {-6.0f, 6.0f})
            for (float z : {-6.0f, 6.0f})
                block(w, yard::CRANE + glm::vec3(x, 3.55f, z), {0.14f, 3.55f, 0.14f});

        block(w, yard::SCRAP + glm::vec3(0, 0.05f, 0), {0.8f, 0.05f, 0.6f});
        for (float z : {-0.56f, 0.56f}) block(w, yard::SCRAP + glm::vec3(0, 0.3f, z), {0.8f, 0.3f, 0.04f});
        for (float x : {-0.76f, 0.76f}) block(w, yard::SCRAP + glm::vec3(x, 0.3f, 0), {0.04f, 0.3f, 0.6f});
    }

    // --- things -----------------------------------------------------------------------------------
    std::vector<BoxPart> prop_shape(Kind k) {
        const float hw = PANEL_W / 2, hh = PANEL_H / 2, ht = PANEL_T / 2;
        switch (k) {
            case Kind::Cement: return {{{0, 0, 0}, {0.28f, 0.13f, 0.19f}}};
            case Kind::Sand:
            case Kind::Gravel: return {{{0, 0, 0}, {0.17f, 0.15f, 0.17f}}};
            case Kind::Rebar:  return {{{0, 0, 0}, {0.8f, 0.07f, 0.11f}}};
            case Kind::Bucket: return {{{0, 0, 0}, {0.19f, 0.18f, 0.19f}}};
            case Kind::Trowel: return {{{0, -0.02f, 0}, {0.13f, 0.05f, 0.25f}}};
            case Kind::PanelWall: return {{{0, 0, 0}, {hw, hh, ht}}};
            case Kind::PanelDoor:                              // opening 1.0 x 1.55
                return {{{-0.85f, 0, 0}, {0.35f, hh, ht}}, {{0.85f, 0, 0}, {0.35f, hh, ht}},
                        {{0, 0.775f, 0}, {0.5f, 0.225f, ht}}};
            case Kind::PanelWindow:                            // opening 1.1 x 0.8
                return {{{-0.875f, 0, 0}, {0.325f, hh, ht}}, {{0.875f, 0, 0}, {0.325f, hh, ht}},
                        {{0, -0.65f, 0}, {0.55f, 0.35f, ht}}, {{0, 0.75f, 0}, {0.55f, 0.25f, ht}}};
            case Kind::PanelSlab: return {{{0, 0, 0}, {SLAB_W / 2, SLAB_T / 2, SLAB_W / 2}}};
            default: return {{{0, 0, 0}, {0.2f, 0.2f, 0.2f}}};
        }
    }

    float prop_mass(Kind k, Content c) {
        switch (k) {
            case Kind::Cement: return 25.0f;
            case Kind::Sand:
            case Kind::Gravel: return 8.0f;
            case Kind::Rebar: return 16.0f;
            case Kind::Bucket: return c == Content::Empty ? 3.0f : 14.0f;
            case Kind::Trowel: return 1.0f;
            default: return PANEL_MASS;
        }
    }

    glm::vec3 prop_half_extents(Kind k) {
        if (is_panel(k) && k != Kind::PanelSlab) return {PANEL_W / 2, PANEL_H / 2, PANEL_T / 2};
        const BoxPart p = prop_shape(k)[0];
        return p.half + glm::abs(p.center);
    }

    const char* kind_name(Kind k) {
        static const char* names[] = {"cement sack", "sand", "gravel", "rebar", "bucket", "trowel",
                                      "wall panel", "window panel", "door panel", "floor slab"};
        return k < Kind::Count ? names[int(k)] : "thing";
    }

    namespace {
        glm::vec3 closest_in(const std::vector<BoxPart>& parts, glm::vec3 local) {
            glm::vec3 best(0.0f);
            float best_d = 1e9f;
            for (const BoxPart& b : parts) {
                const glm::vec3 q = b.center + glm::clamp(local - b.center, -b.half, b.half);
                const float d = glm::distance(q, local);
                if (d < best_d) { best_d = d; best = q; }
            }
            return best;
        }

        // Distance along the ray to the first of the boxes, or -1.
        float ray_boxes(const std::vector<BoxPart>& parts, glm::vec3 o, glm::vec3 d, float limit) {
            float best = -1.0f;
            for (const BoxPart& b : parts) {
                float lo = 0.0f, hi = limit;
                bool hit = true;
                for (int k = 0; k < 3 && hit; k++) {
                    const float from = o[k] - b.center[k];
                    if (std::fabs(d[k]) < 1e-6f) { hit = std::fabs(from) <= b.half[k]; continue; }
                    const float a = (-b.half[k] - from) / d[k], c = (b.half[k] - from) / d[k];
                    lo = std::max(lo, std::min(a, c));
                    hi = std::min(hi, std::max(a, c));
                    hit = lo <= hi;
                }
                if (hit && (best < 0.0f || lo < best)) best = lo;
            }
            return best;
        }
    }

    glm::vec3 closest_point(const Prop& prop, glm::vec3 p) {
        return prop.pos + prop.rot * closest_in(prop_shape(prop.kind), glm::inverse(prop.rot) * (p - prop.pos));
    }

    glm::vec3 forward_of(float yaw) { return {std::sin(yaw), 0.0f, -std::cos(yaw)}; }
    glm::quat yaw_quat(float yaw) { return glm::angleAxis(-yaw, glm::vec3(0, 1, 0)); }

    glm::vec3 look_dir(float yaw, float pitch) {
        return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), -std::cos(pitch) * std::cos(yaw)};
    }
    glm::vec3 eye_of(const Player& p) { return p.pos + glm::vec3(0, RAT_EYE, 0); }

    // --- vehicles ---------------------------------------------------------------------------------
    const char* vehicle_name(int v) {
        static const char* names[] = {"mobile crane", "cement truck", "excavator"};
        return v >= 0 && v < VEHICLES ? names[v] : "vehicle";
    }

    std::vector<BoxPart> vehicle_shape(int v) {
        switch (VehicleKind(v)) {
            case VehicleKind::Crane:
                return {{{0, 0.8f, 0}, {0.85f, 0.15f, 2.5f}}, {{0, 1.4f, -1.9f}, {0.85f, 0.5f, 0.6f}}, {{0, 1.3f, 1.1f}, {0.7f, 0.4f, 0.9f}}};
            case VehicleKind::Truck:
                return {{{0, 0.8f, 0}, {0.85f, 0.15f, 2.5f}}, {{0, 1.5f, -1.9f}, {0.85f, 0.65f, 0.6f}}, {{0, 1.7f, 0.5f}, {0.7f, 0.7f, 1.2f}}};
            default:
                return {{{0, 0.5f, 0}, {0.95f, 0.22f, 1.35f}}, {{0, 1.2f, 0.25f}, {0.75f, 0.45f, 0.85f}}};
        }
    }

    std::vector<physics::WheelDesc> vehicle_wheels(int v) {
        std::vector<physics::WheelDesc> out;
        const auto axle = [&](float z, float radius, bool steer, bool drive) {
            for (float x : {-0.85f, 0.85f}) out.push_back({{x, radius + 0.3f, z}, radius, 0.28f, steer, drive});
        };
        if (VehicleKind(v) == VehicleKind::Digger) {
            for (float z : {-1.05f, -0.35f, 0.35f, 1.05f}) axle(z, 0.33f, false, true);
        } else {
            axle(-1.75f, 0.42f, true, true);
            axle(0.95f, 0.42f, false, true);
            axle(1.9f, 0.42f, false, true);
        }
        return out;
    }

    namespace {
        glm::vec3 from_vehicle(const Vehicle& v, glm::vec3 local) { return v.pos + v.rot * local; }
    }

    glm::vec3 vehicle_eye(const GameState& s, int i) {
        const Vehicle& v = s.vehicles[i];
        switch (VehicleKind(i)) {
            case VehicleKind::Crane: return from_vehicle(v, {-0.4f, 1.75f, -1.8f});
            case VehicleKind::Truck: return from_vehicle(v, {-0.4f, 1.75f, -1.8f});
            default: return from_vehicle(v, yaw_quat(v.swing) * glm::vec3(-0.45f, 1.85f, -0.15f));
        }
    }
    glm::vec3 vehicle_closest(const Vehicle& v, int i, glm::vec3 p) {
        return from_vehicle(v, closest_in(vehicle_shape(i), glm::inverse(v.rot) * (p - v.pos)));
    }
    glm::vec3 boom_tip(const Vehicle& v) {
        return from_vehicle(v, BOOM_PIVOT + yaw_quat(v.swing) * glm::vec3(0, std::sin(v.lift) * v.reach, -std::cos(v.lift) * v.reach));
    }
    glm::vec3 chute_tip(const Vehicle& v) {
        return from_vehicle(v, CHUTE_PIVOT + yaw_quat(v.swing) * glm::vec3(0, -0.4f, 1.9f));
    }
    glm::vec3 hopper(const Vehicle& v) { return from_vehicle(v, {0.0f, 1.9f, 2.2f}); }
    glm::vec3 bucket_at(const Vehicle& v) { return from_vehicle(v, yaw_quat(v.swing) * glm::vec3(0, v.lift, -v.reach)); }

    std::vector<glm::vec3> lift_points(Kind k) {
        const glm::vec3 h = prop_half_extents(k);
        if (k == Kind::PanelSlab) return {{0, 0.7f, 0}, {h.x - 0.1f, 0, 0}, {-h.x + 0.1f, 0, 0}, {0, 0, h.z - 0.1f}, {0, 0, -h.z + 0.1f}};
        if (is_panel(k)) return {{0, h.y + 0.3f, 0}, {h.x - 0.1f, h.y - 0.1f, 0}, {-h.x + 0.1f, h.y - 0.1f, 0}};
        if (k == Kind::Rebar) return {{0, 0.4f, 0}, {h.x, 0, 0}, {-h.x, 0, 0}};
        return {{0, h.y + 0.1f, 0}};
    }

    // --- building plans ---------------------------------------------------------------------------
    namespace {
        constexpr float PITCH = PANEL_W + PANEL_T;            // distance between room centres
        constexpr float STOREY = PANEL_H + SLAB_T;

        glm::vec3 site = yard::FOUNDATION;   // of the plan being written down

        int add(std::vector<Slot>& slots, Kind kind, float x, float z, float yaw, int storey,
                std::vector<int> supports = {}) {
            const float base = site.y + yard::FOUNDATION_TOP + storey * STOREY;
            const float y = kind == Kind::PanelSlab ? base + PANEL_H + SLAB_T / 2 : base + PANEL_H / 2;
            slots.push_back({kind, {site.x + x, y, site.z + z}, yaw, storey, std::move(supports)});
            return int(slots.size()) - 1;
        }

        constexpr float SIDE = glm::half_pi<float>();

        // Two rooms side by side sharing the middle wall, roofed with two slabs.
        std::vector<int> add_flat(std::vector<Slot>& s, int storey, const std::vector<int>& below) {
            const float h = PITCH / 2;
            const int n0 = add(s, Kind::PanelWindow, -h, -h, 0, storey, below);
            const int n1 = add(s, Kind::PanelWindow, h, -h, 0, storey, below);
            const int s0 = add(s, storey ? Kind::PanelWindow : Kind::PanelDoor, -h, h, 0, storey, below);
            const int s1 = add(s, storey ? Kind::PanelWindow : Kind::PanelDoor, h, h, 0, storey, below);
            const int w = add(s, Kind::PanelWall, -PITCH, 0, SIDE, storey, below);
            const int m = add(s, Kind::PanelWall, 0, 0, SIDE, storey, below);
            const int e = add(s, Kind::PanelWall, PITCH, 0, SIDE, storey, below);
            const int r0 = add(s, Kind::PanelSlab, -h, 0, 0, storey, {n0, s0, w, m});
            const int r1 = add(s, Kind::PanelSlab, h, 0, 0, storey, {n1, s1, m, e});
            return {r0, r1};
        }

        std::vector<Contract> make_contracts() {
            std::vector<Contract> list;
            const float h = PITCH / 2;

            Contract shelter{"Norm No. 1: The Bus Shelter of the People",
                             "COMRADES WAIT IN RAIN STOP BUILD SHELTER STOP THREE WALLS ONE ROOF STOP", 600, 0.30f, 800, yard::FOUNDATION, {}};
            {
                auto& s = shelter.slots;
                const int back = add(s, Kind::PanelWall, 0, -h, 0, 0);
                const int left = add(s, Kind::PanelWall, -h, 0, SIDE, 0);
                const int right = add(s, Kind::PanelWall, h, 0, SIDE, 0);
                add(s, Kind::PanelSlab, 0, 0, 0, 0, {back, left, right});
            }
            list.push_back(shelter);

            Contract bulb{"Housing Unit \"Little Bulb\"",
                          "FAMILY OF SIX DELIGHTED TO RECEIVE ONE ROOM STOP INCLUDE DOOR STOP WINDOW ALSO STOP", 840, 0.40f, 1500, yard::FOUNDATION, {}};
            {
                auto& s = bulb.slots;
                const int n = add(s, Kind::PanelWindow, 0, -h, 0, 0);
                const int d = add(s, Kind::PanelDoor, 0, h, 0, 0);
                const int w = add(s, Kind::PanelWall, -h, 0, SIDE, 0);
                const int e = add(s, Kind::PanelWall, h, 0, SIDE, 0);
                add(s, Kind::PanelSlab, 0, 0, 0, 0, {n, d, w, e});
            }
            list.push_back(bulb);

            Contract stair{"Communal Stairwell Block A",
                           "STAIRS NOT YET APPROVED STOP BUILD TWO ROOMS ANYWAY STOP ONIONS MUST STAY DRY STOP", 1200, 0.50f, 2800, yard::FOUNDATION, {}};
            add_flat(stair.slots, 0, {});
            list.push_back(stair);

            Contract plan{"Five-Year Plan in One Afternoon",
                          "TWO FLOORS STOP FOUR ROOMS STOP MINISTER VISITS AT SUPPER STOP NO EXCUSES STOP", 1800, 0.55f, 6000, yard::FOUNDATION, {}};
            {
                const std::vector<int> roofs = add_flat(plan.slots, 0, {});
                add_flat(plan.slots, 1, roofs);
            }
            list.push_back(plan);

            Contract dacha{"Dacha for the Deputy Onion",
                           "DEPUTY REQUIRES PEACE AND QUIET STOP PLOT IS ACROSS THE RIVER STOP ROOF BY SUNSET STOP BRING THE CRANE STOP",
                           1800, 0.45f, 5000, yard::DACHA, {}};
            {
                site = yard::DACHA;
                auto& s = dacha.slots;
                const int n = add(s, Kind::PanelWindow, 0, -h, 0, 0);
                const int d = add(s, Kind::PanelDoor, 0, h, 0, 0);
                const int w = add(s, Kind::PanelWindow, -h, 0, SIDE, 0);
                const int e = add(s, Kind::PanelWall, h, 0, SIDE, 0);
                add(s, Kind::PanelSlab, 0, 0, 0, 0, {n, d, w, e});
                site = yard::FOUNDATION;
            }
            list.push_back(dacha);

            Contract freeplay{"Free Yard",
                              "NO ORDERS TODAY STOP THE MINISTRY IS ON HOLIDAY STOP BUILD WHAT YOU LIKE STOP", 0, 0.0f, 0, yard::FOUNDATION, plan.slots};
            list.push_back(freeplay);
            return list;
        }
    }

    const std::vector<Contract>& contracts() {
        static const std::vector<Contract> list = make_contracts();
        return list;
    }

    bool slot_open(const Contract& c, const std::vector<SlotState>& slots, int index) {
        if (index < 0 || index >= int(c.slots.size()) || size_t(index) >= slots.size()) return false;
        for (int s : c.slots[size_t(index)].supports)
            if (!slots[size_t(s)].prop) return false;
        return true;
    }

    int snap_slot(const GameState& s, const Prop& panel) {
        if (!is_panel(panel.kind)) return -1;
        const Contract& c = contracts()[s.contract.id];
        const float cos_limit = std::cos(glm::radians(SNAP_ANGLE_DEG));
        const glm::vec3 up = panel.rot * glm::vec3(0, 1, 0);
        const glm::vec3 side = panel.rot * glm::vec3(1, 0, 0);
        int best = -1;
        float best_dist = SNAP_DIST;
        for (int i = 0; i < int(c.slots.size()); i++) {
            const Slot& slot = c.slots[size_t(i)];
            if (slot.kind != panel.kind || s.slots[size_t(i)].prop || !slot_open(c, s.slots, i)) continue;
            const float d = glm::distance(panel.pos, slot.pos);
            if (d > best_dist) continue;
            const glm::vec3 axis = yaw_quat(slot.yaw) * glm::vec3(1, 0, 0);
            if (slot.kind == Kind::PanelSlab) {
                // flat, either face up, any quarter turn
                if (std::fabs(up.y) < cos_limit) continue;
                if (std::max(std::fabs(side.x), std::fabs(side.z)) < cos_limit) continue;
            } else if (up.y < cos_limit || std::fabs(glm::dot(side, axis)) < cos_limit) {
                continue;
            }
            best = i;
            best_dist = d;
        }
        return best;
    }

    void score(const Contract& c, ContractState* st) {
        const bool good = st->quality >= c.min_quality;
        const bool on_time = c.deadline <= 0.0f || st->time <= c.deadline;
        int stars = 0;
        if (good) stars = 1 + (st->quality >= std::min(0.95f, c.min_quality + 0.25f) ? 1 : 0) + (on_time ? 1 : 0);
        st->stars = uint8_t(stars);
        const float late_minutes = on_time ? 0.0f : std::ceil((st->time - c.deadline) / 60.0f);
        const float funerals = std::min(FUNERAL_MAX, float(st->deaths) * FUNERAL_COST);
        const float factor = (1.0f - funerals) * std::max(0.0f, 1.0f - late_minutes * LATE_PENALTY_PER_MIN) * (0.5f + st->quality);
        st->pay = int32_t(std::lround(float(c.base_pay) * factor * (good ? 1.0f : 0.5f)));
    }

    // --- interaction ------------------------------------------------------------------------------
    namespace {
        float flat_distance(glm::vec3 a, glm::vec3 b) { return glm::length(glm::vec2(a.x - b.x, a.z - b.z)); }
    }

    Interaction find_interaction(const GameState& s, int player) {
        const Player& p = s.players[player];
        Interaction best;
        if (!p.active || p.dead > 0.0f || p.knocked > 0.0f || (p.flags & PlayerCrane) || p.vehicle != NOBODY) return best;
        const Prop* held = find_prop(s, p.held);
        const glm::vec3 fwd = forward_of(p.yaw);
        float best_score = 1e9f;

        const auto consider = [&](Act act, int index, glm::vec3 at, float reach) {
            const float d = flat_distance(p.pos, at);
            if (d > reach) return;
            glm::vec3 to = at - p.pos;
            to.y = 0.0f;
            const float facing = glm::length(to) > 0.01f ? glm::dot(glm::normalize(to), fwd) : 1.0f;
            if (facing < 0.25f && d > 0.8f) return;      // you have to look at it
            const float value = d - facing * 1.6f;
            if (value < best_score) { best_score = value; best = {act, index}; }
        };

        if (!held) {
            consider(Act::TakeCement, 0, yard::CEMENT, REACH);
            consider(Act::TakeSand, 0, yard::SAND, REACH);
            consider(Act::TakeGravel, 0, yard::GRAVEL, REACH);
            consider(Act::TakeRebar, 0, yard::REBAR, REACH);
        }
        const bool empty_bucket = held && held->kind == Kind::Bucket && held->content == Content::Empty;
        if (empty_bucket) consider(Act::FillWater, 0, yard::TAP, REACH);

        if (s.mixer.state == MixerState::Loading && s.mixer.count[IngCement] > 0)
            consider(Act::StartMixer, 0, yard::LEVER, REACH);
        if (s.mixer.state == MixerState::Mixing) consider(Act::Crank, 0, yard::CRANK, REACH);
        if (s.mixer.state == MixerState::Ready && empty_bucket) {
            consider(Act::FillConcrete, 0, yard::SPOUT, REACH);
            consider(Act::FillConcrete, 0, yard::LEVER, REACH);
        }

        const Vehicle& lorry = s.vehicles[int(VehicleKind::Truck)];
        if (glm::length(lorry.vel) < 1.0f) {
            if (lorry.mixer.state == MixerState::Loading && lorry.mixer.count[IngCement] > 0 && !held)
                consider(Act::StartMixer, 1, hopper(lorry), REACH);
            if (lorry.mixer.state == MixerState::Ready && empty_bucket) consider(Act::FillConcrete, 1, chute_tip(lorry), REACH);
        }
        if (!held)
            for (int i = 0; i < VEHICLES; i++)
                if (s.vehicles[i].driver == NOBODY && std::fabs(s.vehicles[i].pos.y - p.pos.y) < 2.5f)
                    consider(Act::Drive, i, vehicle_eye(s, i), REACH + 0.4f);

        for (int i = 0; i < 2; i++) {
            const Mold& m = s.molds[i];
            if (m.cure >= 1.0f) consider(Act::Demold, i, yard::MOLD_PANEL[i], REACH);
            else if (m.buckets == 0) consider(Act::MoldType, i, yard::MOLD_PANEL[i], REACH);
            if (m.buckets >= BUCKETS_PER_PANEL && m.cure < 1.0f) consider(Act::Steam, i, yard::VALVE[i], REACH);
        }

        if (!held && s.crane.operator_player == NOBODY) consider(Act::UseCrane, 0, yard::CONSOLE, REACH);

        if (held && held->kind == Kind::Trowel) {
            for (int i = 0; i < int(s.slots.size()); i++) {
                const SlotState& slot = s.slots[size_t(i)];
                const Prop* panel = slot.mortared ? nullptr : find_prop(s, slot.prop);
                if (!panel) continue;
                const glm::vec3 at = closest_point(*panel, p.pos + glm::vec3(0, 0.4f, 0));
                if (glm::distance(at, p.pos) <= MORTAR_REACH) consider(Act::Mortar, i, at, MORTAR_REACH);
            }
        }
        return best;
    }

    uint16_t find_grab_target(const GameState& s, int player, glm::vec3* grip) {
        const Player& p = s.players[player];
        const glm::vec3 eye = eye_of(p), dir = look_dir(p.yaw, p.pitch);
        const Prop* best = nullptr;
        glm::vec3 best_local(0.0f);
        float best_score = 1e9f;
        for (const Prop& prop : s.props) {
            if ((prop.flags & PropSlotted) || glm::distance(prop.pos, eye) > GRAB_REACH + 2.0f) continue;
            // long and heavy things have room for several rats
            if ((prop.flags & PropHeld) && !is_panel(prop.kind) && prop.kind != Kind::Rebar) continue;
            const std::vector<BoxPart> parts = prop_shape(prop.kind);
            const glm::quat inv = glm::inverse(prop.rot);
            const glm::vec3 o = inv * (eye - prop.pos), d = inv * dir;
            float score = ray_boxes(parts, o, d, GRAB_REACH);
            glm::vec3 local = o + d * score;
            if (score < 0.0f) {
                // near misses count too, so small things do not need a steady paw
                const glm::vec3 beside = o + d * glm::clamp(glm::dot(-o, d), 0.0f, GRAB_REACH);
                local = closest_in(parts, beside);
                const float away = glm::length(local - o);
                if (away > GRAB_REACH || (away > 0.05f && glm::dot((local - o) / away, d) < 0.9f)) continue;
                score = away + 2.0f;
            }
            if (score < best_score) { best_score = score; best = &prop; best_local = local; }
        }
        if (!best) return 0;
        if (grip) {
            if (best->kind == Kind::Bucket) best_local = {0.0f, 0.27f, 0.0f};          // the handle
            else if (best->kind == Kind::Trowel) best_local = {0.0f, 0.0f, 0.18f};
            else if (best->kind == Kind::Rebar) best_local = {best_local.x, 0.0f, 0.0f};
            else if (best->kind == Kind::Sand || best->kind == Kind::Gravel) best_local = glm::vec3(0.0f);
            *grip = best_local;
        }
        return best->id;
    }

    float carry_speed(const Player& p) { return p.held ? 1.0f - 0.78f * glm::clamp(p.drag, 0.0f, 1.0f) : 1.0f; }

    std::string interaction_prompt(const GameState& s, const Interaction& i) {
        switch (i.act) {
            case Act::TakeCement: return "take a cement sack";
            case Act::TakeSand: return "shovel some sand";
            case Act::TakeGravel: return "scoop some gravel";
            case Act::TakeRebar: return "take rebar";
            case Act::FillWater: return "fill the bucket with water";
            case Act::StartMixer: return "pull the lever: start mixing";
            case Act::Crank: return "hold to crank (mixes twice as fast)";
            case Act::FillConcrete: return "fill the bucket with concrete";
            case Act::MoldType: return std::string("change mold (now: ") + kind_name(s.molds[i.index].type) + ")";
            case Act::Demold: return std::string("demold the ") + kind_name(s.molds[i.index].type);
            case Act::Steam: return "hold to open the steam valve";
            case Act::UseCrane: return "operate the crane";
            case Act::Mortar: return "mortar the panel";
            case Act::Drive: return std::string("drive the ") + vehicle_name(i.index);
            default: return "";
        }
    }

    // --- movement ---------------------------------------------------------------------------------
    bool rat_move(physics::World* w, physics::Character* c, RatMotion* m, const PlayerInput& in,
                  bool frozen, float speed_factor, float dt, uint32_t ignore_body, glm::vec3* out_vel) {
        const bool was_grounded = physics::character_grounded(c);
        glm::vec3 wish(0.0f);
        if (!frozen) {
            const glm::vec3 fwd = forward_of(in.yaw);
            const glm::vec3 right(std::cos(in.yaw), 0.0f, std::sin(in.yaw));
            wish = fwd * glm::clamp(in.move_y, -1.0f, 1.0f) + right * glm::clamp(in.move_x, -1.0f, 1.0f);
            if (glm::length(wish) > 1.0f) wish = glm::normalize(wish);
            wish *= ((in.buttons & BtnSprint) ? RAT_SPRINT : RAT_WALK) * speed_factor;
        }
        const glm::vec3 before = physics::character_position(w, c);
        const float depth = WATER_LEVEL - (before.y - RAT_FEET);
        const bool wading = depth > 0.25f && before.y < WATER_LEVEL + 1.0f && std::fabs(before.x - river_centre(before.z)) < 13.0f;
        if (wading) {
            wish *= 0.55f;
            wish.z += 0.9f * std::min(1.0f, depth);      // the current
        }
        if (was_grounded) {
            const glm::vec3 ground = physics::character_ground_velocity(c);
            wish += glm::vec3(ground.x, 0.0f, ground.z);
        }
        if (was_grounded && m->vel_y <= 0.0f) {
            m->vel_y = (!frozen && (in.buttons & BtnJump)) ? RAT_JUMP : -0.5f;
        } else {
            m->vel_y = std::max(wading ? -2.0f : -30.0f, m->vel_y - 9.81f * dt);
        }
        physics::character_update(w, c, {wish.x, m->vel_y, wish.z}, dt, ignore_body);
        const glm::vec3 after = physics::character_position(w, c);
        if (out_vel) *out_vel = (after - before) / dt;
        const bool grounded = physics::character_grounded(c);
        const bool landed = grounded && !was_grounded && m->vel_y < -2.0f;
        if (landed) m->impact = -m->vel_y;
        if (grounded && m->vel_y < 0.0f) m->vel_y = -0.5f;
        return landed;
    }
}
