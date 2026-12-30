#pragma once
// Listen-server networking (GDD section 11). The host owns the Sim; clients send input and mirror state.
#include <string>
#include <unordered_map>
#include <vector>

#include <spaghetti/net.hpp>

#include "sim.hpp"

namespace rats {
    namespace net = spaghetti::net;

    constexpr uint32_t PROTOCOL_MAGIC = 0x53544152;   // "RATS"
    constexpr uint16_t PROTOCOL_VERSION = 21;

    enum class Msg : uint8_t { Hello = 1, Welcome, Reject, Input, Snapshot, Bye, Part, Query, Yard };

    // NET-12: the building only travels while the other side does not have it as it is now. It is known by a number made
    // from its contents; the client tells the host with every input which one it has.
    struct Building {
        uint32_t revision = 0;           // 0 = none
        std::vector<SlotState> slots;
        std::vector<Prop> panels;        // the ones in the slots
    };
    void write_state(std::vector<uint8_t>* out, const GameState& s, uint32_t tick, uint32_t ack, uint32_t known = 0);
    // `have`: the last building that came, replaced if there is another one in here.
    bool read_state(const uint8_t* data, size_t size, GameState* s, uint32_t* tick, uint32_t* ack, Building* have = nullptr);

    struct Peer {
        net::Address address;
        int player = -1;
        double last_heard = 0.0;
        uint32_t last_input = 0;
        uint32_t building = 0;           // the revision it has
    };

    struct Host {
        net::Socket socket;
        Sim* sim = nullptr;
        std::vector<Peer> peers;
        uint32_t tick = 0;
        uint32_t id = 0;                 // tells yards apart that answer from several addresses
    };

    bool host_start(Host* h, Sim* sim, uint16_t port);
    void host_receive(Host* h, double now);      // joins, inputs, leaves, timeouts
    void host_broadcast(Host* h);                // one snapshot to every peer
    void host_stop(Host* h);

    enum class Link { Idle, Connecting, Connected, Refused, Lost };

    struct Client {
        net::Socket socket;
        net::Address server;
        Link link = Link::Idle;
        std::string name, problem;
        int player = -1;
        GameState state;                 // latest snapshot
        uint32_t tick = 0;
        uint32_t ack = 0;                // newest input the host has applied
        Building building;
        double last_heard = 0.0, last_hello = 0.0;
        bool rejoining = false;          // was in, lost the host, knocks again

        // the snapshot being put together from parts
        uint32_t part_tick = 0, parts_here = 0;     // a bit per part
        std::vector<uint8_t> parts;
        size_t parts_size = 0;
    };

    // "address" or "address:port"; port is the one to use when none is given.
    bool split_address(const std::string& text, std::string* host, uint16_t* port);
    bool client_connect(Client* c, const char* host, uint16_t port, const char* name, double now);
    bool client_receive(Client* c, double now);  // true when a newer snapshot arrived
    void client_send_input(Client* c, uint32_t seq, const PlayerInput& in);
    void client_close(Client* c);

    // Yards on the same network (NET-08), found by broadcast.
    struct Yard {
        net::Address address;
        uint32_t id = 0;
        std::string host;                // name of the hosting rat
        int players = 0;
        bool compatible = true;
        double heard = 0.0;
    };
    struct Finder {
        net::Socket socket;
        double last_query = -100.0;
        std::vector<Yard> yards;
    };
    void finder_update(Finder* f, uint16_t port, double now);   // call every frame while looking
    void finder_close(Finder* f);

    // Client-side prediction of the local rat (NET-05): a private physics world with the yard and
    // kinematic stand-ins for the things the host reports.
    struct Predictor {
        physics::World world{};
        physics::Character character{};
        RatMotion motion;
        glm::vec3 position{0.0f};
        struct Proxy { uint32_t body; bool slotted; glm::vec3 pos; };
        std::unordered_map<uint16_t, Proxy> proxies;
        uint32_t vehicles[tune::VEHICLES] = {};
        struct Past { uint32_t seq = 0; glm::vec3 pos{0.0f}; };
        Past history[128];
        int level = BUREAU;
    };

    bool predictor_create(Predictor* p, glm::vec3 start, int level);
    void predictor_destroy(Predictor* p);
    void predictor_sync(Predictor* p, const GameState& s);                              // proxies; follows the host to another level
    void predictor_step(Predictor* p, const GameState& s, int player, const PlayerInput& in, uint32_t seq);
    void predictor_correct(Predictor* p, const GameState& s, int player, uint32_t ack); // after a snapshot
}
