// SAV-02: one line per thing, "word value value ...". Unknown words are skipped, so newer files with additions still load;
// a file that ends without "end" was cut off and is refused. Everything read is checked before it reaches the physics.
#include "save.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>

#include "sim_internal.hpp"

namespace rats {
    using namespace tune;
    using namespace detail;

    namespace {
        constexpr int SAVE_VERSION = 2;                         // 2: the small mixer, any number of each machine
        constexpr int MAX_SAVED_PROPS = MAX_SLOTS + 1000;

        struct SavedProp {
            Prop prop;
            glm::vec3 home{0.0f};
            bool fallen = false;
        };
        struct SavedMold {
            int prop = 0, rebar = 0, buckets = 0;
            Kind type = Kind::PanelWall;
            float mix = 0.0f, tamp = 0.0f, cure = 0.0f;
            bool known = false;
        };
        struct SavedVehicle {
            glm::vec3 pos{0.0f};
            glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
            float swing = 0.0f, lift = 0.0f, reach = 0.0f;
            int beacon = 0;
            Mixer mixer;
            int loads = 0;
            Kind load = Kind::Sand;
            float rope = 1.5f;
            int attached = 0, turn = 0;
            glm::vec3 grip{0.0f};
            bool known = false;
        };
        struct Saved {
            SaveSummary top;
            Loadout loadout;
            ContractState contract;
            std::vector<SavedProp> props;
            std::map<int, std::pair<int, bool>> slots;      // slot: prop, mortared
            std::map<int, int> joints;                      // of slots that are not mortared yet
            Tub tub;
            Power power;
            SavedMold molds[MOLDS];
            SavedVehicle vehicles[VEHICLES];
            std::vector<int> resting, parked;               // things and vehicles that lay or stood still
            HandMixer small;
            int next = 1;
        };

        // Reads the values of one line; `good` drops when one is missing, not a number or out of range.
        struct Line {
            std::istringstream in;
            bool good = true;

            explicit Line(const std::string& s) : in(s) {}
            int number(int low, int high) {
                int v = low;
                if (!(in >> v) || v < low || v > high) { good = false; v = low; }
                return v;
            }
            float real(float low, float high) {
                float v = low;
                if (!(in >> v) || !std::isfinite(v) || v < low || v > high) { good = false; v = low; }
                return v;
            }
            glm::vec3 point() {
                constexpr float FAR = 2.0f * WORLD_HALF;
                const float x = real(-FAR, FAR), y = real(-FAR, FAR), z = real(-FAR, FAR);
                return {x, y, z};
            }
            glm::quat turn() {
                const float w = real(-1.01f, 1.01f), x = real(-1.01f, 1.01f), y = real(-1.01f, 1.01f), z = real(-1.01f, 1.01f);
                const glm::quat q(w, x, y, z);
                if (glm::length(q) < 0.5f) { good = false; return {1, 0, 0, 0}; }
                return std::fabs(glm::length(q) - 1.0f) < 1e-5f ? q : glm::normalize(q);      // unchanged if it is fine as it is
            }
            Kind kind() {                                   // by the name of its model, which does not depend on their order
                std::string name;
                in >> name;
                for (int i = 0; i < int(Kind::Count); i++) if (name == prop_model(Kind(i))) return Kind(i);
                good = false;
                return Kind::Cement;
            }
            std::string rest() {
                std::string s;
                std::getline(in >> std::ws, s);
                return s;
            }
        };

        std::string printable(const std::string& name) {
            std::string out;
            for (char c : name) if ((unsigned char)c >= 32 && c != 127) out += c;
            return out.substr(0, 60);
        }

