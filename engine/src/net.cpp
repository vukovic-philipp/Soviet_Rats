#include <spaghetti/net.hpp>

#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace spaghetti::net {
    namespace {
#ifdef _WIN32
        bool startup() {
            static const bool ok = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
            return ok;
        }
        using Native = SOCKET;
        using Length = int;
        void close_native(Native s) { closesocket(s); }
#else
        bool startup() { return true; }
        using Native = int;
        using Length = socklen_t;
        void close_native(Native s) { close(s); }
#endif
        sockaddr_in to_native(const Address& a) {
            sockaddr_in in{};
            in.sin_family = AF_INET;
            in.sin_addr.s_addr = a.host;
            in.sin_port = htons(a.port);
            return in;
        }
    }

    bool udp_open(Socket* s, uint16_t port) {
        if (!startup()) return false;
        const Native n = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (intptr_t(n) == -1) return false;
        const int broadcast = 1;
        setsockopt(n, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));
        const sockaddr_in addr = to_native(Address{0, port});
        if (bind(n, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) { close_native(n); return false; }
#ifdef _WIN32
        u_long nonblocking = 1;
        ioctlsocket(n, FIONBIO, &nonblocking);
        // Otherwise a packet sent to a closed port makes later receives fail.
        BOOL report = FALSE;
        DWORD bytes = 0;
        WSAIoctl(n, _WSAIOW(IOC_VENDOR, 12), &report, sizeof(report), nullptr, 0, &bytes, nullptr, nullptr);
#else
        fcntl(n, F_SETFL, fcntl(n, F_GETFL, 0) | O_NONBLOCK);
#endif
        s->handle = intptr_t(n);
        return true;
    }

    void udp_close(Socket* s) {
        if (s->handle != -1) close_native(Native(s->handle));
        s->handle = -1;
    }

    uint16_t udp_port(const Socket* s) {
        sockaddr_in addr{};
        Length len = sizeof(addr);
        if (s->handle == -1 || getsockname(Native(s->handle), reinterpret_cast<sockaddr*>(&addr), &len) != 0) return 0;
        return ntohs(addr.sin_port);
    }

    bool udp_send(Socket* s, const Address& to, const void* data, size_t size) {
        if (s->handle == -1) return false;
        const sockaddr_in addr = to_native(to);
        return sendto(Native(s->handle), static_cast<const char*>(data), int(size), 0,
                      reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == int(size);
    }

    int udp_receive(Socket* s, Address* from, void* buffer, size_t capacity) {
        if (s->handle == -1) return -1;
        sockaddr_in addr{};
        Length len = sizeof(addr);
        const int n = int(recvfrom(Native(s->handle), static_cast<char*>(buffer), int(capacity), 0,
                                   reinterpret_cast<sockaddr*>(&addr), &len));
        if (n < 0) return -1;
        from->host = addr.sin_addr.s_addr;
        from->port = ntohs(addr.sin_port);
        return n;
    }

    bool resolve(const char* host, uint16_t port, Address* out) {
        if (!startup()) return false;
        addrinfo hints{}, *result = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(host, nullptr, &hints, &result) != 0 || !result) return false;
        out->host = reinterpret_cast<const sockaddr_in*>(result->ai_addr)->sin_addr.s_addr;
        out->port = port;
        freeaddrinfo(result);
        return true;
    }

    std::string to_text(const Address& a, uint16_t usual_port) {
        const uint32_t h = ntohl(a.host);
        char text[32];
        const int n = std::snprintf(text, sizeof(text), "%u.%u.%u.%u", h >> 24, (h >> 16) & 255u, (h >> 8) & 255u, h & 255u);
        if (a.port != usual_port) std::snprintf(text + n, sizeof(text) - size_t(n), ":%u", unsigned(a.port));
        return text;
    }

    std::vector<Network> local_networks() {
        std::vector<Network> out;
        if (!startup()) return out;
#ifdef _WIN32
        const Native n = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (n == INVALID_SOCKET) return out;
        INTERFACE_INFO list[32];
        DWORD bytes = 0;
        if (WSAIoctl(n, SIO_GET_INTERFACE_LIST, nullptr, 0, list, sizeof(list), &bytes, nullptr, nullptr) == 0) {
            for (size_t i = 0; i < bytes / sizeof(INTERFACE_INFO); i++) {
                if (!(list[i].iiFlags & IFF_UP) || (list[i].iiFlags & IFF_LOOPBACK)) continue;
                const uint32_t host = list[i].iiAddress.AddressIn.sin_addr.s_addr, mask = list[i].iiNetmask.AddressIn.sin_addr.s_addr;
                if (host) out.push_back({host, host | ~mask});
            }
        }
        close_native(n);
#else
        ifaddrs* list = nullptr;
        if (getifaddrs(&list) != 0) return out;
        for (const ifaddrs* i = list; i; i = i->ifa_next) {
            if (!i->ifa_addr || !i->ifa_netmask || i->ifa_addr->sa_family != AF_INET) continue;
            if (!(i->ifa_flags & IFF_UP) || (i->ifa_flags & IFF_LOOPBACK)) continue;
            const uint32_t host = reinterpret_cast<const sockaddr_in*>(i->ifa_addr)->sin_addr.s_addr;
            const uint32_t mask = reinterpret_cast<const sockaddr_in*>(i->ifa_netmask)->sin_addr.s_addr;
            out.push_back({host, host | ~mask});
        }
        freeifaddrs(list);
#endif
        return out;
    }

    uint32_t primary_host() {
        if (!startup()) return 0;
        const Native n = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (intptr_t(n) == -1) return 0;
        // connecting a UDP socket only picks a route; 192.0.2.1 is reserved for documentation
        const sockaddr_in outside = to_native(Address{htonl(0xC0000201u), 9});
        sockaddr_in own{};
        Length len = sizeof(own);
        uint32_t host = 0;
        if (connect(n, reinterpret_cast<const sockaddr*>(&outside), sizeof(outside)) == 0
            && getsockname(n, reinterpret_cast<sockaddr*>(&own), &len) == 0) host = own.sin_addr.s_addr;
        close_native(n);
        return host;
    }

    bool is_public(uint32_t host) {
        const uint32_t h = ntohl(host);
        const auto in = [h](uint32_t net, int bits) { return (h >> (32 - bits)) == (net >> (32 - bits)); };
        return !(in(0x00000000u, 8) || in(0x0A000000u, 8) || in(0x64400000u, 10) || in(0x7F000000u, 8)
              || in(0xA9FE0000u, 16) || in(0xAC100000u, 12) || in(0xC0A80000u, 16) || h >= 0xE0000000u);
    }
}
