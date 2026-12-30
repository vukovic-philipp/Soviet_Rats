// Loopback checks for NET-01..06.
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#undef near
#undef far
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket close
#endif

#include <glm/gtc/constants.hpp>

#include <spaghetti/portmap.hpp>

#include "test.hpp"
#include "session.hpp"

using namespace rats;

namespace {
    struct Game {
        Sim sim;
        Host host;
        Client clients[4];
        double now = 0.0;
        uint32_t seq = 0;
        PlayerInput input[4];

        Game() {
            sim_create(&sim, 1);
            sim_add_player(&sim, "host");
            CHECK(host_start(&host, &sim, 0));
        }
        ~Game() {
            for (Client& c : clients) client_close(&c);
            host_stop(&host);
            sim_destroy(&sim);
        }
        bool join(int i) {
            return client_connect(&clients[i], "127.0.0.1", net::udp_port(&host.socket), "guest", now);
        }
        void run(int ticks, bool silent_first = false) {
            for (int t = 0; t < ticks; t++) {
                now += physics::DPTS;
                seq++;
                for (int i = 0; i < 4; i++)
                    if (!(silent_first && i == 0)) client_send_input(&clients[i], seq, input[i]);
                std::this_thread::sleep_for(std::chrono::microseconds(200));   // let loopback deliver
                host_receive(&host, now);
                sim_step(&sim);
                if (t % 2 == 0) host_broadcast(&host);
                for (int i = 0; i < 4; i++)
                    if (!(silent_first && i == 0)) client_receive(&clients[i], now);
            }
        }
    };

    void test_join_play_leave() {
        Game g;
        for (int i = 0; i < 3; i++) CHECK(g.join(i));
        g.run(40);
        for (int i = 0; i < 3; i++) {
            CHECK(g.clients[i].link == Link::Connected);
            CHECK(g.clients[i].player == i + 1);
            CHECK(g.clients[i].state.props.size() == g.sim.state.props.size());
            CHECK(g.clients[i].state.contract.id == 1);
        }

        CHECK(g.join(3));                       // a fifth rat
        g.run(20);
        CHECK(g.clients[3].link == Link::Refused);
        CHECK(!g.clients[3].problem.empty());

        const float z = g.sim.state.players[2].pos.z;
        g.input[1].move_y = 1.0f;               // client 1 is player 2
        g.run(60);
        CHECK(z - g.sim.state.players[2].pos.z > 2.0f);
        CHECK(std::fabs(g.clients[0].state.players[2].pos.z - g.sim.state.players[2].pos.z) < 0.2f);
        CHECK(g.clients[1].ack > 0);

        client_close(&g.clients[2]);            // polite leave
        g.run(10);
        CHECK(!g.sim.state.players[3].active);

        g.run(int((tune::NET_TIMEOUT + 1) * 60), true);   // client 0 goes silent
        CHECK(!g.sim.state.players[1].active);
    }

