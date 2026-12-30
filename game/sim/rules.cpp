#include "rules.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <memory>

#include <glm/gtc/constants.hpp>

namespace rats {
    using physics::BoxPart;
    using namespace tune;

    // --- hitboxes from models ---------------------------------------------------------------------
    namespace {
        const glm::vec3 TUB_HALF{0.42f, 0.16f, 0.42f};
        std::string g_assets = "assets";
        std::map<std::string, std::unique_ptr<physics::CollisionMesh>> g_meshes;   // addresses stay put

        void wall(physics::World* w, glm::vec3 center, glm::vec3 half) {
            const BoxPart part{glm::vec3(0.0f), half};
            physics::BoxBodyDesc d;
            d.parts = &part;
            d.part_count = 1;
            d.pos = center;
            d.type = physics::Static;
            d.user = STATIC_USER;
            physics::body_create(w, d);
        }

        void place(physics::World* w, const char* model, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0), float scale = 1.0f) {
            physics::MeshBodyDesc d;
            d.mesh = model_mesh(model);
            d.pos = pos;
            d.rot = rot;
            d.scale = scale;
            d.user = STATIC_USER;
            if (d.mesh) physics::body_create_mesh(w, d);
        }
    }

    void set_assets(const std::string& dir) {
        if (dir == g_assets) return;
        g_assets = dir;
        g_meshes.clear();
    }

    const physics::CollisionMesh* model_mesh(const char* model) {
        std::unique_ptr<physics::CollisionMesh>& mesh = g_meshes[model];
        if (!mesh) {
            mesh = std::make_unique<physics::CollisionMesh>();
            physics::collision_mesh_load(mesh.get(), (g_assets + "/models/" + model + ".glb").c_str());
        }
        return mesh->indices.empty() ? nullptr : mesh.get();
    }

    // --- the yard ---------------------------------------------------------------------------------
    int level_of(const GameState& s) { return s.bureau ? BUREAU : int(s.contract.id); }
    Land land_of(const GameState& s) { return s.bureau ? Land::Bureau : contract_of(s).land; }
    const Contract& contract_of(const GameState& s) { return contract_at(s.contract.id); }
    const World& world_at(int level) { 
        if (level == BUREAU) return classic_world(Land::Bureau);
        const Contract& c = contract_at(level);
        return c.world ? *c.world : classic_world(c.land);
    }
    const World& world_of(const GameState& s) { return world_at(level_of(s)); }
    const Base& base_of(const GameState& s) { return world_of(s).base; }
    glm::vec3 spawn_point(const GameState& s, int player) {
        return base_of(s).spawn + glm::vec3(s.bureau ? float(player / 2) * 0.8f : float(player) - 1.5f, 0.0f, s.bureau ? float(player % 2) * -0.7f : 0.0f);
    }

    std::vector<StaticThing> level_things(int level) {
        std::vector<StaticThing> out;
        if (level == BUREAU) {
            const glm::vec3 o(0.0f);
            return {{"bureau", o}, {"bureau_desk", o}, {"bureau_banners", o}, {"bureau_carpet", o}, {"bureau_stool", BUREAU_STOOL},
                    {"bureau_map", {1.25f, 0, -1.27f}}, {"bureau_cabinet", {2.35f, 0, -1.29f}}, {"bureau_lamp", {-0.2f, 2.23f, 0}},
                    {"bureau_window", {0.0f, 0, 1.28f}}, {"bureau_table", {2.0f, 0, 1.29f}, 1.0f, glm::pi<float>()}, {"bureau_door", {2.97f, 0, 0}}};
        }
        const Contract& c = contract_at(level);
        const World& world = world_at(level);
        const Base& b = world.base;
        out = {{"pile_cement", b.cement}, {"rebar_rack", b.rebar}, {"tap", b.tap, 1.0f, b.tap_yaw}, {"tool_rack", rack_at(b)}, {"cigarette_machine", machine_at(b)},
               {"scrap_bin", b.scrap}, {"site_office", b.office}};
        if (c.pads.empty()) out.push_back({foundation_model(c), c.site});
        for (const glm::vec3& pad : c.pads) out.push_back({"foundation_tile", pad});
        if (world.river) out.push_back({"bridge", world.bridge});
        for (const Heap& h : b.heaps) out.push_back({h.kind == Kind::Sand ? "pile_sand" : "pile_gravel", h.pos, h.scale});
        for (const glm::vec3& plot : b.plots) if (plot != c.site) out.push_back({"foundation", plot});
        for (const glm::vec3& at : scaffold_modules(c)) out.push_back({"scaffold", at});
        if (!c.lamps.empty()) {
            const PowerPlace p = power_place(c);
            out.push_back({"power_post", p.post, 1.0f, p.yaw});
            out.push_back({"cable_drum", p.drum, 1.0f, p.yaw});
            out.push_back({"lamp_crate", p.crate, 1.0f, p.yaw});
        }
        return out;
    }

    glm::vec3 rack_at(const Base& b) { return b.office + glm::vec3(0.0f, 0.0f, -1.1f); }
    glm::vec3 hook_at(const Base& b, int i) { return rack_at(b) + glm::vec3(-0.35f + 0.7f * float(i), 1.15f, -0.14f); }
    glm::vec3 machine_at(const Base& b) { return b.office + glm::vec3(-1.62f, 0.0f, -1.1f); }
    glm::vec3 drawer_at(const Base& b, Brand brand) { return machine_at(b) + glm::vec3(brand == Brand::RoteFackel ? 0.225f : -0.225f, 0.34f, -0.25f); }
    const char* brand_name(Brand brand) { return brand == Brand::RoteFackel ? "Rote Fackel" : brand == Brand::DerStahlmann ? "Der Stahlmann" : ""; }
    glm::quat hook_pose() { return glm::angleAxis(-glm::half_pi<float>(), glm::vec3(1, 0, 0)); }
    glm::vec3 mixer_mouth(const Prop& mixer) { return mixer.pos + mixer.rot * MIXER_MOUTH; }
    glm::vec3 tub_spot(const Base& b) { return rack_at(b) + glm::vec3(1.4f, TUB_HALF.y + 0.01f, -0.5f); }
    glm::vec3 bucket_spot(const Base& b, int i) { return rack_at(b) + glm::vec3(-0.675f + 0.45f * float(i), 0.41f, -0.3f); }

    void build_level(physics::World* w, int level) {
        for (const StaticThing& t : level_things(level)) place(w, t.model, t.pos, yaw_quat(t.yaw), t.scale);
        if (level == BUREAU) {
            // nobody leaves (BUR-01): solid walls behind the ones of the model
            const glm::vec3 h = BUREAU_HALF;
            wall(w, {0, -0.5f, 0}, {h.x + 1, 0.5f, h.z + 1});
            wall(w, {0, 2 * h.y + 0.5f, 0}, {h.x + 1, 0.5f, h.z + 1});
            for (float s : {-1.0f, 1.0f}) {
                wall(w, {s * (h.x + 0.5f), h.y, 0}, {0.5f, h.y, h.z + 1});
                wall(w, {0, h.y, s * (h.z + 0.5f)}, {h.x, h.y, 0.5f});
            }
            return;
        }
        const World& where = world_at(level);
        const std::vector<glm::vec3>& land = terrain_mesh(where).verts;
        std::vector<uint32_t> index(land.size());
        for (size_t i = 0; i < index.size(); i++) index[i] = uint32_t(i);
        physics::body_create_from_mesh(w, land.data(), sizeof(glm::vec3), uint32_t(land.size()), index.data(),
                                       uint32_t(index.size()), glm::vec3(0.0f), glm::quat(1, 0, 0, 0),
                                       physics::Static, 1.0f, 0.8f, STATIC_USER);
        // the edge of the world
        for (float s : {-WORLD_HALF, WORLD_HALF}) {
            wall(w, {s, 20.0f, 0}, {1.0f, 30.0f, WORLD_HALF});
            wall(w, {0, 20.0f, s}, {WORLD_HALF, 30.0f, 1.0f});
        }
        for (const Placed& p : scenery(where))
            if (decor_solid(p.kind)) place(w, decor_model(p.kind), p.pos, decor_rotation(p), p.scale);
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
            case Kind::Tub: return {{{0, 0, 0}, TUB_HALF}};
            case Kind::Lamp: return {{{0, 0, 0}, {0.16f, 0.17f, 0.16f}}};
            case Kind::Plug: return {{{0, 0, 0}, {0.05f, 0.05f, 0.1f}}};
            case Kind::Drill: return {{{0, 0, -0.02f}, {0.06f, 0.14f, 0.22f}}};
            case Kind::Mixer:                                  // chassis, drum, motor; origin on the ground
                return {{{0, 0.28f, 0.05f}, {0.44f, 0.26f, 0.56f}}, {{0, 0.86f, 0.0f}, {0.34f, 0.32f, 0.3f}}, {{0, 0.72f, 0.42f}, {0.2f, 0.18f, 0.16f}}};
            case Kind::PanelWall: return {{{0, 0, 0}, {hw, hh, ht}}};
            case Kind::PanelDoor:                              // opening 1.0 x 1.55
                return {{{-0.85f, 0, 0}, {0.35f, hh, ht}}, {{0.85f, 0, 0}, {0.35f, hh, ht}},
                        {{0, 0.775f, 0}, {0.5f, 0.225f, ht}}};
            case Kind::PanelWindow:                            // opening 1.1 x 0.8
                return {{{-0.875f, 0, 0}, {0.325f, hh, ht}}, {{0.875f, 0, 0}, {0.325f, hh, ht}},
                        {{0, -0.65f, 0}, {0.55f, 0.35f, ht}}, {{0, 0.75f, 0}, {0.55f, 0.25f, ht}}};
            case Kind::Mold:                                   // tray, rims, console, boiler; origin on the ground
                return {{{0, 0.11f, 0}, {1.42f, 0.11f, 1.42f}},
                        {{-1.37f, 0.31f, 0}, {0.05f, 0.09f, 1.42f}}, {{1.37f, 0.31f, 0}, {0.05f, 0.09f, 1.42f}},
                        {{0, 0.31f, -1.37f}, {1.32f, 0.09f, 0.05f}}, {{0, 0.31f, 1.37f}, {1.32f, 0.09f, 0.05f}},
                        {{-1.6f, 0.15f, 0}, {0.18f, 0.15f, 0.8f}}, {{-1.6f, 0.55f, 0.45f}, {0.15f, 0.25f, 0.15f}}};
            case Kind::PanelSlab: return {{{0, 0, 0}, {SLAB_W / 2, SLAB_T / 2, SLAB_W / 2}}};
            case Kind::PanelStairs: {                          // up on the left, half landing on two posts, back on the right
                std::vector<BoxPart> out;
                const auto step = [&](float x, float z, float top) {
                    const float low = std::max(0.0f, top - 0.42f);
                    out.push_back({{x, (top + low) / 2 - STAIRS_MIDDLE, z}, {0.56f, (top - low) / 2, 0.14f}});
                };
                for (int i = 1; i <= 4; i++) {
                    step(-0.61f, 0.55f - STAIR_RUN * (float(i) - 0.5f), STAIR_RISE * float(i));
                    step(0.61f, -0.55f + STAIR_RUN * (float(i) - 0.5f), LANDING + STAIR_RISE * float(i));
                }
                out.push_back({{0, LANDING - 0.125f - STAIRS_MIDDLE, -0.855f}, {1.17f, 0.125f, 0.345f}});
                for (float x : {-1.09f, 1.09f}) out.push_back({{x, 0.44f - STAIRS_MIDDLE, -1.11f}, {0.08f, 0.44f, 0.08f}});
                return out;
            }
            case Kind::PanelWell:                              // the strip in front of the stairs, thin rims, a pad in both back corners
                return {{{0, 0, 0.91f}, {SLAB_W / 2, SLAB_T / 2, 0.41f}}, {{0, 0, -1.26f}, {SLAB_W / 2, SLAB_T / 2, 0.06f}},
                        {{-1.26f, 0, -0.35f}, {0.06f, SLAB_T / 2, 0.87f}}, {{1.26f, 0, -0.35f}, {0.06f, SLAB_T / 2, 0.87f}},
                        {{-1.11f, 0, -1.11f}, {0.1f, SLAB_T / 2, 0.1f}}, {{1.11f, 0, -1.11f}, {0.1f, SLAB_T / 2, 0.1f}}};
            case Kind::PanelSlab2: return {{{0, 0, 0}, {SLAB_W, SLAB_T / 2, SLAB_W / 2}}};
            case Kind::PanelWall2: return {{{0, 0, 0}, {WIDE_W / 2, hh, ht}}};
            case Kind::PanelDoor2:                             // two ordinary ones and the pillar between them
            case Kind::PanelWindow2: {
                std::vector<BoxPart> out = {{{0, 0, 0}, {ht, hh, ht}}};
                for (float x : {-PANEL_PITCH / 2, PANEL_PITCH / 2})
                    for (BoxPart b : prop_shape(narrow(k))) { b.center.x += x; out.push_back(b); }
                return out;
            }
            case Kind::MoldWide:                               // the same tray, twice as long along Z
                return {{{0, 0.11f, 0}, {1.42f, 0.11f, 2.74f}},
                        {{-1.37f, 0.31f, 0}, {0.05f, 0.09f, 2.74f}}, {{1.37f, 0.31f, 0}, {0.05f, 0.09f, 2.74f}},
                        {{0, 0.31f, -2.69f}, {1.32f, 0.09f, 0.05f}}, {{0, 0.31f, 2.69f}, {1.32f, 0.09f, 0.05f}},
                        {{-1.6f, 0.15f, 0}, {0.18f, 0.15f, 0.8f}}, {{-1.6f, 0.55f, 0.45f}, {0.15f, 0.25f, 0.15f}}};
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
            case Kind::Tub: return 18.0f;
            case Kind::Lamp: return 2.0f;
            case Kind::Plug: return 0.8f;
            case Kind::Drill: return 2.5f;
            case Kind::Mixer: return MIXER_MASS;
            case Kind::Mold: return MOLD_MASS;
            case Kind::MoldWide: return MOLD_MASS * 2.0f;
            default: return is_wide(k) ? PANEL_MASS * 2.0f : PANEL_MASS;
        }
    }

    glm::vec3 prop_half_extents(Kind k) {
        if (k == Kind::PanelStairs) return {1.17f, STAIRS_MIDDLE, 1.2f};
        if (k == Kind::PanelWell) return prop_half_extents(Kind::PanelSlab);
        if (is_panel(k) && !is_slab(k)) return {(is_wide(k) ? WIDE_W : PANEL_W) / 2, PANEL_H / 2, PANEL_T / 2};
        const BoxPart p = prop_shape(k)[0];
        return p.half + glm::abs(p.center);
    }

    const char* prop_model(Kind k) {
        static const char* names[] = {"sack", "sand", "gravel", "rebar", "bucket", "trowel",
                                      "panel_wall", "panel_window", "panel_door", "panel_slab",
                                      "panel_wall2", "panel_window2", "panel_door2", "panel_slab2", "panel_stairs", "panel_well", "mold", "mold2", "mortar_tub", "site_lamp", "cable_plug", "drill", "mixer"};
        return k < Kind::Count ? names[int(k)] : "sack";
    }

    uint32_t make_prop_body(physics::World* w, const Prop& prop, physics::BodyType type) {
        if (prop.flags & PropSlotted) {
            physics::MeshBodyDesc d;
            d.mesh = model_mesh(prop_model(prop.kind));
            d.pos = prop.pos;
            d.rot = prop.rot;
            d.friction = 0.6f;
            d.user = STATIC_USER;
            if (d.mesh) return physics::body_create_mesh(w, d);
        }
        if (prop.flags & PropHung) type = physics::Kinematic;     // stays on its hook until somebody takes it
        const std::vector<BoxPart> parts = prop_shape(prop.kind);
        physics::BoxBodyDesc d;
        d.parts = parts.data();
        d.part_count = uint32_t(parts.size());
        d.pos = prop.pos;
        d.rot = prop.rot;
        d.type = type;
        d.mass = prop_mass(prop.kind, prop.content);
        if (prop.kind == Kind::Mixer) d.com_offset = {0.0f, -0.25f, 0.0f};     // the drum is thin sheet, the chassis is not
        d.friction = rolls(prop.kind) ? MOLD_BRAKED : is_panel(prop.kind) ? 0.6f : 0.8f;
        d.continuous = type == physics::Dynamic;          // the ground is a thin mesh
        return physics::body_create(w, d);
    }

    const char* kind_name(Kind k) {
        static const char* names[] = {"cement sack", "sand", "gravel", "rebar", "bucket", "trowel",
                                      "wall panel", "window panel", "door panel", "floor slab",
                                      "wide wall", "double window", "double door", "wide slab", "stairs", "stairwell", "mold", "wide mold", "mortar tub", "lamp", "cable plug", "drill", "small mixer"};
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
    const char* vehicle_name(VehicleKind kind) {
        static const char* names[] = {"mobile crane", "cement truck", "excavator", "cargo truck", "ultra heavy crane"};
        return int(kind) < VEHICLE_KINDS ? names[int(kind)] : "vehicle";
    }

    const std::vector<Machine>& machines() {
        static const std::vector<Machine> list = {
            {"mobile crane", VehicleKind::Crane, 1, 45000, "Lifts anything the bureau has ever cast."},
            {"cement truck", VehicleKind::Truck, 1, 30000, "Mixes on the way. Do not fall in."},
            {"excavator", VehicleKind::Digger, 1, 18000, "Four sacks of sand in one scoop."},
            {"cargo truck", VehicleKind::Cargo, 1, 12000, "Carries panels and molds to the building."},
            {"long-boom crane", VehicleKind::Crane, 2, 90000, "Reaches 21 metres and winds its rope faster."},
            {"jumbo cement truck", VehicleKind::Truck, 2, 60000, "Half as much again in the drum, and it turns faster."},
            {"deep-scoop excavator", VehicleKind::Digger, 2, 45000, "Eight sacks in one scoop, and quicker on its tracks."},
            {"express cargo truck", VehicleKind::Cargo, 2, 36000, "The same bed with a much larger engine."},
            {"ultra heavy crane", VehicleKind::Titan, 1, 180000, "Five sections slide out of its arm: 34 metres. Slow on the road, and it needs room."},
        };
        return list;
    }
    int machine_of(VehicleKind kind, uint8_t model) {
        for (size_t i = 0; i < machines().size(); i++)
            if (machines()[i].kind == kind && machines()[i].model == model) return int(i);
        return -1;
    }
    int shelf_of(int machine) {
        const VehicleKind k = machines()[size_t(machine)].kind;
        return is_crane(k) ? 0 : int(k);
    }
    namespace {
        std::vector<int> sorted_out(const Ledger* l) {                // what it owns, or all of them
            std::vector<int> out;
            for (int i = 0; i < int(machines().size()); i++) if (!l || owns(*l, i)) out.push_back(i);
            std::stable_sort(out.begin(), out.end(), [](int a, int b) { return shelf_of(a) != shelf_of(b) ? shelf_of(a) < shelf_of(b) : machines()[size_t(a)].kind < machines()[size_t(b)].kind; });   // pairs together
            return out;
        }
    }
    std::vector<int> pool_of(const Ledger& l) { return sorted_out(&l); }
    std::vector<int> shop_list() { return sorted_out(nullptr); }

    float boom_min(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_BOOM_MIN : BOOM_MIN; }
    float telescope_speed(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_TELESCOPE : BOOM_TELESCOPE; }
    float rope_max(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_ROPE_MAX : ROPE_MAX; }
    float cable_force(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_CABLE_FORCE : CABLE_FORCE; }
    float boom_max(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_BOOM_MAX : v.model > 1 ? HEAVY_BOOM_MAX : BOOM_MAX; }
    float lift_speed(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_LIFT_SPEED : v.model > 1 ? HEAVY_LIFT_SPEED : CRANE_LIFT_SPEED; }
    int drum_capacity(const Vehicle& v) { return v.model > 1 ? HEAVY_CAPACITY : TRUCK_CAPACITY; }
    float mix_speed(const Vehicle& v) { return v.model > 1 ? HEAVY_MIX : 1.0f; }
    int scoops_of(const Vehicle& v) { return v.model > 1 ? HEAVY_SCOOPS : DIG_SCOOPS; }
    float top_speed(const Vehicle& v) {
        if (v.kind == VehicleKind::Titan) return TITAN_SPEED;
        const bool fast = v.model > 1 && (v.kind == VehicleKind::Cargo || v.kind == VehicleKind::Digger);
        return (v.kind == VehicleKind::Digger ? DIGGER_SPEED : DRIVE_SPEED) * (fast ? HEAVY_DRIVE : 1.0f);
    }

    Loadout usual_loadout(const Ledger& l, const Contract& c) {
        Loadout out;
        std::fill(std::begin(out.machine), std::end(out.machine), uint8_t(0));
        for (int k = 0; k < VEHICLE_KINDS; k++)
            for (const uint8_t model : {2, 1})
                if (const int m = machine_of(VehicleKind(k), model); owns(l, m)) { out.machine[m] = 1; break; }
        clamp_loadout(&out, c);
        return out;
    }

    void clamp_loadout(Loadout* l, const Contract& c) {
        int places_left = VEHICLES;
        for (uint8_t& n : l->machine) { n = uint8_t(std::min<int>(n, places_left)); places_left -= n; }
        const int places = glm::clamp(c.molds, 1, MOLDS);
        l->wide = uint8_t(std::min<int>(l->wide, std::min(WIDE_MOLDS, places - 1)));
        l->molds = uint8_t(glm::clamp<int>(l->molds, 1, places - l->wide));
        l->buckets = uint8_t(glm::clamp<int>(l->buckets, 1, tune::BUCKETS));
        l->trowels = uint8_t(glm::clamp<int>(l->trowels, 1, TROWELS));
    }

    bool toggle_machine(Loadout* l, const Ledger& book, int machine) {
        if (change_machine(l, book, machine, 1)) return true;
        if (!owns(book, machine) || !l->machine[machine]) return false;
        l->machine[machine] = 0;
        return true;
    }

    int machines_in(const Loadout& l) {
        int n = 0;
        for (uint8_t m : l.machine) n += m;
        return n;
    }

    bool change_machine(Loadout* l, const Ledger& book, int machine, int step) {
        if (!owns(book, machine)) return false;
        const int now = l->machine[machine] + step;
        if (now < 0 || now > owned_of(book, machine) || (step > 0 && machines_in(*l) >= VEHICLES)) return false;
        l->machine[machine] = uint8_t(now);
        return true;
    }

    std::array<int, VEHICLES> line_up(const Loadout& l) {
        std::array<int, VEHICLES> out;
        out.fill(-1);
        int left[MACHINES];
        std::copy(std::begin(l.machine), std::end(l.machine), left);
        for (int k = 0; k < VEHICLE_KINDS; k++)
            for (const uint8_t model : {2, 1})
                if (const int m = machine_of(VehicleKind(k), model); m >= 0 && left[m] > 0) { out[size_t(k)] = m; left[m]--; break; }
        // the others where there is room; the one right beside the container is the narrowest
        constexpr int ORDER[] = {4, 5, 3, 0, 1, 2};
        static_assert(std::size(ORDER) == VEHICLES);
        for (int m = 0; m < MACHINES; m++)
            for (; left[m] > 0; left[m]--) {
                const auto free = std::find_if(std::begin(ORDER), std::end(ORDER), [&](int i) { return out[size_t(i)] < 0; });
                if (free == std::end(ORDER)) return out;
                out[size_t(*free)] = m;
            }
        return out;
    }

    glm::vec3 parking_spot(const Base& b, int place, VehicleKind kind) {
        glm::vec3 at = b.parking[place];
        float half = 0.0f;
        for (const BoxPart& p : vehicle_shape(kind)) half = std::max(half, std::fabs(p.center.x) + p.half.x);
        const glm::vec3 d = at - b.office;                            // the container is 4.8 m long and stands along x
        if (std::fabs(std::sin(b.parking_yaw[place])) > 0.5f || std::fabs(d.z) > 6.0f) return at;
        const float need = 2.4f + half + 0.3f;
        if (std::fabs(d.x) < need) at.x = b.office.x + (d.x < 0.0f ? -need : need);
        return at;
    }

    bool change_loadout(Loadout* l, const Contract& c, int row, int step) {
        const auto same = [](const Loadout& a, const Loadout& b) {
            return a.molds == b.molds && a.wide == b.wide && a.buckets == b.buckets && a.trowels == b.trowels;
        };
        const Loadout before = *l;
        const auto move = [step](uint8_t v) { return uint8_t(std::max(0, int(v) + step)); };
        if (row == LoadMolds) {
            if (step > 0 && l->molds + l->wide >= c.molds && l->wide > 0) l->wide--;
            l->molds = move(l->molds);
        } else if (row == LoadWide) {
            if (step > 0 && l->wide < WIDE_MOLDS && l->molds + l->wide >= c.molds && l->molds > 1) l->molds--;
            l->wide = move(l->wide);
        } else if (row == LoadBuckets) l->buckets = move(l->buckets);
        else if (row == LoadTrowels) l->trowels = move(l->trowels);
        clamp_loadout(l, c);
        return !same(before, *l);
    }

    std::vector<BoxPart> vehicle_shape(VehicleKind kind) {
        switch (kind) {
            case VehicleKind::Crane:
                return {{{0, 0.8f, 0.09f}, {0.85f, 0.15f, 2.59f}}, {{0, 1.2f, -1.9f}, {0.85f, 0.3f, 0.6f}}, {{0, 1.95f, -1.3f}, {0.85f, 0.45f, 0.06f}},
                        {{0, 2.44f, -1.89f}, {0.9f, 0.05f, 0.66f}},                                               // roof
                        {{0, 1.55f, 1.5f}, {0.7f, 0.5f, 0.9f}}, {{0, 2.4f, 1.6f}, {0.42f, 0.35f, 0.6f}}};         // house, winch
            case VehicleKind::Truck:
                return {{{0, 0.8f, 0}, {0.85f, 0.15f, 2.5f}}, {{0, 1.2f, -1.9f}, {0.85f, 0.3f, 0.6f}}, {{0, 1.95f, -1.3f}, {0.85f, 0.45f, 0.06f}},
                        {{0, 2.42f, -1.9f}, {0.88f, 0.05f, 0.63f}}, {{0, 1.7f, 0.5f}, {0.6f, 0.6f, 1.2f}}};
            case VehicleKind::Cargo:
                return {{{0, 0.85f, 0}, {0.6f, 0.15f, 3.4f}},                                                     // frame
                        {{0, 1.3f, -2.75f}, {0.7f, 0.35f, 0.65f}}, {{0, 0.9f, -3.45f}, {1.15f, 0.12f, 0.12f}},    // bonnet, bumper
                        {{0, 1.25f, -1.5f}, {0.95f, 0.35f, 0.58f}}, {{0, 2.0f, -0.96f}, {0.95f, 0.45f, 0.05f}},   // cab, its rear wall
                        {{0, 2.46f, -1.55f}, {0.98f, 0.06f, 0.66f}},                                              // roof
                        {{0, 1.1f, 1.45f}, {1.6f, 0.05f, 2.05f}},                                                 // bed
                        {{-1.56f, 1.45f, 1.45f}, {0.04f, 0.3f, 2.05f}}, {{1.56f, 1.45f, 1.45f}, {0.04f, 0.3f, 2.05f}},
                        {{0, 1.55f, -0.56f}, {1.6f, 0.4f, 0.04f}}, {{0, 1.25f, 3.46f}, {1.52f, 0.1f, 0.04f}},      // headboard, tail lip
                        {{0, 0.6f, 3.62f}, {0.7f, 0.05f, 0.16f}}};                                                // step
            case VehicleKind::Titan:
                return {{{0, 0.95f, 0}, {1.15f, 0.2f, 4.0f}},                                                     // carrier
                        {{0, 1.55f, -3.3f}, {1.15f, 0.4f, 0.8f}}, {{0, 2.4f, -2.55f}, {1.1f, 0.4f, 0.05f}},       // cab, its rear wall
                        {{0, 2.85f, -3.3f}, {1.2f, 0.07f, 0.83f}},                                                // roof
                        {{0, 1.5f, -2.0f}, {0.85f, 0.36f, 0.36f}},                                                // engine
                        {{0, 1.95f, 2.45f}, {0.95f, 0.6f, 1.5f}}, {{0, 2.9f, 1.9f}, {0.55f, 0.5f, 0.5f}}};        // house, pivot of the arm
            default:
                return {{{0, 0.5f, 0}, {0.95f, 0.22f, 1.35f}}, {{0, 1.2f, 0.25f}, {0.75f, 0.45f, 0.85f}}};
        }
    }

    std::vector<physics::WheelDesc> vehicle_wheels(VehicleKind kind) {
        std::vector<physics::WheelDesc> out;
        const auto axle = [&](float z, float radius, bool steer, bool drive, float half = 0.85f) {
            for (float x : {-half, half}) out.push_back({{x, radius + 0.3f, z}, radius, 0.28f, steer, drive});
        };
        if (kind == VehicleKind::Digger) {
            for (float z : {-1.05f, -0.35f, 0.35f, 1.05f}) axle(z, 0.33f, false, true);
        } else if (kind == VehicleKind::Cargo) {
            axle(-2.7f, 0.5f, true, true, 1.08f);
            axle(1.5f, 0.5f, false, true, 1.08f);
            axle(2.65f, 0.5f, false, true, 1.08f);
        } else if (kind == VehicleKind::Titan) {
            for (float z : {-2.9f, -1.75f}) axle(z, 0.55f, true, true, 1.05f);
            for (float z : {1.6f, 2.75f}) axle(z, 0.55f, false, true, 1.05f);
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
        switch (v.kind) {
            case VehicleKind::Crane: return from_vehicle(v, {-0.4f, 1.75f, -1.8f});
            case VehicleKind::Truck: return from_vehicle(v, {-0.4f, 1.75f, -1.8f});
            case VehicleKind::Cargo: return from_vehicle(v, {-0.45f, 1.95f, -1.45f});
            case VehicleKind::Titan: return from_vehicle(v, {-0.55f, 2.15f, -3.1f});
            default: return from_vehicle(v, yaw_quat(v.swing) * glm::vec3(-0.45f, 1.85f, -0.15f));
        }
    }
    glm::quat vehicle_seat(const GameState& s, int i) {
        const Vehicle& v = s.vehicles[i];
        return v.kind == VehicleKind::Digger ? v.rot * yaw_quat(v.swing) : v.rot;
    }
    glm::vec3 vehicle_closest(const Vehicle& v, glm::vec3 p) {
        return from_vehicle(v, closest_in(vehicle_shape(v.kind), glm::inverse(v.rot) * (p - v.pos)));
    }
    void rest_arm(Vehicle& v) {
        v.swing = 0.0f;
        v.working = false;
        if (is_crane(v.kind)) { v.lift = v.kind == VehicleKind::Titan ? BOOM_LOW : 0.3f; v.reach = boom_min(v); v.hoist.rope = 1.5f; }
        if (v.kind == VehicleKind::Digger) { v.lift = 1.0f; v.reach = 2.6f; }
    }
    glm::vec3 boom_pivot(const Vehicle& v) { return v.kind == VehicleKind::Titan ? TITAN_PIVOT : BOOM_PIVOT; }
    glm::vec3 boom_tip(const Vehicle& v) {
        return from_vehicle(v, boom_pivot(v) + yaw_quat(v.swing) * glm::vec3(0, std::sin(v.lift) * v.reach, -std::cos(v.lift) * v.reach));
    }
    glm::vec3 chute_tip(const Vehicle& v) {
        return from_vehicle(v, CHUTE_PIVOT + yaw_quat(v.swing) * glm::vec3(0, -0.4f, 1.9f));
    }
    glm::vec3 hopper(const Vehicle& v) { return from_vehicle(v, {0.0f, 1.9f, 2.2f}); }
    glm::vec3 bucket_at(const Vehicle& v) { return from_vehicle(v, yaw_quat(v.swing) * glm::vec3(0, v.lift, -v.reach)); }

    int mold_of(const GameState& s, uint16_t prop) {
        for (int i = 0; i < MOLDS; i++) if (prop && s.molds[i].prop == prop) return i;
        return -1;
    }

    bool over_mold(const Prop& mold, glm::vec3 p, float half) {
        const glm::vec3 local = glm::inverse(mold.rot) * (p - mold.pos);
        const float more = is_wide(mold.kind) ? PANEL_PITCH / 2 : 0.0f;
        return std::fabs(local.x) < half && std::fabs(local.z) < half + more && local.y > -0.05f && local.y < 1.9f;
    }

    glm::quat cast_pose(Kind panel) {
        if (panel == Kind::PanelStairs) return glm::quat(1, 0, 0, 0);      // cast standing up
        const glm::quat along = is_wide(panel) ? yaw_quat(glm::half_pi<float>()) : glm::quat(1, 0, 0, 0);
        return is_slab(panel) ? along : along * glm::angleAxis(-glm::half_pi<float>(), glm::vec3(1, 0, 0));
    }

    std::vector<glm::vec3> lift_points(Kind k) {
        if (is_mold(k)) {
            const float z = is_wide(k) ? 2.72f : 1.4f;
            return {{0, 1.6f, 0}, {1.4f, 0.35f, 0}, {-1.4f, 0.35f, 0}, {0, 0.35f, z}, {0, 0.35f, -z}};
        }
        if (k == Kind::Mixer) return {{0, 1.55f, 0}};
        if (k == Kind::PanelStairs) return {{0.03f, 1.45f, -0.3f}};              // above its centre of mass
        if (k == Kind::PanelWell) return {{0, 0.7f, 0.33f}};
        const glm::vec3 h = prop_half_extents(k);
        if (is_slab(k)) return {{0, 0.7f, 0}, {h.x - 0.1f, 0, 0}, {-h.x + 0.1f, 0, 0}, {0, 0, h.z - 0.1f}, {0, 0, -h.z + 0.1f}};
        if (is_panel(k)) return {{0, h.y + 0.3f, 0}, {h.x - 0.1f, h.y - 0.1f, 0}, {-h.x + 0.1f, h.y - 0.1f, 0}};
        if (k == Kind::Rebar) return {{0, 0.4f, 0}, {h.x, 0, 0}, {-h.x, 0, 0}};
        return {{0, h.y + 0.1f, 0}};
    }

    // --- building plans ---------------------------------------------------------------------------
    int snap_slot(const GameState& s, const Prop& panel) { return snap_slots(s, panel)[0]; }

    std::array<int, 2> snap_slots(const GameState& s, const Prop& panel) {
        std::array<int, 2> best = {-1, -1};
        if (!is_panel(panel.kind)) return best;
        const Contract& c = contract_of(s);
        const float cos_limit = std::cos(glm::radians(SNAP_ANGLE_DEG));
        const glm::vec3 up = panel.rot * glm::vec3(0, 1, 0);
        const glm::vec3 side = panel.rot * glm::vec3(1, 0, 0);
        const Kind wanted = narrow(panel.kind);
        const auto free = [&](int i) { return !s.slots[size_t(i)].prop && slot_open(c, s.slots, i); };
        float best_dist = SNAP_DIST;
        for (int i = 0; i < int(c.slots.size()); i++) {
            const Slot& slot = c.slots[size_t(i)];
            if (slot.kind != wanted || !free(i)) continue;
            if (is_wide(panel.kind)) {
                // the same rules, for a pair of slots in a row and the middle between them
                for (const glm::vec3& along : {glm::vec3(1, 0, 0), glm::vec3(0, 0, 1)}) {
                    if (!is_slab(wanted) && std::fabs(glm::dot(along, yaw_quat(slot.yaw) * glm::vec3(1, 0, 0))) < 0.9f) continue;
                    if (std::fabs(glm::dot(side, along)) < cos_limit || (is_slab(wanted) ? std::fabs(up.y) : up.y) < cos_limit) continue;
                    const int next = next_slot(c, i, along);
                    const float d = glm::distance(panel.pos, slot.pos + along * (PANEL_PITCH / 2));
                    if (next < 0 || !free(next) || d > best_dist) continue;
                    best = {i, next};
                    best_dist = d;
                }
                continue;
            }
            glm::vec3 off = panel.pos - slot.pos;
            if (slot.kind == Kind::PanelStairs && off.y > 0.0f) off.y = std::max(0.0f, off.y - STAIRS_DROP);      // a tight shaft: they slide down between the walls
            const float d = glm::length(off);
            if (d > best_dist) continue;
            const glm::vec3 axis = yaw_quat(slot.yaw) * glm::vec3(1, 0, 0);
            if (has_front(slot.kind)) {
                // the front has to face the right way; the slab may still lie either face up
                if ((is_slab(slot.kind) ? std::fabs(up.y) : up.y) < cos_limit) continue;
                if (glm::dot(panel.rot * glm::vec3(0, 0, 1), yaw_quat(slot.yaw) * glm::vec3(0, 0, 1)) < cos_limit) continue;
            } else if (slot.kind == Kind::PanelSlab) {
                // flat, either face up, any quarter turn
                if (std::fabs(up.y) < cos_limit) continue;
                if (std::max(std::fabs(side.x), std::fabs(side.z)) < cos_limit) continue;
            } else if (up.y < cos_limit || std::fabs(glm::dot(side, axis)) < cos_limit) {
                continue;
            }
            best = {i, -1};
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
        // a minute, or a hundredth of a deadline that is hours away
        const float late_minutes = on_time ? 0.0f : std::ceil((st->time - c.deadline) / std::max(60.0f, c.deadline * LATE_SHARE));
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
        if (!p.active || p.dead > 0.0f || p.knocked > 0.0f || p.vehicle != NOBODY) return best;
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

        if (s.bureau) {
            if (s.desk.user == NOBODY) consider(Act::Computer, 0, BUREAU_SCREEN, REACH * 0.8f);
            consider(Act::LockedDoor, 0, BUREAU_DOOR, REACH * 0.6f);
            return best;
        }
        const Base& base = base_of(s);
        if (!held) {
            consider(Act::TakeCement, 0, base.cement, REACH);
            consider(Act::TakeSand, 0, base.sand, REACH);
            consider(Act::TakeGravel, 0, base.gravel, REACH);
            consider(Act::TakeRebar, 0, base.rebar, REACH);
            for (const Brand brand : {Brand::RoteFackel, Brand::DerStahlmann}) consider(Act::Cigarette, int(brand), drawer_at(base, brand), REACH * 0.7f);
        }
        const bool empty_bucket = held && held->kind == Kind::Bucket && held->content == Content::Empty;
        if (empty_bucket) consider(Act::FillWater, 0, base.tap, REACH);

        const auto mixer = [&](const Mixer& m, int which, glm::vec3 in, glm::vec3 out) {
            if (m.state == MixerState::Loading && m.count[IngCement] > 0 && !held) consider(Act::StartMixer, which, in, REACH);
            if (m.state == MixerState::Ready && empty_bucket) consider(Act::FillConcrete, which, out, REACH);
        };
        for (int i = 0; i < VEHICLES; i++)
            if (const Vehicle& v = s.vehicles[i]; v.model && v.kind == VehicleKind::Truck && glm::length(v.vel) < 1.0f) mixer(v.mixer, i, hopper(v), chute_tip(v));
        if (const Prop* small = find_prop(s, s.mixer.prop); small && std::fabs(small->pos.y - p.pos.y) < 2.0f)
            mixer(s.mixer.drum, HAND_MIXER, mixer_mouth(*small), mixer_mouth(*small));
        if (!held)
            for (int i = 0; i < VEHICLES; i++)
                if (s.vehicles[i].model && s.vehicles[i].driver == NOBODY && std::fabs(s.vehicles[i].pos.y - p.pos.y) < 2.5f)
                    consider(Act::Drive, i, vehicle_eye(s, i), REACH + 0.4f);

        for (int i = 0; i < MOLDS; i++) {
            const Mold& m = s.molds[i];
            const Prop* body = find_prop(s, m.prop);
            if (!body || held == body || std::fabs(body->pos.y - p.pos.y) > 2.0f) continue;
            const glm::vec3 lever = body->pos + body->rot * MOLD_LEVER, valve = body->pos + body->rot * MOLD_VALVE;
            if (m.cure >= 1.0f) consider(Act::Demold, i, lever, REACH);
            else if (m.buckets == 0) consider(Act::MoldType, i, lever, REACH);
            if (m.buckets >= buckets_for(m) && m.cure < 1.0f) consider(Act::Steam, i, valve, REACH);
        }

        if (held && held->kind == Kind::Trowel && s.tub.dollops > 0 && trowel_load(*held) < TROWEL_DOLLOPS) {
            const Prop* tub = find_prop(s, s.tub.prop);
            if (tub && std::fabs(tub->pos.y - p.pos.y) < 1.5f) consider(Act::Scoop, 0, tub->pos, REACH);
        }

        const Contract& c = contract_of(s);
        if (!c.lamps.empty()) {
            const PowerPlace place = power_place(c);
            const Cable* cable = held ? cable_of(s, held->id) : nullptr;
            const auto socket = [&](int end, glm::vec3 at) {
                if (!held) consider(Act::TakeCable, end, at, end == MAINS ? REACH : REACH * 0.6f);
                else if (cable && can_plug(s, *cable, end)) consider(Act::PlugIn, end, at, REACH);
                else if (cable && (end == MAINS || end == cable->from)) consider(Act::WindUp, end, at, REACH * 0.7f);
            };
            if (std::fabs(place.post.y - p.pos.y) < 2.0f) {
                if (!cable) consider(Act::MainSwitch, 0, place.post, REACH);
                if (!held) consider(Act::TakeLamp, 0, place.crate, REACH);
                socket(MAINS, place.drum);
            }
            for (int i = 0; i < int(c.lamps.size()); i++) {
                const float above = lamp_spot(c, i).y - p.pos.y;       // on this floor, not under the paws
                if (lamp_hung(s, i) && above > -0.2f && above < 2.2f) socket(i, lamp_spot(c, i));
            }
            // what is right under the crosshair comes first
            if (Canal unused; held && held->kind == Kind::Drill && aimed_canal(s, player, &unused)) return {Act::Drill, 0};
            if (cable && best.act != Act::PlugIn) {
                const glm::vec3 eye = eye_of(p), dir = look_dir(p.yaw, p.pitch);
                float nearest = 0.25f;
                for (int i = 0; i < int(s.power.canals.size()); i++) {
                    const Prop* panel = find_prop(s, s.power.canals[size_t(i)].panel);
                    if (!panel || !(panel->flags & PropSlotted)) continue;
                    const glm::vec3 d = canal_end(*panel, s.power.canals[size_t(i)], canal_side(*panel, eye)) - eye;
                    const float along = glm::dot(d, dir), off = glm::length(d - dir * along);
                    if (along < 0.0f || glm::length(d) > PIN_REACH || off > nearest) continue;
                    nearest = off;
                    best = {Act::Feed, i};
                }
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
            if ((prop.flags & PropSlotted) || glm::distance(prop.pos, eye) > GRAB_REACH + 3.2f) continue;
            // long and heavy things have room for several rats
            if ((prop.flags & PropHeld) && !is_heavy(prop.kind) && prop.kind != Kind::Rebar) continue;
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

    // --- movement ---------------------------------------------------------------------------------
    bool rat_move(physics::World* w, physics::Character* c, RatMotion* m, const World& world, const PlayerInput& in,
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
        const bool wading = depth > 0.25f && before.y < WATER_LEVEL + 1.0f && ground_height(world, before.x, before.z) < WATER_LEVEL;
        if (wading) {
            wish *= 0.55f;
            if (world.river) wish.z += 0.9f * std::min(1.0f, depth);      // the current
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
