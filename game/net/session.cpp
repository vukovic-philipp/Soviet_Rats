#include "session.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <unordered_map>
#include <unordered_set>

#include "wire.hpp"

namespace rats {
    using wire::Reader;
    using wire::Writer;

    namespace {
        constexpr size_t MAX_PACKET = 16 * 1024;
        constexpr size_t PART_HEADER = 4 + 1 + 4 + 1 + 1;             // magic, type, tick, index, count
        constexpr size_t PART_SIZE = size_t(tune::NET_DATAGRAM) - PART_HEADER;
        constexpr double QUERY_SECONDS = 1.0, YARD_SECONDS = 3.5;     // how often to ask, how long to believe
        constexpr size_t MAX_YARDS = 3;
        constexpr int EVENTS_SENT = 10;

        Writer message(Msg type) {
            Writer w;
            w.u32(PROTOCOL_MAGIC);
            w.u8(uint8_t(type));
            return w;
        }

        void send(net::Socket* s, const net::Address& to, const Writer& w) {
            net::udp_send(s, to, w.data.data(), w.data.size());
        }

        void reject(Host* h, const net::Address& to, const char* why) {
            Writer w = message(Msg::Reject);
            w.str(why);
            send(&h->socket, to, w);
        }

        void welcome(Host* h, const Peer& p) {
            Writer w = message(Msg::Welcome);
            w.u8(uint8_t(p.player));
            send(&h->socket, p.address, w);
        }
    }

    // --- state ------------------------------------------------------------------------------------
    namespace {
        void write_mixer(Writer& w, const Mixer& m) {
            w.u8(uint8_t(m.state));
            for (uint8_t c : m.count) w.u8(c);
            w.unit(m.progress);
            w.unit(m.quality);
            w.u8(m.buckets_left);
        }
        void read_mixer(Reader& r, Mixer* m) {
            m->state = MixerState(std::min<uint8_t>(r.u8(), 2));
            for (uint8_t& c : m->count) c = r.u8();
            m->progress = r.unit();
            m->quality = r.unit();
            m->buckets_left = r.u8();
        }
        void write_hoist(Writer& w, const Hoist& h) {
            w.qvec(h.tip);
            w.f32(h.rope);
            w.qvec(h.hook);
            w.u16(h.attached);
            w.u8(h.turn);
        }
        void read_hoist(Reader& r, Hoist* h) {
            h->tip = r.qvec();
            h->rope = r.f32();
            h->hook = r.qvec();
            h->attached = r.u16();
            h->turn = r.u8();
        }

        // NET-12: what stands in its slots needs no position. A slot is the number of its panel, and then a byte: joints with
        // mortar, whether this is the second half of a wide part, whether the panel holds. A panel is written with its first slot.
        constexpr uint8_t SLOT_JOINTS = 0x1F, SLOT_WIDE = 0x20, SLOT_AGAIN = 0x40, SLOT_HOLDS = 0x80;

        // The things that are described by their slot: everything that sits in one, as it should.
        std::unordered_map<uint16_t, const Prop*> seated(const GameState& s, const Contract& c) {
            std::unordered_map<uint16_t, const Prop*> out;
            for (const Prop& p : s.props) if (p.flags == PropSlotted && is_panel(p.kind) && p.content == Content::Empty) out[p.id] = &p;
            std::unordered_map<uint16_t, int> fills;
            for (size_t i = 0; i < s.slots.size(); i++) {
                const auto p = out.find(s.slots[i].prop);
                if (p == out.end()) continue;
                fills[p->first]++;
                if (narrow(p->second->kind) != c.slots[i].kind) out.erase(p);
            }
            std::erase_if(out, [&](const auto& p) { return fills[p.first] != (is_wide(p.second->kind) ? 2 : 1); });
            return out;
        }

        Writer write_building(const GameState& s, const std::unordered_map<uint16_t, const Prop*>& panels) {
            Writer w;
            w.u16(uint16_t(s.slots.size()));
            std::unordered_set<uint16_t> seen;
            for (const SlotState& slot : s.slots) {
                w.u16(slot.prop);
                if (!slot.prop) continue;
                const auto p = panels.find(slot.prop);
                const bool again = p == panels.end() || !seen.insert(slot.prop).second;      // or it is among the other things
                w.u8(uint8_t((slot.joints & SLOT_JOINTS) | (!again && is_wide(p->second->kind) ? SLOT_WIDE : 0) | (again ? SLOT_AGAIN : 0) | (slot.mortared ? SLOT_HOLDS : 0)));
                if (!again) w.unit(p->second->quality);
            }
            return w;
        }