    // CON-08, BUR-02: guests see the computer at work and follow the host from level to level.
    void test_guests_follow_to_the_site() {
        Game g;
        CHECK(sim_load(&g.sim, BUREAU));
        g.sim.state.ledger.stars[2] = 3;
        g.sim.state.ledger.bulbles = 1234;
        CHECK(g.join(0));
        g.run(30);
        const Client& c = g.clients[0];
        CHECK(c.state.bureau && c.state.slots.empty() && c.state.ledger.stars[2] == 3 && c.state.ledger.bulbles == 1234);
        Predictor p;
        CHECK(predictor_create(&p, c.state.players[1].pos, level_of(c.state)));
        const auto play = [&](int ticks) {
            for (int t = 0; t < ticks; t++) {
                const uint32_t seen = c.tick;
                g.run(1);
                if (c.tick != seen) {
                    predictor_sync(&p, c.state);
                    predictor_correct(&p, c.state, 1, c.ack);
                }
                predictor_step(&p, c.state, 1, g.input[0], g.seq);
            }
        };
        // the guest signs, not the host
        sim_teleport_player(&g.sim, 1, {-1.1f, 0.5f, 0.0f}, 0.0f);
        g.input[0].yaw = -glm::half_pi<float>();
        play(20);
        g.input[0].presses[PressUse]++;
        play(10);
        CHECK(c.state.desk.user == 1 && c.state.desk.page == DeskPage::Home);
        g.input[0].presses[PressUse]++;
        play(10);
        CHECK(c.state.desk.page == DeskPage::Contracts);
        g.input[0].move_x = 1.0f;
        play(10);
        g.input[0].move_x = 0.0f;
        play(10);
        const int chosen = c.state.desk.contract;
        CHECK(is_generated(chosen) && c.state.ledger.board == g.sim.state.ledger.board);
        CHECK(contract_at(chosen).category == Category::Medium);
        for (int i = 0; i < 2; i++) { g.input[0].presses[PressUse]++; play(10); }
        CHECK(c.state.desk.page == DeskPage::Packing && c.state.loadout.machine[0] == 1 && c.state.loadout.machine[2] == 0);
        CHECK(c.state.ledger.owned == g.sim.state.ledger.owned && owned_of(c.state.ledger, 0) == 1);
        g.input[0].presses[PressUse]++;
        play(10);
        CHECK(c.state.desk.page == DeskPage::Machines);
        g.input[0].presses[PressUse]++;
        play(10);
        CHECK(c.state.loadout.machine[0] == 0);
        g.input[0].presses[PressThrow]++;
        play(10);
        g.input[0].move_y = 1.0f;                     // up from the first line: to the signature
        play(10);
        g.input[0].move_y = 0.0f;
        play(10);
        CHECK(c.state.desk.page == DeskPage::Packing && c.state.desk.row == LoadSign);
        g.input[0].presses[PressUse]++;
        play(10);
        CHECK(c.state.desk.signing > 0.0f);
        play(int(tune::SIGN_SECONDS * 60) + 60);
        CHECK(!c.state.bureau && c.state.contract.id == chosen && c.state.slots.size() == contract_at(chosen).slots.size());
        CHECK(p.level == chosen);
        CHECK(glm::distance(p.position, g.sim.state.players[1].pos) < 0.3f);
        g.input[0].move_y = 1.0f;
        g.input[0].yaw = 0.0f;
        play(40);
        CHECK(glm::distance(p.position, g.sim.state.players[1].pos) < 0.6f);
        predictor_destroy(&p);

        // the largest building, all of it, in one snapshot
        CHECK(sim_load(&g.sim, 12));
        const Contract& big = contracts()[12];
        for (size_t i = 0; i < big.slots.size(); i++)
            CHECK(sim_place_panel(&g.sim, sim_spawn_prop(&g.sim, big.slots[i].kind, big.slots[i].pos), int(i)));
        g.input[0].move_y = 0.0f;
        g.run(20);
        CHECK(c.state.contract.id == 12 && c.state.props.size() == g.sim.state.props.size());
    }

