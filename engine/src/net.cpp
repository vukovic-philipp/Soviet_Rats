#include <spaghetti/net.hpp>

#include <cstring>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <fcntl.h>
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
}