        bool read_building(Reader& r, const Contract* c, Building* out) {
            const size_t slots = r.u16();
            if (slots != (c ? c->slots.size() : 0)) return false;
            std::unordered_map<uint16_t, size_t> first;                    // panels that wait for their second slot
            for (size_t i = 0; i < slots && r.ok(); i++) {
                SlotState slot;
                slot.prop = r.u16();
                if (slot.prop) {
                    const uint8_t what = r.u8();
                    slot.mortared = what & SLOT_HOLDS;
                    slot.joints = what & SLOT_JOINTS;
                    if (!(what & SLOT_AGAIN)) {
                        Prop p;
                        p.id = slot.prop;
                        p.kind = what & SLOT_WIDE ? widened(c->slots[i].kind) : c->slots[i].kind;
                        p.quality = r.unit();
                        p.flags = PropSlotted;
                        const Seat seat = seat_of(*c, int(i));
                        p.pos = seat.pos;
                        p.rot = seat.rot;
                        if (is_wide(p.kind)) first[p.id] = i;
                        out->panels.push_back(p);
                    } else if (const auto half = first.find(slot.prop); half != first.end()) {
                        const Seat seat = seat_of(*c, int(half->second), int(i));
                        for (Prop& p : out->panels) if (p.id == slot.prop) { p.pos = seat.pos; p.rot = seat.rot; }
                        first.erase(half);
                    }
                }
                out->slots.push_back(slot);
            }
            return r.ok() && first.empty();
        }

        uint32_t number_of(const std::vector<uint8_t>& data, int32_t contract) {       // FNV-1a
            uint32_t h = 2166136261u ^ uint32_t(contract);
            for (uint8_t b : data) h = (h ^ b) * 16777619u;
            return h ? h : 1;
        }
    }

    void write_state(std::vector<uint8_t>* out, const GameState& s, uint32_t tick, uint32_t ack, uint32_t known) {
        Writer w = message(Msg::Snapshot);
        w.u32(tick);
        w.u32(ack);
        for (const Player& p : s.players) {
            w.u8(p.active);
            if (!p.active) continue;
            w.str(p.name);
            w.vec(p.pos);
            w.qvec(p.vel);
            w.f32(p.yaw);
            w.f32(p.pitch);
            w.u16(p.held);
            w.unit(p.knocked / 2.0f);
            w.unit(p.dead / 10.0f);
            w.u8(uint8_t(p.cause));
            w.unit(p.drag);
            w.unit(p.breath);
            w.u8(p.vehicle);
            w.u8(p.flags);
            w.u8(uint8_t(p.smokes));
            w.unit(p.burns / tune::CIGARETTE_SECONDS);
            w.unit(p.sick / tune::SICK_SECONDS);
            w.unit(p.muddy / tune::MUD_SECONDS);
        }
        w.i32(s.contract.id);
        w.u8(s.bureau);
        const auto panels = seated(s, contract_at(s.contract.id));
        const Writer building = write_building(s, panels);
        const uint32_t revision = number_of(building.data, s.contract.id);
        w.u32(revision);
        w.u8(revision != known);
        if (revision != known) w.data.insert(w.data.end(), building.data.begin(), building.data.end());
        w.u16(uint16_t(s.props.size() - panels.size()));
        for (const Prop& p : s.props) {
            if ((p.flags & PropSlotted) && panels.contains(p.id)) continue;
            w.u16(p.id);
            w.u8(uint8_t(p.kind));
            w.qvec(p.pos);
            w.quat(p.rot);
            w.u8(uint8_t(p.content));
            w.unit(p.quality);
            w.u8(p.flags);
        }
        for (const Mold& m : s.molds) {
            w.u16(m.prop);
            w.u8(uint8_t(m.type));
            w.u8(m.rebar);
            w.u8(m.buckets);
            w.unit(m.mix);
            w.unit(m.tamp);
            w.f32(m.cure);
        }
        uint8_t steam = 0;
        for (int i = 0; i < tune::MOLDS; i++) steam |= uint8_t(s.steam[i] ? 1 << i : 0);
        w.u8(steam);
        for (int i = 0; i < tune::VEHICLES; i++) {
            const Vehicle& v = s.vehicles[i];
            w.u8(v.model);
            if (!v.model) continue;
            w.u8(uint8_t(v.kind));
            w.vec(v.pos);
            w.quat(v.rot);
            w.qvec(v.vel);
            w.u8(v.driver);
            w.u8(v.working);
            w.u8(v.beacon);
            w.i16(v.steer, 32767);
            w.unit(v.wheel_drop);
            w.f32(v.swing);
            w.f32(v.lift);
            w.f32(v.reach);
            if (is_crane(v.kind)) write_hoist(w, v.hoist);
            if (v.kind == VehicleKind::Truck) write_mixer(w, v.mixer);
            if (v.kind == VehicleKind::Digger) { w.u8(uint8_t(v.load)); w.u8(v.loads); }
        }
        w.u16(s.mixer.prop);
        write_mixer(w, s.mixer.drum);
        w.u16(s.tub.prop);
        for (uint8_t n : {s.tub.cement, s.tub.sand, s.tub.water, s.tub.dollops}) w.u8(n);
        w.unit(s.tub.stirred);
        w.u8(uint8_t(s.blobs.size()));
        for (const Blob& b : s.blobs) { w.qvec(b.pos); w.qvec(b.vel); w.u8(b.by); }
        w.u8(uint8_t(s.splats.size()));
        for (const Splat& m : s.splats) { w.qvec(m.pos); w.qvec(m.normal); }
        w.u8(s.power.on);
        w.u16(s.power.hung);
        w.u8(uint8_t(s.power.cables.size()));
        for (const Cable& c : s.power.cables) {
            w.u8(uint8_t(c.from));
            w.u8(uint8_t(c.to));
            w.u16(c.plug);
            w.u8(uint8_t(c.bends.size()));
            for (const Bend& b : c.bends) {
                w.qvec(b.pos);
                w.u8(uint8_t(b.kind));
                if (b.kind == BendKind::Auto) continue;
                w.u16(b.on);
                w.qvec(b.normal);
            }
        }
        w.u8(uint8_t(s.power.canals.size()));
        for (const Canal& c : s.power.canals) { w.u16(c.panel); w.qvec(c.at); }
        w.f32(s.contract.time);
        w.u8(s.contract.done);
        w.u8(s.contract.stars);
        w.i32(s.contract.pay);
        w.unit(s.contract.quality);
        w.u8(s.contract.deaths);
        w.unit(s.contract.home / tune::RETURN_SECONDS);
        w.u8(s.desk.user);
        w.u8(uint8_t(s.desk.page));
        w.u8(s.desk.row);
        w.i32(s.desk.contract);
        w.unit(s.desk.signing / tune::SIGN_SECONDS);
        if (s.bureau) {                                   // only the computer shows them
            for (uint8_t stars : s.ledger.stars) w.u8(stars);
            w.u32(s.ledger.board);
            w.i32(s.ledger.orders);
            for (uint16_t n : s.ledger.owned) w.u16(n);
        }
        w.i32(s.ledger.bulbles);
        for (uint8_t m : s.loadout.machine) w.u8(m);
        for (uint8_t n : {s.loadout.molds, s.loadout.wide, s.loadout.buckets, s.loadout.trowels}) w.u8(n);

        const uint32_t count = std::min<uint32_t>(s.event_seq, EVENTS_SENT);
        w.u32(s.event_seq);
        w.u8(uint8_t(count));
        for (uint32_t seq = s.event_seq - count + 1; count && seq <= s.event_seq; seq++) {
            const Event& e = s.events[seq % EVENT_HISTORY];
            w.u32(e.seq);
            w.u8(uint8_t(e.sound));
            w.qvec(e.pos);
        }
        *out = std::move(w.data);
    }

