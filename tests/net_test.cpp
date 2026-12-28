// Loopback checks for NET-01..06.
#include <chrono>
#include <cstring>
#include <thread>

#include <glm/gtc/constants.hpp>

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

    void test_wire_rejects_damage() {
        Sim sim;
        sim_create(&sim, 3);
        sim_add_player(&sim, "a");
        for (int i = 0; i < 30; i++) sim_step(&sim);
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
        CHECK(back.contract.deaths == sim.state.contract.deaths);
        for (size_t cut = 0; cut < packet.size(); cut += 7)
            CHECK(!read_state(packet.data(), cut, &back, &tick, &ack));
        std::vector<uint8_t> noise(packet.size(), 0xFF);
        std::memcpy(noise.data(), packet.data(), 5);
        CHECK(!read_state(noise.data(), noise.size(), &back, &tick, &ack));
        CHECK(packet.size() < 8000);
        sim_destroy(&sim);
    }

    void test_prediction_follows_the_host() {   // NET-05
        Game g;
        CHECK(g.join(0));
        g.run(30);
        Predictor p;
        CHECK(predictor_create(&p, g.clients[0].state.players[1].pos));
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
        const float x = g.sim.state.vehicles[lorry].pos.x;
        g.input[0].move_y = 1.0f;
        g.run(150);
        CHECK(g.clients[0].state.players[1].vehicle == lorry);
        CHECK(g.clients[0].state.vehicles[lorry].pos.x > x + 3.0f);
        predictor_sync(&p, g.clients[0].state);
        predictor_step(&p, g.clients[0].state, 1, g.input[0], g.seq);
        CHECK(glm::distance(p.position + glm::vec3(0, tune::RAT_EYE, 0), vehicle_eye(g.clients[0].state, lorry)) < 0.05f);
        predictor_destroy(&p);
    }
}

int main() {
    rats::set_assets(RATS_ASSETS);
    test_join_play_leave();
    test_wire_rejects_damage();
    test_prediction_follows_the_host();
    return TEST_RESULT();
}