    void test_wire_rejects_damage() {
        Sim sim;
        sim_create(&sim, 3);
        sim_add_player(&sim, "a");
        sim.state.vehicles[1].beacon = true;
        const Contract& plan = contracts()[3];
        const uint16_t loose = sim_spawn_prop(&sim, plan.slots[2].kind, plan.slots[2].pos);
        find_prop(sim.state, loose)->quality = 0.6f;
        CHECK(sim_place_panel(&sim, loose, 2));
        sim.state.slots[2].joints = 5;
        sim.state.players[0].muddy = 2.5f;
        for (int i = 0; i < 30; i++) sim_step(&sim);
        sim.state.blobs.push_back({{1, 2, 3}, {4, 5, 6}, 0});
        sim.state.splats.push_back({{3, 2, 1}, {0, 0, 1}});
        sim.state.power.on = true;
        sim.state.power.hung = 5;
        sim.state.power.cables = {{MAINS, 2, 0, {{{1, 2, 3}}, {{4, 5, 6}, BendKind::Pinned, 9, {0, 0, 1}}}, {}}, {2, LOOSE, 77, {}, {}}};
        sim.state.power.canals = {{9, {0.5f, 0.25f, 0}}};
        std::vector<uint8_t> packet;
        write_state(&packet, sim.state, 7, 3);
        GameState back;
        uint32_t tick = 0, ack = 0;
        CHECK(read_state(packet.data(), packet.size(), &back, &tick, &ack));
        CHECK(tick == 7 && ack == 3 && back.props.size() == sim.state.props.size());
        CHECK(glm::distance(back.props[0].pos, sim.state.props[0].pos) < 0.01f);
        CHECK(std::strcmp(back.players[0].name, "a") == 0);
        CHECK(glm::distance(back.vehicles[2].pos, sim.state.vehicles[2].pos) < 0.01f);
        CHECK(std::fabs(back.vehicles[0].hoist.rope - sim.state.vehicles[0].hoist.rope) < 0.01f);
        CHECK(back.vehicles[1].beacon && !back.vehicles[0].beacon);
        CHECK(back.contract.deaths == sim.state.contract.deaths);
        CHECK(back.tub.prop == sim.state.tub.prop && back.tub.dollops == tune::TUB_DOLLOPS && back.slots[2].joints == 5 && back.players[0].muddy > 1.5f);
        CHECK(back.blobs.size() == 1 && glm::distance(back.blobs[0].vel, {4, 5, 6}) < 0.01f && back.power.on && back.power.hung == 5 && back.power.cables.size() == 2 && back.power.cables[0].from == MAINS && back.power.cables[0].to == 2
              && back.power.cables[0].bends.size() == 2 && glm::distance(back.power.cables[0].bends[1].pos, {4, 5, 6}) < 0.01f && back.power.cables[0].bends[0].kind == BendKind::Auto
              && back.power.cables[0].bends[1].kind == BendKind::Pinned && back.power.cables[0].bends[1].on == 9 && back.power.cables[0].bends[1].normal.z > 0.99f
              && back.power.canals.size() == 1 && back.power.canals[0].panel == 9 && glm::distance(back.power.canals[0].at, {0.5f, 0.25f, 0}) < 0.01f && back.power.cables[1].to == LOOSE && back.power.cables[1].plug == 77);
        CHECK(back.splats.size() == 1 && back.splats[0].normal.z > 0.99f);
        for (size_t cut = 0; cut < packet.size(); cut += 7)
            CHECK(!read_state(packet.data(), cut, &back, &tick, &ack));
        std::vector<uint8_t> noise(packet.size(), 0xFF);
        std::memcpy(noise.data(), packet.data(), 5);
        CHECK(!read_state(noise.data(), noise.size(), &back, &tick, &ack));
        CHECK(packet.size() < 8000);
        sim_destroy(&sim);
    }