    bool read_state(const uint8_t* data, size_t size, GameState* out, uint32_t* tick, uint32_t* ack, Building* have) {
        Reader r(data, size);
        if (r.u32() != PROTOCOL_MAGIC || r.u8() != uint8_t(Msg::Snapshot)) return false;
        *tick = r.u32();
        *ack = r.u32();
        GameState s;
        for (Player& p : s.players) {
            p.active = r.u8() != 0;
            if (!p.active) continue;
            std::snprintf(p.name, sizeof(p.name), "%s", r.str().c_str());
            p.pos = r.vec();
            p.vel = r.qvec();
            p.yaw = r.f32();
            p.pitch = r.f32();
            p.held = r.u16();
            p.knocked = r.unit() * 2.0f;
            p.dead = r.unit() * 10.0f;
            p.cause = Death(std::min<uint8_t>(r.u8(), uint8_t(Death::Count) - 1));
            p.drag = r.unit();
            p.breath = r.unit();
            p.vehicle = r.u8();
            if (p.vehicle >= tune::VEHICLES) p.vehicle = NOBODY;
            p.flags = r.u8();
            p.smokes = Brand(r.u8());
            if (p.smokes >= Brand::Count) p.smokes = Brand::None;
            p.burns = r.unit() * tune::CIGARETTE_SECONDS;
            p.sick = r.unit() * tune::SICK_SECONDS;
            p.muddy = r.unit() * tune::MUD_SECONDS;
        }
        s.contract.id = r.i32();
        s.bureau = r.u8() != 0;
        const uint32_t revision = r.u32();
        const bool comes = r.u8() != 0;
        if (!r.ok() || !contract_exists(s.contract.id)) return false;
        Building fresh;
        if (comes) {
            if (!read_building(r, s.bureau ? nullptr : &contract_at(s.contract.id), &fresh)) return false;
            fresh.revision = revision;
        } else if (!have || have->revision != revision) {
            return false;                                 // not ours: the host will notice and send it
        }
        const Building& building = comes ? fresh : *have;
        s.slots = building.slots;
        const int props = r.u16();
        for (int i = 0; i < props && r.ok(); i++) {
            Prop p;
            p.id = r.u16();
            const uint8_t kind = r.u8();
            if (kind >= uint8_t(Kind::Count)) return false;
            p.kind = Kind(kind);
            p.pos = r.qvec();
            p.rot = r.quat();
            p.content = Content(std::min<uint8_t>(r.u8(), uint8_t(Content::Mortar)));
            p.quality = r.unit();
            p.flags = r.u8();
            s.props.push_back(p);
        }
        s.props.insert(s.props.end(), building.panels.begin(), building.panels.end());
        for (Mold& m : s.molds) {
            m.prop = r.u16();
            const uint8_t type = r.u8();
            if (type < uint8_t(Kind::PanelWall) || type > uint8_t(Kind::PanelWell)) return false;
            m.type = Kind(type);
            m.rebar = r.u8() != 0;
            m.buckets = r.u8();
            m.mix = r.unit();
            m.tamp = r.unit();
            m.cure = r.f32();
        }
        const uint8_t steam = r.u8();
        for (int i = 0; i < tune::MOLDS; i++) s.steam[i] = steam >> i & 1;
        for (int i = 0; i < tune::VEHICLES; i++) {
            Vehicle& v = s.vehicles[i];
            v.model = std::min<uint8_t>(r.u8(), 2);
            if (!v.model) continue;
            const uint8_t kind = r.u8();
            if (kind >= tune::VEHICLE_KINDS) return false;
            v.kind = VehicleKind(kind);
            v.pos = r.vec();
            v.rot = r.quat();
            v.vel = r.qvec();
            v.driver = r.u8();
            v.working = r.u8() != 0;
            v.beacon = r.u8() != 0;
            v.steer = r.i16(32767);
            v.wheel_drop = r.unit();
            v.swing = r.f32();
            v.lift = r.f32();
            v.reach = r.f32();
            if (is_crane(v.kind)) read_hoist(r, &v.hoist);
            if (v.kind == VehicleKind::Truck) read_mixer(r, &v.mixer);
            if (v.kind == VehicleKind::Digger) {
                const uint8_t load = r.u8();
                if (load >= uint8_t(Kind::Count)) return false;
                v.load = Kind(load);
                v.loads = r.u8();
            }
        }
        s.mixer.prop = r.u16();
        read_mixer(r, &s.mixer.drum);
        s.tub.prop = r.u16();
        for (uint8_t* n : {&s.tub.cement, &s.tub.sand, &s.tub.water, &s.tub.dollops}) *n = r.u8();
        s.tub.stirred = r.unit();
        const int blobs = r.u8();
        if (blobs > tune::BLOBS) return false;
        for (int i = 0; i < blobs && r.ok(); i++) {
            Blob b;
            b.pos = r.qvec();
            b.vel = r.qvec();
            b.by = r.u8();
            s.blobs.push_back(b);
        }
        const int splats = r.u8();
        if (splats > tune::SPLATS) return false;
        for (int i = 0; i < splats && r.ok(); i++) {
            Splat m;
            m.pos = r.qvec();
            m.normal = r.qvec();
            s.splats.push_back(m);
        }
        s.power.on = r.u8() != 0;
        s.power.hung = r.u16();
        const int cables = r.u8();
        if (cables > tune::MAX_CABLES) return false;
        for (int i = 0; i < cables && r.ok(); i++) {
            Cable c;
            c.from = int8_t(r.u8());
            c.to = int8_t(r.u8());
            c.plug = r.u16();
            const int bends = r.u8();
            if (c.from < MAINS || c.from >= tune::MAX_LAMPS || c.to < LOOSE || c.to >= tune::MAX_LAMPS || bends > tune::CABLE_BENDS) return false;
            for (int k = 0; k < bends && r.ok(); k++) {
                Bend b;
                b.pos = r.qvec();
                b.kind = BendKind(std::min<uint8_t>(r.u8(), uint8_t(BendKind::Count) - 1));
                if (b.kind != BendKind::Auto) { b.on = r.u16(); b.normal = r.qvec(); }
                c.bends.push_back(b);
            }
            s.power.cables.push_back(std::move(c));
        }
        const int canals = r.u8();
        if (canals > tune::MAX_CANALS) return false;
        for (int i = 0; i < canals && r.ok(); i++) {
            Canal c;
            c.panel = r.u16();
            c.at = r.qvec();
            s.power.canals.push_back(c);
        }
        s.contract.time = r.f32();
        s.contract.done = r.u8() != 0;
        s.contract.stars = r.u8();
        s.contract.pay = r.i32();
        s.contract.quality = r.unit();
        s.contract.deaths = r.u8();
        s.contract.home = r.unit() * tune::RETURN_SECONDS;
        s.desk.user = r.u8();
        s.desk.page = DeskPage(std::min<uint8_t>(r.u8(), uint8_t(DeskPage::Count) - 1));
        s.desk.row = r.u8();
        s.desk.contract = r.i32();
        s.desk.signing = r.unit() * tune::SIGN_SECONDS;
        if (s.bureau) {
            for (uint8_t& stars : s.ledger.stars) stars = std::min<uint8_t>(r.u8(), 4);
            s.ledger.board = r.u32();
            s.ledger.orders = r.i32();
            for (uint16_t& n : s.ledger.owned) n = r.u16();
        }
        s.ledger.bulbles = r.i32();
        for (uint8_t& n : s.loadout.machine) n = std::min<uint8_t>(r.u8(), tune::VEHICLES);
        for (uint8_t* n : {&s.loadout.molds, &s.loadout.wide, &s.loadout.buckets, &s.loadout.trowels}) *n = std::min<uint8_t>(r.u8(), 9);
        if (!r.ok() || !contract_exists(s.desk.contract)) return false;
        if (s.slots.size() != (s.bureau ? 0 : contract_at(s.contract.id).slots.size())) return false;

        s.event_seq = r.u32();
        const int events = r.u8();
        for (int i = 0; i < events && r.ok(); i++) {
            Event e;
            e.seq = r.u32();
            e.sound = Sound(std::min<uint8_t>(r.u8(), uint8_t(Sound::Count) - 1));
            e.pos = r.qvec();
            s.events[e.seq % EVENT_HISTORY] = e;
        }
        if (!r.ok()) return false;
        if (comes && have) *have = std::move(fresh);
        *out = std::move(s);
        return true;
    }

