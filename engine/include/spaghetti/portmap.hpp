#pragma once
#include <memory>

#include <spaghetti/net.hpp>

// Asks the home router (UPnP Internet Gateway Device) to forward a UDP port to this computer, so that players
// from the internet can reach it. Talks to the router only, on a thread of its own.
namespace spaghetti::net {
    enum class PortMapState {
        Idle,
        Searching,
        Open,        // forwarded; external is the address to join
        NoRouter,    // nothing on the network answered
        Refused      // a router answered but would not forward the port
    };

    struct PortMapStatus {
        PortMapState state = PortMapState::Idle;
        Address external;        // host 0 if the router did not tell
    };

    struct PortMapJob;
    struct PortMap {
        std::shared_ptr<PortMapJob> job;
    };

    // search: where to look for the router; nullptr = the multicast group of the local networks.
    void portmap_start(PortMap* m, uint16_t port, const char* label, const Address* search = nullptr);
    PortMapStatus portmap_status(const PortMap* m);
    // Closes the port again. Waits for the router, a second or so at most.
    void portmap_stop(PortMap* m);
}