    void test_buildings_travel_once() {   // NET-12
        Game g;
        CHECK(sim_load(&g.sim, 13));                                        // the depot: two walls in a row for a wide one
        const Contract& plan = contracts()[13];
        const auto put = [&](Kind kind, int slot) {
            const uint16_t id = sim_spawn_prop(&g.sim, kind, plan.slots[size_t(slot)].pos);
            find_prop(g.sim.state, id)->quality = 0.5f;
            CHECK(sim_place_panel(&g.sim, id, slot));
            return id;
        };
        const uint16_t wide = put(Kind::PanelWall2, 0);
        put(Kind::PanelDoor, 2);
        CHECK(g.join(0));
        g.run(20);
        const Client& c = g.clients[0];
        const auto same = [&] {
            const GameState &a = g.sim.state, &b = c.state;
            bool ok = a.props.size() == b.props.size() && a.slots.size() == b.slots.size();
            for (size_t i = 0; ok && i < a.slots.size(); i++) ok = a.slots[i].prop == b.slots[i].prop && a.slots[i].mortared == b.slots[i].mortared && a.slots[i].joints == b.slots[i].joints;
            for (const Prop& p : a.props) {
                const Prop* q = find_prop(b, p.id);
                ok = ok && q && q->kind == p.kind && q->flags == p.flags && glm::distance(q->pos, p.pos) < 0.05f && std::fabs(glm::dot(q->rot, p.rot)) > 0.999f && std::fabs(q->quality - p.quality) < 0.01f;
            }
            return ok;
        };
        CHECK(same() && c.state.slots[0].prop == wide && c.state.slots[1].prop == wide);
        // it is left out as long as nothing changes, and there again at once when something does
        std::vector<uint8_t> with, without;
        write_state(&with, g.sim.state, 1, 1);
        write_state(&without, g.sim.state, 1, 1, c.building.revision);
        CHECK(c.building.revision && without.size() < with.size());
        CHECK(g.host.peers[0].building == c.building.revision);
        GameState back;
        uint32_t tick = 0, ack = 0;
        CHECK(!read_state(without.data(), without.size(), &back, &tick, &ack));       // without the building it is useless
        Building other = c.building;
        other.revision++;
        CHECK(!read_state(without.data(), without.size(), &back, &tick, &ack, &other));
        g.sim.state.slots[2].joints = 3;
        put(Kind::PanelDoor, 3);
        g.run(6);
        CHECK(same() && c.state.slots[2].joints == 3);
        sim_remove_prop(&g.sim, wide);
        g.run(6);
        CHECK(same() && !c.state.slots[0].prop && !c.state.slots[1].prop);
        for (size_t i = 0; i < with.size(); i++) {                          // damaged ones are refused or harmless
            std::vector<uint8_t> bad = with;
            bad[i] ^= 0x55;
            Building have;
            read_state(bad.data(), bad.size(), &back, &tick, &ack, &have);
        }
    }

    void test_a_gigantic_house_travels() {   // NET-12, NET-10, CON-07
        int id = 0;
        for (uint32_t board = 1; board <= 20; board++)
            if (const int next = offer(board, Category::Gigantic, 3); !id || contract_at(next).slots.size() > contract_at(id).slots.size()) id = next;
        const Contract& plan = contract_at(id);
        Game g;
        CHECK(sim_load(&g.sim, id));
        for (size_t i = 0; i < plan.slots.size(); i++) CHECK(sim_place_panel(&g.sim, sim_spawn_prop(&g.sim, plan.slots[i].kind, plan.slots[i].pos), int(i)));
        CHECK(g.join(0));
        g.run(40);
        const Client& c = g.clients[0];
        CHECK(plan.slots.size() > 700 && c.state.contract.id == id && c.state.slots.size() == plan.slots.size() && c.state.props.size() == g.sim.state.props.size());
        std::vector<uint8_t> packet;
        write_state(&packet, g.sim.state, 1, 1);
        CHECK(packet.size() < 8000);                                        // 1064 panels take 4 bytes each
        write_state(&packet, g.sim.state, 1, 1, c.building.revision);
        CHECK(packet.size() < 2000);
        Predictor p;
        CHECK(predictor_create(&p, c.state.players[1].pos, id));
        predictor_sync(&p, c.state);
        for (int i = 0; i < 20; i++) { g.run(1); predictor_sync(&p, c.state); predictor_step(&p, c.state, 1, g.input[0], g.seq); }
        CHECK(glm::distance(p.position, g.sim.state.players[1].pos) < 0.3f);
        predictor_destroy(&p);
    }