    // --- host -------------------------------------------------------------------------------------
    bool host_start(Host* h, Sim* sim, uint16_t port) {
        *h = Host{};
        h->sim = sim;
        h->id = std::random_device{}();
        return net::udp_open(&h->socket, port);
    }

    void host_receive(Host* h, double now) {
        uint8_t buffer[512];
        net::Address from;
        int n;
        while ((n = net::udp_receive(&h->socket, &from, buffer, sizeof(buffer))) >= 0) {
            Reader r(buffer, size_t(n));
            if (r.u32() != PROTOCOL_MAGIC) continue;
            const Msg type = Msg(r.u8());
            auto peer = std::find_if(h->peers.begin(), h->peers.end(), [&](const Peer& p) { return p.address == from; });

            if (type == Msg::Hello) {
                const uint16_t version = r.u16();
                const std::string name = r.str();
                if (!r.ok()) continue;
                if (version != PROTOCOL_VERSION) { reject(h, from, "different game version"); continue; }
                if (peer == h->peers.end()) {
                    const int player = sim_add_player(h->sim, name.c_str());
                    if (player < 0) { reject(h, from, "the yard is full (4 rats)"); continue; }
                    h->peers.push_back({from, player, now, 0});
                    peer = h->peers.end() - 1;
                }
                peer->last_heard = now;
                welcome(h, *peer);
                continue;
            }
            if (type == Msg::Query) {
                Writer w = message(Msg::Yard);
                w.u16(PROTOCOL_VERSION);
                w.u32(h->id);
                const Player* players = h->sim->state.players;
                w.str(players[0].name);
                w.u8(uint8_t(std::count_if(players, players + tune::MAX_PLAYERS, [](const Player& p) { return p.active; })));
                send(&h->socket, from, w);
                continue;
            }
            if (peer == h->peers.end()) continue;
            peer->last_heard = now;

            if (type == Msg::Input) {
                const uint32_t seq = r.u32();
                PlayerInput in;
                in.move_x = std::clamp(r.i16(32767), -1.0f, 1.0f);
                in.move_y = std::clamp(r.i16(32767), -1.0f, 1.0f);
                in.yaw = r.f32();
                in.pitch = r.f32();
                in.buttons = r.u8();
                for (uint8_t& c : in.presses) c = r.u8();
                const uint32_t building = r.u32();
                if (!r.ok() || seq <= peer->last_input) continue;
                // presses count up: whoever rejoins carries on counting, those were not pressed just now
                if (peer->last_input == 0)
                    std::copy(std::begin(in.presses), std::end(in.presses), h->sim->players[peer->player].seen);
                peer->last_input = seq;
                peer->building = building;
                sim_set_input(h->sim, peer->player, in);
            } else if (type == Msg::Bye) {
                sim_remove_player(h->sim, peer->player);
                h->peers.erase(peer);
            }
        }
        for (size_t i = h->peers.size(); i-- > 0;) {
            if (now - h->peers[i].last_heard < tune::NET_TIMEOUT) continue;
            sim_remove_player(h->sim, h->peers[i].player);
            h->peers.erase(h->peers.begin() + long(i));
        }
    }

