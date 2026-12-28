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
        const float H = YARD_HALF;
        block(w, {0, -1.0f, 0}, {H + 6, 1.0f, H + 6});
        // fence
        block(w, {-H - 0.2f, 1.5f, 0}, {0.2f, 1.5f, H});
        block(w, {H + 0.2f, 1.5f, 0}, {0.2f, 1.5f, H});
        block(w, {0, 1.5f, -H - 0.2f}, {H, 1.5f, 0.2f});
        block(w, {0, 1.5f, H + 0.2f}, {H, 1.5f, 0.2f});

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

        block(w, yard::FOUNDATION + glm::vec3(0, 0.1f, 0), {3.6f, 0.1f, 2.1f});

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
            case Kind::Cement: return 12.0f;
            case Kind::Sand:
            case Kind::Gravel: return 6.0f;
            case Kind::Rebar: return 8.0f;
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

    glm::vec3 closest_point(const Prop& prop, glm::vec3 p) {
        const glm::vec3 half = prop_half_extents(prop.kind);
        const glm::vec3 local = glm::inverse(prop.rot) * (p - prop.pos);
        return prop.pos + prop.rot * glm::clamp(local, -half, half);
    }

    glm::vec3 forward_of(float yaw) { return {std::sin(yaw), 0.0f, -std::cos(yaw)}; }
    glm::quat yaw_quat(float yaw) { return glm::angleAxis(-yaw, glm::vec3(0, 1, 0)); }

    // --- building plans ---------------------------------------------------------------------------
    namespace {
        constexpr float PITCH = PANEL_W + PANEL_T;            // distance between room centres
        constexpr float STOREY = PANEL_H + SLAB_T;

        int add(std::vector<Slot>& slots, Kind kind, float x, float z, float yaw, int storey,
                std::vector<int> supports = {}) {
            const float base = yard::FOUNDATION_TOP + storey * STOREY;
            const float y = kind == Kind::PanelSlab ? base + PANEL_H + SLAB_T / 2 : base + PANEL_H / 2;
            slots.push_back({kind, {yard::FOUNDATION.x + x, y, yard::FOUNDATION.z + z}, yaw, storey, std::move(supports)});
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
                             "COMRADES WAIT IN RAIN STOP BUILD SHELTER STOP THREE WALLS ONE ROOF STOP", 600, 0.30f, 800, {}};
            {
                auto& s = shelter.slots;
                const int back = add(s, Kind::PanelWall, 0, -h, 0, 0);
                const int left = add(s, Kind::PanelWall, -h, 0, SIDE, 0);
                const int right = add(s, Kind::PanelWall, h, 0, SIDE, 0);
                add(s, Kind::PanelSlab, 0, 0, 0, 0, {back, left, right});
            }
            list.push_back(shelter);

            Contract bulb{"Housing Unit \"Little Bulb\"",
                          "FAMILY OF SIX DELIGHTED TO RECEIVE ONE ROOM STOP INCLUDE DOOR STOP WINDOW ALSO STOP", 840, 0.40f, 1500, {}};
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
                           "STAIRS NOT YET APPROVED STOP BUILD TWO ROOMS ANYWAY STOP ONIONS MUST STAY DRY STOP", 1200, 0.50f, 2800, {}};
            add_flat(stair.slots, 0, {});
            list.push_back(stair);

            Contract plan{"Five-Year Plan in One Afternoon",
                          "TWO FLOORS STOP FOUR ROOMS STOP MINISTER VISITS AT SUPPER STOP NO EXCUSES STOP", 1800, 0.55f, 6000, {}};
            {
                const std::vector<int> roofs = add_flat(plan.slots, 0, {});
                add_flat(plan.slots, 1, roofs);
            }
            list.push_back(plan);

            Contract freeplay{"Free Yard",
                              "NO ORDERS TODAY STOP THE MINISTRY IS ON HOLIDAY STOP BUILD WHAT YOU LIKE STOP", 0, 0.0f, 0, plan.slots};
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
        const float factor = std::max(0.0f, 1.0f - late_minutes * LATE_PENALTY_PER_MIN) * (0.5f + st->quality);
        st->pay = int32_t(std::lround(float(c.base_pay) * factor * (good ? 1.0f : 0.5f)));
    }

    // --- interaction ------------------------------------------------------------------------------
    namespace {
        float flat_distance(glm::vec3 a, glm::vec3 b) { return glm::length(glm::vec2(a.x - b.x, a.z - b.z)); }
    }

    Interaction find_interaction(const GameState& s, int player) {
        const Player& p = s.players[player];
        Interaction best;
        if (!p.active || p.knocked > 0.0f || (p.flags & PlayerCrane)) return best;
        const Prop* held = find_prop(s, p.held);
        const glm::vec3 fwd = forward_of(p.yaw);
        float best_score = 1e9f;

        const auto consider = [&](Act act, int index, glm::vec3 at, float reach) {
            const float d = flat_distance(p.pos, at);
            if (d > reach) return;
            glm::vec3 to = at - p.pos;
            to.y = 0.0f;
            const float facing = glm::length(to) > 0.01f ? glm::dot(glm::normalize(to), fwd) : 1.0f;
            const float value = d - facing * 0.8f;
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

    uint16_t find_grab_target(const GameState& s, int player) {
        const Player& p = s.players[player];
        const glm::vec3 chest = p.pos + glm::vec3(0, 0.25f, 0);
        const glm::vec3 fwd = forward_of(p.yaw);
        uint16_t best = 0;
        float best_score = 1e9f;
        for (const Prop& prop : s.props) {
            if (prop.flags & (PropSlotted | PropOnCrane)) continue;
            if ((prop.flags & PropHeld) && !is_panel(prop.kind)) continue;   // only panels are carried together
            const glm::vec3 at = closest_point(prop, chest);
            const float d = glm::distance(at, chest);
            if (d > GRAB_REACH) continue;
            glm::vec3 to = at - chest;
            to.y = 0.0f;
            const float facing = glm::length(to) > 0.05f ? glm::dot(glm::normalize(to), fwd) : 1.0f;
            if (facing < 0.1f && d > 0.5f) continue;
            const float value = d - facing * 0.8f;
            if (value < best_score) { best_score = value; best = prop.id; }
        }
        return best;
    }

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
        if (was_grounded && m->vel_y <= 0.0f) {
            m->vel_y = (!frozen && (in.buttons & BtnJump)) ? RAT_JUMP : -0.5f;
        } else {
            m->vel_y = std::max(-30.0f, m->vel_y - 9.81f * dt);
        }
        const glm::vec3 before = physics::character_position(w, c);
        physics::character_update(w, c, {wish.x, m->vel_y, wish.z}, dt, ignore_body);
        const glm::vec3 after = physics::character_position(w, c);
        if (out_vel) *out_vel = (after - before) / dt;
        const bool grounded = physics::character_grounded(c);
        const bool landed = grounded && !was_grounded && m->vel_y < -2.0f;
        if (grounded && m->vel_y < 0.0f) m->vel_y = -0.5f;
        return landed;
    }
}