    void test_prediction_follows_the_host() {   // NET-05
        Game g;
        CHECK(g.join(0));
        g.run(30);
        Predictor p;
        CHECK(predictor_create(&p, g.clients[0].state.players[1].pos, 1));
        g.input[0].move_y = 1.0f;
        uint32_t seen = g.clients[0].tick;
        for (int t = 0; t < 90; t++) {
            g.run(1);
            if (g.clients[0].tick != seen) {
                seen = g.clients[0].tick;
                predictor_sync(&p, g.clients[0].state);
                predictor_correct(&p, g.clients[0].state, 1, g.clients[0].ack);
            }
            predictor_step(&p, g.clients[0].state, 1, g.input[0], g.seq);
        }
        CHECK(glm::distance(p.position, g.sim.state.players[1].pos) < 0.6f);
        CHECK(p.position.z < 8.0f);

        // at the wheel the prediction sits in the seat, and everybody sees the truck move
        const int lorry = int(VehicleKind::Truck);
        g.input[0].move_y = 0.0f;
        const glm::vec3 seat = vehicle_eye(g.sim.state, lorry);
        sim_teleport_player(&g.sim, 1, {seat.x, 0.5f, seat.z - 1.5f}, 0.0f);
        g.input[0].yaw = glm::pi<float>();
        g.run(20);
        g.input[0].presses[PressUse]++;
        g.run(10);
        CHECK(g.sim.state.players[1].vehicle == lorry);
        const glm::vec3 parked = g.sim.state.vehicles[lorry].pos;
        g.input[0].move_y = 1.0f;
        g.run(150);
        CHECK(g.clients[0].state.players[1].vehicle == lorry);
        CHECK(glm::distance(g.clients[0].state.vehicles[lorry].pos, parked) > 3.0f);
        predictor_sync(&p, g.clients[0].state);
        predictor_step(&p, g.clients[0].state, 1, g.input[0], g.seq);
        CHECK(glm::distance(p.position + glm::vec3(0, tune::RAT_EYE, 0), vehicle_eye(g.clients[0].state, lorry)) < 0.05f);
        predictor_destroy(&p);
    }

    void test_addresses() {   // NET-02
        std::string host;
        uint16_t port = 27015;
        CHECK(split_address(" 10.0.0.7 ", &host, &port) && host == "10.0.0.7" && port == 27015);
        CHECK(split_address("rats.example:27016", &host, &port) && host == "rats.example" && port == 27016);
        for (const char* bad : {"", "  ", ":5", "a:", "a:0", "a:70000", "a:1x", "a:1:2"}) CHECK(!split_address(bad, &host, &port));
        CHECK(net::to_text({htonl(0x0A000007), 27015}, 27015) == "10.0.0.7");
        CHECK(net::to_text({htonl(0x0A000007), 5}, 27015) == "10.0.0.7:5");
        CHECK(net::is_public(htonl(0x08080808)));
        for (uint32_t h : {0x00000000u, 0x0A010203u, 0x64400001u, 0x7F000001u, 0xA9FE0101u, 0xAC1F0001u, 0xC0A80001u}) CHECK(!net::is_public(htonl(h)));
    }

    void test_big_snapshots_arrive_in_parts() {   // NET-10
        Game g;
        for (int i = 0; i < 60; i++) sim_spawn_prop(&g.sim, Kind::Sand, {-10.0f + float(i % 10), 0.3f + 0.4f * float(i / 10), -12.0f});
        CHECK(g.join(0));
        g.run(40);
        std::vector<uint8_t> packet;
        write_state(&packet, g.sim.state, 1, 1);
        CHECK(packet.size() > size_t(tune::NET_DATAGRAM));
        CHECK(g.clients[0].link == Link::Connected);
        CHECK(g.clients[0].tick > 10);
        CHECK(g.clients[0].state.props.size() == g.sim.state.props.size());

        // parts of any shape must be survivable
        net::Socket liar;
        CHECK(net::udp_open(&liar, 0));
        Client c;
        CHECK(client_connect(&c, "127.0.0.1", net::udp_port(&liar), "x", 0.0));
        c.link = Link::Connected;
        net::Address to;
        net::resolve("127.0.0.1", net::udp_port(&c.socket), &to);
        for (int count : {0, 1, 2, 13, 14, 32, 255})
            for (int index : {0, 1, 12, 254})
                for (size_t size : {size_t(0), size_t(5), size_t(1189), size_t(1300)}) {
                    std::vector<uint8_t> d(11 + size, 0xFF);
                    std::memcpy(d.data(), &PROTOCOL_MAGIC, 4);
                    d[4] = uint8_t(Msg::Part);
                    d[9] = uint8_t(index);
                    d[10] = uint8_t(count);
                    net::udp_send(&liar, to, d.data(), d.size());
                    CHECK(!client_receive(&c, 0.0));
                }
        client_close(&c);
        net::udp_close(&liar);
    }