    void host_broadcast(Host* h) {
        h->tick++;
        std::vector<uint8_t> packet;
        for (const Peer& p : h->peers) {
            write_state(&packet, h->sim->state, h->tick, p.last_input, p.building);
            if (packet.size() <= size_t(tune::NET_DATAGRAM)) {
                net::udp_send(&h->socket, p.address, packet.data(), packet.size());
                continue;
            }
            const size_t count = (packet.size() + PART_SIZE - 1) / PART_SIZE;
            for (size_t i = 0; i < count; i++) {
                Writer w = message(Msg::Part);
                w.u32(h->tick);
                w.u8(uint8_t(i));
                w.u8(uint8_t(count));
                const auto from = packet.begin() + long(i * PART_SIZE);
                w.data.insert(w.data.end(), from, i + 1 < count ? from + long(PART_SIZE) : packet.end());
                send(&h->socket, p.address, w);
            }
        }
    }

    void host_stop(Host* h) {
        for (const Peer& p : h->peers) send(&h->socket, p.address, message(Msg::Bye));
        h->peers.clear();
        net::udp_close(&h->socket);
    }

    // --- client -----------------------------------------------------------------------------------
    namespace {
        void hello(Client* c, double now) {
            Writer w = message(Msg::Hello);
            w.u16(PROTOCOL_VERSION);
            w.str(c->name.c_str());
            send(&c->socket, c->server, w);
            c->last_hello = now;
        }

