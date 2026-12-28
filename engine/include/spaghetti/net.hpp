#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Minimal non-blocking IPv4 UDP sockets (Winsock / BSD). Reliability is the game protocol's job.
namespace spaghetti::net {
    struct Address {
        uint32_t host = 0;   // network byte order
        uint16_t port = 0;   // host byte order
        bool operator==(const Address&) const = default;
    };

    struct Socket {
        intptr_t handle = -1;
    };

    // port 0 = any free port.
    bool udp_open(Socket* s, uint16_t port);
    void udp_close(Socket* s);
    uint16_t udp_port(const Socket* s);
    bool udp_send(Socket* s, const Address& to, const void* data, size_t size);
    // Size of the next datagram copied into buffer, or -1 when nothing is waiting.
    int udp_receive(Socket* s, Address* from, void* buffer, size_t capacity);
    // Dotted IPv4 or a host name.
    bool resolve(const char* host, uint16_t port, Address* out);
    // "1.2.3.4", with ":port" unless it is the usual one.
    std::string to_text(const Address& a, uint16_t usual_port);

    // The networks this computer is on, without loopback. Hosts are in network byte order.
    struct Network { uint32_t host = 0, broadcast = 0; };
    std::vector<Network> local_networks();
    // Our own address on the way to the internet, 0 if there is none. Sends nothing.
    uint32_t primary_host();
    // False for private, shared (carrier NAT), loopback and link-local addresses.
    bool is_public(uint32_t host);
}