        bool parse(std::string_view text, Saved* out) {
            std::istringstream file{std::string(text)};
            std::string row, word;
            int version = 0;
            if (!std::getline(file, row)) return false;
            {
                std::istringstream head(row);
                if (!(head >> word >> version) || word != "SovietRats" || version < 1 || version > SAVE_VERSION) return false;
            }
            // Before version 2 a bureau had one of each at most, noted as bits, and always a crane and a cement truck. The place
            // of a vehicle was its kind.
            const bool singles = version < 2;
            if (singles) out->top.ledger.owned = {1, 1};
            const auto place = [singles](Line& l, VehicleKind kind) { return singles ? int(kind) : l.number(0, VEHICLES - 1); };
            const int contracts_known = int(contracts().size());
            const auto drum = [](Line& l, Mixer& m) {
                m.state = MixerState(l.number(0, int(MixerState::Ready)));
                for (uint8_t& n : m.count) n = uint8_t(l.number(0, HEAVY_CAPACITY));
                m.progress = l.real(0.0f, 1.0f);
                m.quality = l.real(0.0f, 1.0f);
                m.buckets_left = uint8_t(l.number(0, 255));
            };
            while (std::getline(file, row)) {
                if (!row.empty() && row.back() == '\r') row.pop_back();
                Line l(row);
                if (!(l.in >> word)) continue;
                SaveSummary& top = out->top;
                if (word == "end") return true;
                if (word == "name") top.info.name = printable(l.rest());
                else if (word == "saved") { if (!(l.in >> top.info.saved)) return false; }
                else if (word == "played") { if (!(l.in >> top.info.played) || !std::isfinite(top.info.played)) return false; }
                else if (word == "level") {
                    top.level = l.number(BUREAU, std::numeric_limits<int>::max());
                    if (top.level != BUREAU && !contract_exists(top.level)) l.good = false;
                }
                else if (word == "bulbles") top.ledger.bulbles = l.number(0, 2000000000);
                else if (word == "board") { if (!(l.in >> top.ledger.board)) return false; }
                else if (word == "orders") top.ledger.orders = l.number(0, 2000000000);
                else if (word == "owned" && singles) {
                    const int bits = l.number(0, 255) | 0b11;
                    for (int m = 0; m < 8; m++) top.ledger.owned[size_t(m)] = uint16_t(bits >> m & 1);
                } else if (word == "owned") {
                    top.ledger.owned.fill(0);
                    for (int m = 0; m < MACHINES && !(l.in >> std::ws).eof(); m++) top.ledger.owned[size_t(m)] = uint16_t(l.number(0, MAX_OWNED));
                }
                else if (word == "stars") {
                    const int id = l.number(0, contracts_known - 1);
                    top.ledger.stars[id] = uint8_t(l.number(0, 3) + 1);
                } else if (word == "loadout") {
                    std::fill(std::begin(out->loadout.machine), std::end(out->loadout.machine), uint8_t(0));
                    if (singles) {
                        for (int k = 0; k < 4; k++)
                            if (const int m = machine_of(VehicleKind(k), uint8_t(l.number(0, 2))); m >= 0) out->loadout.machine[m] = 1;
                    }
                    out->loadout.molds = uint8_t(l.number(0, MOLDS));
                    out->loadout.wide = uint8_t(l.number(0, WIDE_MOLDS));
                    out->loadout.buckets = uint8_t(l.number(0, BUCKETS));
                    out->loadout.trowels = uint8_t(l.number(0, TROWELS));
                } else if (word == "machines") {                       // after "loadout"
                    for (int m = 0; m < MACHINES && !(l.in >> std::ws).eof(); m++) out->loadout.machine[m] = uint8_t(l.number(0, VEHICLES));
                } else if (word == "contract") {
                    ContractState& c = out->contract;
                    c.time = l.real(0.0f, 1e7f);
                    c.deaths = uint8_t(l.number(0, 255));
                    c.done = l.number(0, 1);
                    c.stars = uint8_t(l.number(0, 3));
                    c.pay = l.number(0, 2000000000);
                    c.quality = l.real(0.0f, 1.0f);
                    c.home = l.real(0.0f, RETURN_SECONDS);
                } else if (word == "prop") {
                    SavedProp p;
                    p.prop.id = uint16_t(l.number(1, 65535));
                    p.prop.kind = l.kind();
                    p.prop.pos = l.point();
                    p.prop.rot = l.turn();
                    p.prop.content = Content(l.number(0, int(Content::Mortar)));
                    p.prop.quality = l.real(0.0f, 1.0f);
                    p.prop.flags = l.number(0, 1) ? uint8_t(PropHung) : uint8_t(0);
                    p.fallen = l.number(0, 1);
                    p.home = l.point();
                    if ((p.prop.kind != Kind::Bucket || p.prop.content == Content::Mortar) && (p.prop.kind != Kind::Trowel || p.prop.content != Content::Mortar)) p.prop.content = Content::Empty;
                    if (p.prop.kind != Kind::Trowel && p.prop.kind != Kind::Plug) p.prop.flags = 0;
                    if (out->props.size() >= MAX_SAVED_PROPS) return false;
                    for (const SavedProp& other : out->props) if (other.prop.id == p.prop.id) return false;
                    out->props.push_back(p);
                } else if (word == "slot") {
                    const int slot = l.number(0, MAX_SLOTS - 1), prop = l.number(1, 65535);
                    out->slots[slot] = {prop, l.number(0, 1) != 0};
                } else if (word == "joints") {
                    const int slot = l.number(0, MAX_SLOTS - 1);
                    out->joints[slot] = l.number(0, 255);
                } else if (word == "tub") {
                    Tub& t = out->tub;
                    t.prop = uint16_t(l.number(1, 65535));
                    t.cement = uint8_t(l.number(0, TUB_CEMENT));
                    t.sand = uint8_t(l.number(0, TUB_SAND));
                    t.water = uint8_t(l.number(0, TUB_WATER));
                    t.stirred = l.real(0.0f, 1.0f);
                    t.dollops = uint8_t(l.number(0, TUB_DOLLOPS + TUB_LOW));
                } else if (word == "power") {
                    out->power.on = l.number(0, 1);
                    out->power.hung = uint16_t(l.number(0, (1 << MAX_LAMPS) - 1));
                } else if (word == "cable") {
                    Cable c;
                    c.from = int8_t(l.number(MAINS, MAX_LAMPS - 1));
                    c.to = int8_t(l.number(LOOSE, MAX_LAMPS - 1));
                    c.plug = uint16_t(l.number(0, 65535));
                    c.bends.resize(size_t(l.number(0, CABLE_BENDS)));
                    for (Bend& b : c.bends) b.pos = l.point();
                    if (out->power.cables.size() >= size_t(MAX_CABLES)) return false;
                    out->power.cables.push_back(c);
                } else if (word == "fixed") {                 // which bends of the cable above are pins and canals
                    if (out->power.cables.empty()) return false;
                    std::vector<Bend>& bends = out->power.cables.back().bends;
                    const int which = l.number(0, CABLE_BENDS - 1);
                    if (which >= int(bends.size())) return false;
                    Bend& b = bends[size_t(which)];
                    b.kind = BendKind(l.number(1, int(BendKind::Count) - 1));
                    b.on = uint16_t(l.number(0, 65535));
                    b.normal = l.point();
                } else if (word == "canal") {
                    Canal c;
                    c.panel = uint16_t(l.number(1, 65535));
                    c.at = l.point();
                    if (out->power.canals.size() >= size_t(MAX_CANALS)) return false;
                    out->power.canals.push_back(c);
                } else if (word == "mold") {
                    SavedMold& m = out->molds[l.number(0, MOLDS - 1)];
                    m.prop = l.number(1, 65535);
                    m.type = l.kind();
                    m.rebar = l.number(0, 1);
                    m.buckets = l.number(0, 2 * BUCKETS_PER_PANEL);
                    m.mix = l.real(0.0f, 1.0f);
                    m.tamp = l.real(0.0f, 1.0f);
                    m.cure = l.real(0.0f, 1.0f);
                    m.known = true;
                } else if (word == "vehicle") {
                    SavedVehicle& v = out->vehicles[l.number(0, VEHICLES - 1)];
                    v.pos = l.point();
                    v.rot = l.turn();
                    v.swing = l.real(-1000.0f, 1000.0f);
                    v.lift = l.real(-10.0f, 10.0f);
                    v.reach = l.real(0.0f, TITAN_BOOM_MAX);
                    v.beacon = l.number(0, 1);
                    v.known = true;
                } else if (word == "resting" || word == "parked") {
                    std::vector<int>& list = word == "parked" ? out->parked : out->resting;
                    while (!(l.in >> std::ws).eof() && l.good && list.size() < MAX_SAVED_PROPS) list.push_back(l.number(0, 65535));
                } else if (word == "drum") {
                    const int at = place(l, VehicleKind::Truck);
                    drum(l, out->vehicles[at].mixer);
                } else if (word == "mixer") {
                    out->small.prop = uint16_t(l.number(1, 65535));
                    drum(l, out->small.drum);
                } else if (word == "scoop") {
                    SavedVehicle& v = out->vehicles[place(l, VehicleKind::Digger)];
                    v.load = l.kind();
                    v.loads = l.number(0, HEAVY_SCOOPS);
                    if (v.load != Kind::Sand && v.load != Kind::Gravel) l.good = false;
                } else if (word == "hoist") {
                    SavedVehicle& v = out->vehicles[place(l, VehicleKind::Crane)];
                    v.rope = l.real(ROPE_MIN, TITAN_ROPE_MAX);
                    v.turn = l.number(0, 3);
                    v.attached = l.number(0, 65535);
                    v.grip = l.point();
                } else if (word == "next") out->next = l.number(0, 65535);
                if (!l.good) return false;
            }
            return false;                                       // no "end"
        }
    }