        bool take_snapshot(Client* c, const uint8_t* data, size_t size) {
            GameState s;
            uint32_t tick = 0, ack = 0;
            if (!read_state(data, size, &s, &tick, &ack, &c->building) || tick <= c->tick) return false;
            c->state = std::move(s);
            c->tick = tick;
            c->ack = ack;
            return true;
        }

        // Collects the parts of the newest snapshot; true when it is complete and good.
        bool take_part(Client* c, Reader& r) {
            const uint32_t tick = r.u32();
            const size_t index = r.u8(), count = r.u8();
            if (!r.ok() || count == 0 || count * PART_SIZE > MAX_PACKET || index >= count) return false;
            if (index + 1 < count ? r.left != PART_SIZE : r.left > PART_SIZE) return false;
            if (tick <= c->tick || tick < c->part_tick) return false;
            if (tick != c->part_tick || c->parts.size() != count * PART_SIZE) {
                c->part_tick = tick;
                c->parts_here = 0;
                c->parts.assign(count * PART_SIZE, 0);
            }
            std::copy(r.p, r.p + r.left, c->parts.begin() + long(index * PART_SIZE));
            c->parts_here |= 1u << index;
            if (index + 1 == count) c->parts_size = index * PART_SIZE + r.left;
            return c->parts_here == (1u << count) - 1 && take_snapshot(c, c->parts.data(), c->parts_size);
        }
    }

    bool split_address(const std::string& text, std::string* host, uint16_t* port) {
        const size_t from = text.find_first_not_of(' ');
        if (from == std::string::npos) return false;
        *host = text.substr(from, text.find_last_not_of(' ') + 1 - from);
        const size_t colon = host->find(':');
        if (colon == std::string::npos) return true;
        const std::string digits = host->substr(colon + 1);
        if (digits.empty() || digits.size() > 5 || digits.find_first_not_of("0123456789") != std::string::npos) return false;
        const int number = std::atoi(digits.c_str());
        if (number < 1 || number > 65535) return false;
        *port = uint16_t(number);
        host->resize(colon);
        return !host->empty();
    }

    bool client_connect(Client* c, const char* host, uint16_t port, const char* name, double now) {
        client_close(c);
        *c = Client{};
        c->name = name;
        std::string where;
        if (!split_address(host, &where, &port) || !net::resolve(where.c_str(), port, &c->server)) { c->link = Link::Refused; c->problem = "unknown address"; return false; }
        if (!net::udp_open(&c->socket, 0)) { c->link = Link::Refused; c->problem = "could not open a socket"; return false; }
        c->link = Link::Connecting;
        c->last_heard = now;
        hello(c, now);
        return true;
    }