    void test_rejoin() {   // NET-09
        Game g;
        CHECK(g.join(0));
        g.input[0].presses[PressRespawn] = 3;
        g.run(30);
        const int player = g.clients[0].player;
        // the host says nothing for a while, the client keeps trying
        for (int t = 0; t < int((tune::NET_TIMEOUT + 2) * 60); t++) {
            g.now += physics::DPTS;
            client_receive(&g.clients[0], g.now);
        }
        CHECK(g.clients[0].link == Link::Connecting && g.clients[0].rejoining);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        g.run(30);
        CHECK(g.clients[0].link == Link::Connected && !g.clients[0].rejoining);
        CHECK(g.clients[0].player == player);
        sim_teleport_player(&g.sim, player, {3.0f, 0.5f, 9.0f}, 0.0f);

        // thrown out by the host: comes back as a new rat, and old presses do not count again
        sim_remove_player(&g.sim, player);
        g.host.peers.clear();
        for (int t = 0; t < int((tune::NET_TIMEOUT + 1) * 60); t++) {
            g.now += physics::DPTS;
            client_receive(&g.clients[0], g.now);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        host_receive(&g.host, g.now);
        CHECK(g.host.peers.size() == 1);
        sim_teleport_player(&g.sim, player, {3.0f, 0.5f, 9.0f}, 0.0f);
        g.run(20);
        CHECK(g.clients[0].link == Link::Connected);
        CHECK(g.sim.state.players[player].pos.x > 2.0f);

        for (int t = 0; t < int((tune::NET_TIMEOUT + tune::NET_REJOIN + 1) * 60); t++) {
            g.now += physics::DPTS;
            client_receive(&g.clients[0], g.now);
        }
        CHECK(g.clients[0].link == Link::Lost);
    }

    void test_find_yards() {   // NET-08
        Game g;
        const uint16_t port = net::udp_port(&g.host.socket);
        Finder f;
        const auto look = [&](int ms) {
            for (int i = 0; i < ms / 5; i++) {
                g.now += 0.05;
                finder_update(&f, port, g.now);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                if (g.host.socket.handle != -1) host_receive(&g.host, g.now);
            }
        };
        look(200);
        CHECK(f.yards.size() == 1);
        if (f.yards.size() == 1) {
            CHECK(f.yards[0].host == "host" && f.yards[0].players == 1 && f.yards[0].compatible);
            CHECK(f.yards[0].address.port == port);
        }
        host_stop(&g.host);
        look(500);
        CHECK(f.yards.empty());
        finder_close(&f);
    }

    // A pretend home router on the loopback address.
    struct Router {
        net::Socket ssdp;
        intptr_t listener = -1;
        uint16_t http_port = 0;
        std::atomic<bool> stop{false}, open{false};
        std::atomic<int> external_port{0};
        bool refuse = false;
        std::string external = "203.0.113.10";
        std::thread thread;

        void start() {
            CHECK(net::udp_open(&ssdp, 0));
            const auto s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            sockaddr_in a{};
            a.sin_family = AF_INET;
            a.sin_addr.s_addr = htonl(0x7F000001);
            CHECK(bind(s, reinterpret_cast<const sockaddr*>(&a), sizeof(a)) == 0);
            listen(s, 8);
            socklen_t len = sizeof(a);
            getsockname(s, reinterpret_cast<sockaddr*>(&a), &len);
            http_port = ntohs(a.sin_port);
            listener = intptr_t(s);
            thread = std::thread([this] { while (!stop) step(); });
        }
        ~Router() {
            stop = true;
            if (thread.joinable()) thread.join();
            closesocket(listener);
            net::udp_close(&ssdp);
        }
        void step() {
            char buffer[8192];
            net::Address from;
            while (net::udp_receive(&ssdp, &from, buffer, sizeof(buffer)) >= 0) {
                const std::string r = "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=120\r\nLocation: http://127.0.0.1:" + std::to_string(http_port) + "/desc.xml\r\n\r\n";
                net::udp_send(&ssdp, from, r.data(), r.size());
            }
            fd_set set;
            FD_ZERO(&set);
            FD_SET(listener, &set);
            timeval t{0, 10000};
            if (select(int(listener) + 1, &set, nullptr, nullptr, &t) <= 0) return;
            const auto c = accept(listener, nullptr, nullptr);
            std::string request;
            while (request.find("\r\n\r\n") == std::string::npos || (request[0] == 'P' && request.find("Envelope>") == std::string::npos)) {
                const int n = int(recv(c, buffer, sizeof(buffer), 0));
                if (n <= 0) break;
                request.append(buffer, size_t(n));
            }
            const auto has = [&](const std::string& s) { return request.find(s) != std::string::npos; };
            std::string body = "<s:Envelope/>", status = "200 OK";
            if (request.starts_with("GET /desc.xml "))
                body = "<root><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType><controlURL>/no</controlURL></service>"
                       "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/ctl</controlURL></service></root>";
            else if (!has("POST /ctl ")) status = "404 Not Found";
            else if (has("#AddPortMapping\"")) {
                CHECK(has("<NewInternalClient>127.0.0.1</NewInternalClient>") && has("<NewInternalPort>4000</NewInternalPort>") && has("<NewProtocol>UDP<"));
                const char* error = refuse ? "606" : has("<NewExternalPort>4000<") ? "718" : !has("<NewLeaseDuration>0<") ? "725" : nullptr;
                if (error) { status = "500 Internal Server Error"; body = std::string("<errorCode>") + error + "</errorCode>"; }
                else { open = true; external_port = std::atoi(request.c_str() + request.find("<NewExternalPort>") + 17); }
            } else if (has("#GetExternalIPAddress\"")) body = "<NewExternalIPAddress>" + external + "</NewExternalIPAddress>";
            else if (has("#DeletePortMapping\"") && has("<NewExternalPort>" + std::to_string(external_port) + "<")) open = false;
            char size[16];
            std::snprintf(size, sizeof(size), "%x", unsigned(body.size()));
            const std::string reply = "HTTP/1.1 " + status + "\r\nTransfer-Encoding: chunked\r\n\r\n" + size + "\r\n" + body + "\r\n0\r\n\r\n";
            send(c, reply.data(), int(reply.size()), 0);
            closesocket(c);
        }
    };

    net::PortMapStatus settle(const net::PortMap& m) {
        for (int i = 0; i < 600 && net::portmap_status(&m).state == net::PortMapState::Searching; i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        return net::portmap_status(&m);
    }

    void test_router_opens_the_port() {   // NET-11
        net::PortMap m;
        net::Address at;
        net::resolve("127.0.0.1", 0, &at);
        {
            Router r;
            r.start();
            at.port = net::udp_port(&r.ssdp);
            net::portmap_start(&m, 4000, "test", &at);
            const net::PortMapStatus s = settle(m);
            CHECK(s.state == net::PortMapState::Open);
            CHECK(net::to_text(s.external, 0) == "203.0.113.10:4001");   // 4000 was taken
            CHECK(r.open);
            net::portmap_stop(&m);
            CHECK(!r.open);
        }
        {
            Router r;
            r.refuse = true;
            r.start();
            at.port = net::udp_port(&r.ssdp);
            net::portmap_start(&m, 4000, "test", &at);
            CHECK(settle(m).state == net::PortMapState::Refused);
            net::portmap_stop(&m);
        }
        net::Socket silent;
        CHECK(net::udp_open(&silent, 0));
        at.port = net::udp_port(&silent);
        net::portmap_start(&m, 4000, "test", &at);
        CHECK(settle(m).state == net::PortMapState::NoRouter);
        net::portmap_stop(&m);
        net::udp_close(&silent);
    }
}

int main() {
    rats::set_assets(RATS_ASSETS);
    test_join_play_leave();
    test_guests_follow_to_the_site();
    test_wire_rejects_damage();
    test_buildings_travel_once();
    test_a_gigantic_house_travels();
    test_prediction_follows_the_host();
    test_addresses();
    test_big_snapshots_arrive_in_parts();
    test_rejoin();
    test_find_yards();
    test_router_opens_the_port();
    return TEST_RESULT();
}