    std::string save_write(const Sim& sim, const Playthrough& info) {
        const GameState& s = sim.state;
        std::ostringstream out;
        out << std::setprecision(7);
        const auto point = [&](glm::vec3 p) { out << ' ' << p.x << ' ' << p.y << ' ' << p.z; };
        const auto turn = [&](glm::quat q) { out << ' ' << q.w << ' ' << q.x << ' ' << q.y << ' ' << q.z; };

        out << "SovietRats " << SAVE_VERSION << "\nname " << printable(info.name) << "\nsaved " << info.saved << "\nplayed " << std::lround(info.played) << '\n';
        out << "level " << level_of(s) << "\nbulbles " << s.ledger.bulbles << "\nowned";
        for (uint16_t n : s.ledger.owned) out << ' ' << n;
        out << '\n';
        if (s.ledger.board) out << "board " << s.ledger.board << '\n';
        if (s.ledger.orders) out << "orders " << s.ledger.orders << '\n';
        for (size_t i = 0; i < contracts().size(); i++)
            if (s.ledger.stars[i]) out << "stars " << i << ' ' << int(s.ledger.stars[i]) - 1 << '\n';
        if (s.bureau) { out << "end\n"; return out.str(); }

        const Loadout& load = s.loadout;
        out << "loadout " << int(load.molds) << ' ' << int(load.wide) << ' ' << int(load.buckets) << ' ' << int(load.trowels) << "\nmachines";
        for (uint8_t n : load.machine) out << ' ' << int(n);
        out << '\n';
        const ContractState& c = s.contract;
        out << "contract " << c.time << ' ' << int(c.deaths) << ' ' << c.done << ' ' << int(c.stars) << ' ' << c.pay << ' ' << c.quality << ' ' << c.home << '\n';
        for (const Prop& p : s.props) {
            const auto body = sim.bodies.find(p.id);
            if (body == sim.bodies.end()) continue;
            out << "prop " << p.id << ' ' << prop_model(p.kind);
            point(p.pos);
            turn(p.rot);
            out << ' ' << int(p.content) << ' ' << glm::clamp(p.quality, 0.0f, 1.0f) << ' ' << int((p.flags & PropHung) != 0) << ' ' << int(body->second.fallen);
            point(body->second.home);
            out << '\n';
        }
        for (size_t i = 0; i < s.slots.size(); i++)
            if (s.slots[i].prop) out << "slot " << i << ' ' << s.slots[i].prop << ' ' << s.slots[i].mortared << '\n';
        for (size_t i = 0; i < s.slots.size(); i++)
            if (s.slots[i].joints && !s.slots[i].mortared) out << "joints " << i << ' ' << int(s.slots[i].joints) << '\n';
        const Tub& tub = s.tub;
        out << "tub " << tub.prop << ' ' << int(tub.cement) << ' ' << int(tub.sand) << ' ' << int(tub.water) << ' ' << tub.stirred << ' ' << int(tub.dollops) << '\n';
        if (!contract_of(s).lamps.empty()) out << "power " << s.power.on << ' ' << s.power.hung << '\n';
        for (const Cable& cable : s.power.cables) {
            out << "cable " << int(cable.from) << ' ' << int(cable.to) << ' ' << cable.plug << ' ' << cable.bends.size();
            for (const Bend& b : cable.bends) point(b.pos);
            out << '\n';
            for (size_t i = 0; i < cable.bends.size(); i++) {
                const Bend& b = cable.bends[i];
                if (b.kind == BendKind::Auto) continue;
                out << "fixed " << i << ' ' << int(b.kind) << ' ' << b.on;
                point(b.normal);
                out << '\n';
            }
        }
        for (const Canal& canal : s.power.canals) {
            out << "canal " << canal.panel;
            point(canal.at);
            out << '\n';
        }
        for (int i = 0; i < load.molds + load.wide; i++) {
            const Mold& m = s.molds[i];
            out << "mold " << i << ' ' << m.prop << ' ' << prop_model(m.type) << ' ' << m.rebar << ' ' << int(m.buckets) << ' ' << m.mix << ' ' << m.tamp << ' ' << m.cure << '\n';
        }
        for (int i = 0; i < VEHICLES; i++) {
            const Vehicle& v = s.vehicles[i];
            if (!v.model) continue;
            out << "vehicle " << i;
            point(v.pos);
            turn(v.rot);
            out << ' ' << v.swing << ' ' << v.lift << ' ' << v.reach << ' ' << v.beacon << '\n';
        }
        // Without this, everything would settle anew after loading, and what only just leans somewhere would slip.
        physics::World* world = const_cast<physics::World*>(&sim.world);
        out << "resting";
        for (const Prop& p : s.props) {
            const auto body = sim.bodies.find(p.id);
            if (body != sim.bodies.end() && !(p.flags & (PropSlotted | PropHung | PropHeld | PropOnCrane)) && !physics::body_awake(world, body->second.handle)) out << ' ' << p.id;
        }
        out << "\nparked";
        for (int i = 0; i < VEHICLES; i++)
            if (s.vehicles[i].model && !physics::body_awake(world, sim.vehicles[i].body.body)) out << ' ' << i;
        out << '\n';
        const auto drum = [&](const Mixer& m) {
            out << int(m.state);
            for (uint8_t n : m.count) out << ' ' << int(n);
            out << ' ' << m.progress << ' ' << m.quality << ' ' << int(m.buckets_left) << '\n';
        };
        for (int i = 0; i < VEHICLES; i++) {
            const Vehicle& v = s.vehicles[i];
            if (!v.model) continue;
            if (v.kind == VehicleKind::Truck) { out << "drum " << i << ' '; drum(v.mixer); }
            if (v.kind == VehicleKind::Digger) out << "scoop " << i << ' ' << prop_model(v.load) << ' ' << int(v.loads) << '\n';
            if (!is_crane(v.kind)) continue;
            out << "hoist " << i << ' ' << glm::clamp(v.hoist.rope, ROPE_MIN, rope_max(v)) << ' ' << int(v.hoist.turn & 3) << ' ' << v.hoist.attached;
            point(sim.vehicles[i].hoist.grip);
            out << '\n';
        }
        out << "mixer " << s.mixer.prop << ' ';
        drum(s.mixer.drum);
        out << "next " << sim.next_id << "\nend\n";
        return out.str();
    }