    bool client_receive(Client* c, double now) {
        if (c->link != Link::Connecting && c->link != Link::Connected) return false;
        static uint8_t buffer[MAX_PACKET];
        net::Address from;
        bool fresh = false;
        int n;
        while ((n = net::udp_receive(&c->socket, &from, buffer, sizeof(buffer))) >= 0) {
            if (!(from == c->server)) continue;
            Reader r(buffer, size_t(n));
            if (r.u32() != PROTOCOL_MAGIC) continue;
            const Msg type = Msg(r.u8());
            c->last_heard = now;
            if (type == Msg::Welcome) {
                const int player = r.u8();
                if (r.ok() && player < tune::MAX_PLAYERS) {
                    // the host may have been restarted and count from the start again
                    if (c->rejoining) c->tick = c->part_tick = 0;
                    c->rejoining = false;
                    c->player = player;
                    c->link = Link::Connected;
                }
            } else if (type == Msg::Reject) {
                c->problem = r.str();
                c->link = Link::Refused;
                return false;
            } else if (type == Msg::Bye) {
                c->problem = "the host closed the yard";
                c->link = Link::Lost;
                return false;
            } else if (type == Msg::Snapshot && c->link == Link::Connected) {
                fresh |= take_snapshot(c, buffer, size_t(n));
            } else if (type == Msg::Part && c->link == Link::Connected) {
                fresh |= take_part(c, r);
            }
        }
        const double silence = now - c->last_heard;
        if (c->link == Link::Connected && silence > tune::NET_TIMEOUT) {
            c->link = Link::Connecting;                  // NET-09
            c->rejoining = true;
            hello(c, now);
        } else if (c->link == Link::Connecting && silence > tune::NET_TIMEOUT + (c->rejoining ? tune::NET_REJOIN : 0.0f)) {
            c->problem = c->rejoining ? "connection lost" : "nobody answered: is the address right and the host's port open?";
            c->link = Link::Lost;
        } else if (c->link == Link::Connecting && now - c->last_hello > 0.5) {
            hello(c, now);
        }
        return fresh;
    }

    void client_send_input(Client* c, uint32_t seq, const PlayerInput& in) {
        if (c->link != Link::Connected) return;
        Writer w = message(Msg::Input);
        w.u32(seq);
        w.i16(in.move_x, 32767);
        w.i16(in.move_y, 32767);
        w.f32(in.yaw);
        w.f32(in.pitch);
        w.u8(in.buttons);
        for (uint8_t p : in.presses) w.u8(p);
        w.u32(c->building.revision);
        send(&c->socket, c->server, w);
    }

    void client_close(Client* c) {
        if (c->link == Link::Connected || c->link == Link::Connecting) send(&c->socket, c->server, message(Msg::Bye));
        net::udp_close(&c->socket);
        c->link = Link::Idle;
    }

    // --- finding yards ----------------------------------------------------------------------------
    void finder_update(Finder* f, uint16_t port, double now) {
        if (f->socket.handle == -1 && !net::udp_open(&f->socket, 0)) return;
        if (now - f->last_query > QUERY_SECONDS) {
            f->last_query = now;
            const Writer w = message(Msg::Query);
            net::Address to;
            net::resolve("127.0.0.1", port, &to);        // a second game on this computer
            send(&f->socket, to, w);
            for (const net::Network& n : net::local_networks()) send(&f->socket, {n.broadcast, port}, w);
        }
        uint8_t buffer[512];
        net::Address from;
        int n;
        while ((n = net::udp_receive(&f->socket, &from, buffer, sizeof(buffer))) >= 0) {
            Reader r(buffer, size_t(n));
            if (r.u32() != PROTOCOL_MAGIC || Msg(r.u8()) != Msg::Yard) continue;
            Yard y;
            y.compatible = r.u16() == PROTOCOL_VERSION;
            y.id = r.u32();
            y.host = r.str().substr(0, sizeof(Player::name) - 1);
            for (char& c : y.host) if (c < 32 || c > 126) c = '?';
            y.players = r.u8();
            if (!r.ok()) continue;
            y.address = from;
            y.heard = now;
            const auto known = std::find_if(f->yards.begin(), f->yards.end(), [&](const Yard& o) { return o.id == y.id; });
            if (known != f->yards.end()) {
                y.address = known->address;              // one yard, several networks: the first will do
                *known = y;
            } else if (f->yards.size() < MAX_YARDS) {
                f->yards.push_back(y);
            }
        }
        std::erase_if(f->yards, [&](const Yard& y) { return now - y.heard > YARD_SECONDS; });
    }

    void finder_close(Finder* f) {
        net::udp_close(&f->socket);
        *f = Finder{};
    }

    // --- prediction -------------------------------------------------------------------------------
    bool predictor_create(Predictor* p, glm::vec3 start, int level) {
        if (!physics::world_create(&p->world, physics::WorldConfig{{0.0f, -9.81f, 0.0f}, 4096})) return false;
        build_level(&p->world, level);
        p->level = level;
        p->motion = RatMotion{};
        for (Predictor::Past& h : p->history) h = {};
        physics::character_create(&p->world, &p->character, start, tune::RAT_RADIUS, tune::RAT_HEIGHT);
        p->position = start;
        for (uint32_t& v : p->vehicles) v = physics::INVALID_BODY;
        if (level == BUREAU) return true;
        // the vehicles follow with the first state: only the host knows what came along
        return true;
    }

    void predictor_destroy(Predictor* p) {
        if (!p->world.impl) return;
        physics::character_destroy(&p->world, &p->character);
        physics::world_destroy(&p->world);
        p->proxies.clear();
    }

    void predictor_sync(Predictor* p, const GameState& s) {
        if (p->level != level_of(s)) {
            const glm::vec3 at = p->position;             // the next correction moves us to the spawn
            predictor_destroy(p);
            if (!predictor_create(p, at, level_of(s))) return;
        }
        std::unordered_map<uint16_t, Predictor::Proxy> keep;
        for (const Prop& prop : s.props) {
            const bool slotted = prop.flags & PropSlotted;
            auto it = p->proxies.find(prop.id);
            if (it != p->proxies.end() && it->second.slotted == slotted) {
                if (!slotted || it->second.pos != prop.pos) physics::body_set_transform(&p->world, it->second.body, prop.pos, prop.rot);
                it->second.pos = prop.pos;
                keep.insert(*it);
                p->proxies.erase(it);
                continue;
            }
            // the same shapes as on the host, or the prediction would disagree at every edge
            keep[prop.id] = {make_prop_body(&p->world, prop, physics::Kinematic), slotted, prop.pos};
        }
        for (const auto& [id, proxy] : p->proxies) physics::body_destroy(&p->world, proxy.body);
        p->proxies = std::move(keep);
        if (s.bureau) return;
        for (int i = 0; i < tune::VEHICLES; i++) {
            if (!s.vehicles[i].model) continue;
            if (p->vehicles[i] == physics::INVALID_BODY) {
                const std::vector<physics::BoxPart> parts = vehicle_shape(s.vehicles[i].kind);
                physics::BoxBodyDesc d;
                d.parts = parts.data();
                d.part_count = uint32_t(parts.size());
                d.pos = s.vehicles[i].pos;
                d.rot = s.vehicles[i].rot;
                d.type = physics::Kinematic;
                p->vehicles[i] = physics::body_create(&p->world, d);
            }
            physics::body_set_transform(&p->world, p->vehicles[i], s.vehicles[i].pos, s.vehicles[i].rot);
            physics::body_set_velocity(&p->world, p->vehicles[i], s.vehicles[i].vel);   // carries a rat on its deck
        }
    }

    void predictor_step(Predictor* p, const GameState& s, int player, const PlayerInput& in, uint32_t seq) {
        const Player& me = s.players[player];
        if (me.vehicle != NOBODY) {
            p->position = me.pos;
            p->motion = RatMotion{};
            physics::character_set_position(&p->world, &p->character, p->position);
            p->history[seq % 128] = {seq, p->position};
            return;
        }
        const Prop* held = find_prop(s, me.held);
        const float speed = carry_speed(me);
        const bool frozen = me.dead > 0.0f || me.knocked > 0.0f || s.desk.user == player;
        uint32_t ignore = physics::INVALID_BODY;
        if (held) {
            const auto it = p->proxies.find(held->id);
            if (it != p->proxies.end()) ignore = it->second.body;
        }
        rat_move(&p->world, &p->character, &p->motion, world_at(p->level), in, frozen, speed, physics::DPTS, ignore, nullptr);
        physics::world_step(&p->world, physics::DPTS);
        p->position = physics::character_position(&p->world, &p->character);
        p->history[seq % 128] = {seq, p->position};
    }

    void predictor_correct(Predictor* p, const GameState& s, int player, uint32_t ack) {
        const Player& me = s.players[player];
        const Predictor::Past past = p->history[ack % 128];
        const glm::vec3 then = past.seq == ack && ack ? past.pos : p->position;
        const glm::vec3 error = me.pos - then;
        const float size = glm::length(error);
        if (size < 0.02f) return;
        // large errors (respawn, knocked, teleport) snap; small ones are blended in
        const glm::vec3 fix = size > 1.5f ? error : error * 0.2f;
        p->position += fix;
        if (size > 1.5f) {
            p->position = me.pos;
            p->motion = RatMotion{};
        }
        for (Predictor::Past& h : p->history) h.pos += fix;
        physics::character_set_position(&p->world, &p->character, p->position);
    }
}