    bool save_peek(std::string_view text, SaveSummary* out) {
        Saved saved;
        if (!parse(text, &saved)) return false;
        *out = saved.top;
        out->placed = int(saved.slots.size());
        return true;
    }

    bool save_read(Sim* sim, std::string_view text, Playthrough* info) {
        Saved in;
        if (!parse(text, &in)) return false;
        const int level = in.top.level;
        if (level != BUREAU) {
            const Contract& c = contract_at(level);
            clamp_loadout(&in.loadout, c);
            // every mold needs its thing on casters, of the right size
            for (int i = 0; i < in.loadout.molds + in.loadout.wide; i++) {
                const SavedMold& m = in.molds[i];
                const Kind wanted = i < in.loadout.molds ? Kind::Mold : Kind::MoldWide;
                int found = 0;
                for (const SavedProp& p : in.props) found += p.prop.id == m.prop && p.prop.kind == wanted;
                for (int k = 0; k < i; k++) if (in.molds[k].prop == m.prop) found = 0;
                if (!m.known || !found || !is_panel(m.type) || is_wide(m.type) != is_wide(wanted)) return false;
            }
        }
        if (!sim_create(sim, level, in.loadout)) { sim_destroy(sim); return false; }
        GameState& s = sim->state;
        s.ledger = in.top.ledger;
        *info = in.top.info;
        if (!s.ledger.board) s.ledger.board = next_board(uint32_t(info->saved));      // saved before there were boards
        if (level == BUREAU) return true;

        while (!s.props.empty()) sim_remove_prop(sim, s.props.back().id);
        for (const SavedProp& p : in.props) {
            Prop prop = p.prop;
            prop.flags = 0;
            add_prop(sim, prop, p.home);
            sim->bodies[prop.id].fallen = p.fallen;
        }
        for (const SavedProp& p : in.props)
            if ((p.prop.flags & PropHung) && p.prop.kind == Kind::Trowel) hang(sim, *find_prop(s, p.prop.id), HOOK_REACH);
        // the building; a wide part is named by both of its slots
        for (const auto& [slot, what] : in.slots) {
            if (slot >= int(s.slots.size()) || s.slots[size_t(slot)].prop) continue;
            const Prop* panel = find_prop(s, uint16_t(what.first));
            if (!panel || (panel->flags & PropSlotted) || !is_panel(panel->kind)) continue;
            int second = -1;
            for (const auto& [other, same] : in.slots) if (other != slot && other < int(s.slots.size()) && same.first == what.first) second = other;
            if (is_wide(panel->kind) == (second >= 0)) sim_place_panel(sim, uint16_t(what.first), slot, second);
        }
        for (const auto& [slot, what] : in.slots)
            if (slot < int(s.slots.size()) && s.slots[size_t(slot)].prop == what.first) s.slots[size_t(slot)].mortared = what.second;
        for (const auto& [slot, mask] : in.joints)
            if (slot < int(s.slots.size()) && s.slots[size_t(slot)].prop && !s.slots[size_t(slot)].mortared) s.slots[size_t(slot)].joints = uint8_t(mask);
        s.tub = in.tub;
        const Prop* tub = find_prop(s, s.tub.prop);
        if (!tub || tub->kind != Kind::Tub) {                   // saved before there was one
            std::vector<uint16_t> strays;
            for (const Prop& p : s.props) if (p.kind == Kind::Tub) strays.push_back(p.id);
            for (uint16_t id : strays) sim_remove_prop(sim, id);
            tub_fill(sim);
        }

        s.mixer = in.small;
        if (const Prop* small = find_prop(s, s.mixer.prop); !small || small->kind != Kind::Mixer) {      // the same
            std::vector<uint16_t> strays;
            for (const Prop& p : s.props) if (p.kind == Kind::Mixer) strays.push_back(p.id);
            for (uint16_t id : strays) sim_remove_prop(sim, id);
            mixer_place(sim);
        }
        int inside = 0;
        for (uint8_t n : s.mixer.drum.count) inside += n;
        if (inside > MIXER_CAPACITY) s.mixer.drum = Mixer{};

        // cables whose ends are not there are left out, and so are plugs without a cable
        const int lamps = int(contract_of(s).lamps.size());
        s.power.on = in.power.on && lamps;
        s.power.hung = uint16_t(in.power.hung & ((1 << lamps) - 1));
        for (Cable& cable : in.power.cables) {
            const auto there = [&](int end) { return end == MAINS || (end >= 0 && end < lamps && lamp_hung(s, end)); };
            const Prop* plug = find_prop(s, cable.plug);
            const bool loose = cable.to == LOOSE;
            if (!lamps || !there(cable.from) || (loose ? !plug || plug->kind != Kind::Plug || cable_of(s, plug->id) : !there(cable.to) || cable.to == cable.from)) continue;
            if (!loose) cable.plug = 0;
            else cable.seen = plug->pos + plug->rot * PLUG_TAIL;
            // canals come in pairs and only in panels that are built in
            for (size_t i = 0; i < cable.bends.size(); i++) {
                Bend& b = cable.bends[i];
                const Prop* panel = find_prop(s, b.on);
                const bool stands = panel && (panel->flags & PropSlotted);
                if (b.kind == BendKind::Pinned && b.on && !stands) b = {b.pos};
                if (b.kind != BendKind::Canal) continue;
                if (stands && i + 1 < cable.bends.size() && cable.bends[i + 1].kind == BendKind::Canal && cable.bends[i + 1].on == b.on) i++;
                else b = {b.pos};
            }
            s.power.cables.push_back(cable);
            for (const SavedProp& p : in.props) {              // still sticks out of a canal
                if (!loose || p.prop.id != cable.plug || !(p.prop.flags & PropHung) || cable.bends.empty() || cable.bends.back().kind != BendKind::Canal) continue;
                Prop* end = find_prop(s, cable.plug);
                end->flags |= PropHung;
                rebuild_body(sim, *end);
            }
        }
        for (const Canal& canal : in.power.canals) {
            const Prop* panel = find_prop(s, canal.panel);
            const glm::vec3 half = panel ? prop_half_extents(panel->kind) : glm::vec3(0.0f);
            if (lamps && panel && is_panel(panel->kind) && glm::all(glm::lessThan(glm::abs(canal.at), half + 0.01f))) s.power.canals.push_back(canal);
        }
        bool drill = false;
        for (const Prop& p : s.props) drill = drill || p.kind == Kind::Drill;
        if (lamps && !drill) sim_spawn_prop(sim, Kind::Drill, drill_spot(contract_of(s)), yaw_quat(power_place(contract_of(s)).yaw));     // saved before there was one
        std::vector<uint16_t> ends;
        for (const Prop& p : s.props) if (p.kind == Kind::Plug && !cable_of(s, p.id)) ends.push_back(p.id);
        for (uint16_t id : ends) sim_remove_prop(sim, id);

        for (int i = 0; i < s.loadout.molds + s.loadout.wide; i++) {
            const SavedMold& from = in.molds[i];
            Mold& m = s.molds[i];
            m.prop = uint16_t(from.prop);
            m.type = from.type;
            m.rebar = from.rebar;
            m.buckets = uint8_t(std::min(from.buckets, buckets_for(m)));
            m.mix = from.mix;
            m.tamp = from.tamp;
            m.cure = m.buckets >= buckets_for(m) ? from.cure : 0.0f;
        }
        for (int i = 0; i < VEHICLES; i++) {
            const SavedVehicle& from = in.vehicles[i];
            Vehicle& v = s.vehicles[i];
            if (!v.model || !from.known) continue;
            v.pos = from.pos;
            v.rot = from.rot;
            v.beacon = from.beacon;
            v.swing = std::remainder(from.swing, glm::two_pi<float>());
            if (is_crane(v.kind)) {
                v.lift = glm::clamp(from.lift, BOOM_LOW, BOOM_HIGH);
                v.reach = glm::clamp(from.reach, boom_min(v), boom_max(v));
            } else if (v.kind == VehicleKind::Digger) {
                v.lift = glm::clamp(from.lift, DIG_LOW, DIG_HIGH);
                v.reach = glm::clamp(from.reach, DIG_REACH_MIN, DIG_REACH_MAX);
                v.load = from.load;
                v.loads = uint8_t(std::min(from.loads, scoops_of(v)));
            } else if (v.kind == VehicleKind::Truck) {
                int items = 0;
                for (uint8_t n : from.mixer.count) items += n;
                if (items <= drum_capacity(v)) v.mixer = from.mixer;
            }
            physics::body_set_transform(&sim->world, sim->vehicles[i].body.body, v.pos, v.rot);
            if (!is_crane(v.kind)) continue;
            Hoist& h = v.hoist;
            h.rope = std::min(from.rope, rope_max(v));
            h.turn = uint8_t(from.turn);
            hoist_rest(sim, i);
            Prop* load = find_prop(s, uint16_t(from.attached));
            if (load && !(load->flags & (PropSlotted | PropHung | PropOnCrane)) && glm::length(from.grip) < 4.0f) {
                h.attached = load->id;
                load->flags |= PropOnCrane;
                sim->vehicles[i].hoist.grip = from.grip;
                h.hook = load->pos + load->rot * from.grip;
            }
        }
        // last, because placing things wakes them
        for (int id : in.resting) {
            const Prop* p = find_prop(s, uint16_t(id));
            if (p && !(p->flags & (PropSlotted | PropHung | PropOnCrane))) physics::body_put_to_rest(&sim->world, sim->bodies[p->id].handle);
        }
        for (int i : in.parked)
            if (i < VEHICLES && s.vehicles[i].model) physics::body_put_to_rest(&sim->world, sim->vehicles[i].body.body);

        const int32_t id = s.contract.id;
        s.contract = in.contract;
        s.contract.id = id;
        sim->next_id = uint16_t(in.next);
        s.event_seq = 0;                                        // nobody needs to hear the building being put together
        for (Event& e : s.events) e = Event{};
        return true;
    }
}
