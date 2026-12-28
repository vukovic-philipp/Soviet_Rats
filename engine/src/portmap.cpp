#include <spaghetti/portmap.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace spaghetti::net {
    struct PortMapJob {
        std::thread thread;
        std::atomic<bool> stop{false};
        std::mutex lock;             // guards status
        PortMapStatus status;
        uint16_t port = 0;
        std::string label;
        Address search;
    };

    namespace {
        using Clock = std::chrono::steady_clock;
        constexpr size_t MAX_REPLY = 256 * 1024;
        constexpr int LEASE = 3600;              // seconds; a crashed game does not leave the port open for ever
        constexpr int RENEW = 1200;
        constexpr int PORTS_TRIED = 4;

#ifdef _WIN32
        using Native = SOCKET;
        using Length = int;
        constexpr int SEND_FLAGS = 0;
        void close_native(Native s) { closesocket(s); }
        void nonblocking(Native s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
#else
        using Native = int;
        using Length = socklen_t;
        constexpr int SEND_FLAGS = MSG_NOSIGNAL;
        void close_native(Native s) { close(s); }
        void nonblocking(Native s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#endif

        // How long a step may take, and whether the game wants to leave.
        struct Limit {
            Clock::time_point end;
            const std::atomic<bool>* stop;       // nullptr while closing the port
            Limit(double seconds, const std::atomic<bool>* s)
                : end(Clock::now() + std::chrono::milliseconds(int(seconds * 1000))), stop(s) {}
            bool over() const { return Clock::now() >= end || (stop && *stop); }
        };

        bool wait(Native s, bool write, const Limit& limit) {
            while (!limit.over()) {
                fd_set set, failed;
                FD_ZERO(&set);
                FD_ZERO(&failed);
                FD_SET(s, &set);
                FD_SET(s, &failed);
                timeval t{0, 50 * 1000};
                const int n = select(int(s) + 1, write ? nullptr : &set, write ? &set : nullptr, &failed, &t);
                if (n < 0 || (n > 0 && !FD_ISSET(s, &set))) return false;
                if (n > 0) return true;
            }
            return false;
        }

        std::string lower(std::string s) {
            for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
            return s;
        }

        // Value of a header line, or "".
        std::string header(const std::string& head, const char* name) {
            const size_t at = lower(head).find(std::string("\r\n") + name + ":");
            if (at == std::string::npos) return {};
            size_t from = head.find(':', at) + 1;
            while (from < head.size() && head[from] == ' ') from++;
            return head.substr(from, head.find("\r\n", from) - from);
        }

        std::string tag(const std::string& xml, const char* name, size_t from = 0) {
            const std::string open = std::string("<") + name + ">";
            const size_t a = xml.find(open, from);
            if (a == std::string::npos) return {};
            const size_t b = xml.find("</", a);
            return b == std::string::npos ? std::string{} : xml.substr(a + open.size(), b - a - open.size());
        }

        struct Url {
            Address address;
            std::string path;
        };

        // Only http://<dotted IPv4>[:port]/path.
        bool parse_url(const std::string& text, Url* out) {
            unsigned a, b, c, d;
            int used = 0;
            if (std::sscanf(text.c_str(), "http://%3u.%3u.%3u.%3u%n", &a, &b, &c, &d, &used) != 4 || a > 255 || b > 255 || c > 255 || d > 255)
                return false;
            out->address = {htonl(a << 24 | b << 16 | c << 8 | d), 80};
            size_t at = size_t(used);
            if (at < text.size() && text[at] == ':') {
                char* end = nullptr;
                const unsigned long port = std::strtoul(text.c_str() + at + 1, &end, 10);
                if (port == 0 || port > 65535) return false;
                out->address.port = uint16_t(port);
                at = size_t(end - text.c_str());
            }
            out->path = at < text.size() ? text.substr(at) : "/";
            // it goes into a request line
            return out->path[0] == '/' && std::none_of(out->path.begin(), out->path.end(), [](unsigned char ch) { return ch <= 32; });
        }

        std::string dechunk(const std::string& in) {
            std::string out;
            size_t at = 0;
            while (at < in.size()) {
                const unsigned long n = std::strtoul(in.c_str() + at, nullptr, 16);
                const size_t data = in.find("\r\n", at);
                if (n == 0 || data == std::string::npos || n > in.size() - data - 2) break;
                out.append(in, data + 2, n);
                at = data + 2 + n + 2;
            }
            return out;
        }

        // One request, one answer. Returns the status code or 0; own = our address on that connection.
        int http(const Url& url, const std::string& request, std::string* body, const Limit& limit, uint32_t* own = nullptr) {
            const Native s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (intptr_t(s) == -1) return 0;
            nonblocking(s);
            sockaddr_in to{};
            to.sin_family = AF_INET;
            to.sin_addr.s_addr = url.address.host;
            to.sin_port = htons(url.address.port);
            std::string reply;
            int status = 0;
            connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
            bool ok = wait(s, true, limit);
            int error = 0;
            Length error_size = sizeof(error);
            getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &error_size);
            ok = ok && error == 0;
            if (ok && own) {
                sockaddr_in mine{};
                Length len = sizeof(mine);
                if (getsockname(s, reinterpret_cast<sockaddr*>(&mine), &len) == 0) *own = mine.sin_addr.s_addr;
            }
            for (size_t sent = 0; ok && sent < request.size();) {
                ok = wait(s, true, limit);
                const int n = ok ? int(send(s, request.data() + sent, int(request.size() - sent), SEND_FLAGS)) : -1;
                if (n <= 0) ok = false;
                else sent += size_t(n);
            }
            while (ok && reply.size() < MAX_REPLY) {
                const size_t head = reply.find("\r\n\r\n");
                if (head != std::string::npos) {
                    const std::string length = header(reply.substr(0, head + 2), "content-length");
                    if (!length.empty() && reply.size() - head - 4 >= std::strtoul(length.c_str(), nullptr, 10)) break;
                    if (length.empty() && reply.ends_with("\r\n0\r\n\r\n")) break;
                }
                if (!wait(s, false, limit)) break;
                char chunk[4096];
                const int n = int(recv(s, chunk, sizeof(chunk), 0));
                if (n <= 0) break;
                reply.append(chunk, size_t(n));
            }
            close_native(s);
            const size_t head = reply.find("\r\n\r\n");
            if (head == std::string::npos || std::sscanf(reply.c_str(), "HTTP/%*d.%*d %d", &status) != 1) return 0;
            *body = reply.substr(head + 4);
            if (lower(header(reply.substr(0, head + 2), "transfer-encoding")) == "chunked") *body = dechunk(*body);
            return status;
        }

        struct Router {
            Url control;
            std::string service;
            uint32_t own = 0;                    // our address as the router sees it
            uint16_t external_port = 0;
        };

        int soap(const Router& r, const char* action, const std::string& arguments, std::string* body, const Limit& limit) {
            const std::string xml = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + std::string(action) + " xmlns:u=\"" + r.service + "\">"
                + arguments + "</u:" + action + "></s:Body></s:Envelope>\r\n";
            const std::string request = "POST " + r.control.path + " HTTP/1.1\r\nHost: " + to_text(r.control.address, 80)
                + "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + r.service + "#" + action
                + "\"\r\nConnection: close\r\nContent-Length: " + std::to_string(xml.size()) + "\r\n\r\n" + xml;
            return http(r.control, request, body, limit);
        }

        // Reads the router's description and finds the service that forwards ports.
        bool describe(const Url& location, Router* r, const std::atomic<bool>* stop) {
            std::string xml;
            const std::string request = "GET " + location.path + " HTTP/1.1\r\nHost: " + to_text(location.address, 80) + "\r\nConnection: close\r\n\r\n";
            if (http(location, request, &xml, Limit(3.0, stop), &r->own) != 200) return false;
            Url base = location, given;
            if (parse_url(tag(xml, "URLBase"), &given) && given.address.host == location.address.host) base = given;
            for (size_t at = xml.find("<service>"); at != std::string::npos; at = xml.find("<service>", at + 1)) {
                const std::string type = tag(xml, "serviceType", at), control = tag(xml, "controlURL", at);
                if (type.find(":WANIPConnection:") == std::string::npos && type.find(":WANPPPConnection:") == std::string::npos) continue;
                if (type.find_first_of("<>\"\r\n") != std::string::npos || control.empty()) continue;
                const std::string full = control.starts_with("http://") ? control
                    : "http://" + to_text(base.address, 80) + (control[0] == '/' ? "" : "/") + control;
                // never talk to anybody but the device that answered
                if (!parse_url(full, &r->control) || r->control.address.host != location.address.host) continue;
                r->service = type;
                return true;
            }
            return false;
        }

        bool forward(const PortMapJob& job, Router* r, const std::atomic<bool>* stop) {
            const uint16_t first = r->external_port ? r->external_port : job.port;
            int lease = LEASE;
            for (int i = 0; i < PORTS_TRIED && first + i <= 65535;) {
                std::string body;
                const std::string arguments = "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(first + i)
                    + "</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>" + std::to_string(job.port)
                    + "</NewInternalPort><NewInternalClient>" + to_text({r->own, 0}, 0)
                    + "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>" + job.label
                    + "</NewPortMappingDescription><NewLeaseDuration>" + std::to_string(lease) + "</NewLeaseDuration>";
                if (soap(*r, "AddPortMapping", arguments, &body, Limit(4.0, stop)) == 200) {
                    r->external_port = uint16_t(first + i);
                    return true;
                }
                const std::string error = tag(body, "errorCode");
                if (error == "725" && lease) lease = 0;       // this router only knows permanent ones
                else if (error == "718") i++;                 // another computer has that port
                else return false;
            }
            return false;
        }

        void unforward(const Router& r) {
            std::string body;
            soap(r, "DeletePortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(r.external_port)
                 + "</NewExternalPort><NewProtocol>UDP</NewProtocol>", &body, Limit(1.0, nullptr));
        }

        uint32_t external_host(const Router& r, const std::atomic<bool>* stop) {
            std::string body;
            Url url;
            if (soap(r, "GetExternalIPAddress", "", &body, Limit(3.0, stop)) != 200) return 0;
            return parse_url("http://" + tag(body, "NewExternalIPAddress") + "/", &url) ? url.address.host : 0;
        }

        void ask(Native s, const Address& to) {
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = to.host;
            addr.sin_port = htons(to.port);
            for (const char* what : {"device:InternetGatewayDevice:1", "device:InternetGatewayDevice:2", "service:WANIPConnection:1"}) {
                const std::string m = std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: urn:schemas-upnp-org:")
                                    + what + "\r\n\r\n";
                sendto(s, m.data(), int(m.size()), 0, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
            }
        }

        // Looks for a router that forwards the port. True when one did; *seen when one at least answered.
        bool find_router(const PortMapJob& job, Router* router, bool* seen) {
            std::vector<Socket> sockets;
            const auto open = [&](uint32_t from) {
                Socket s;
                if (!udp_open(&s, 0)) return;
                if (from) {
                    in_addr a{};
                    a.s_addr = from;
                    setsockopt(Native(s.handle), IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&a), sizeof(a));
                }
                sockets.push_back(s);
            };
            Address to = job.search;
            if (to.host) {
                open(0);
            } else {
                to = {htonl(0xEFFFFFFAu), 1900};     // 239.255.255.250
                for (const Network& n : local_networks()) open(n.host);
            }
            std::vector<std::string> tried;
            bool found = false;
            for (int round = 0; round < 3 && !found && !job.stop; round++) {
                for (const Socket& s : sockets) ask(Native(s.handle), to);
                const Limit limit(1.3, &job.stop);
                while (!found && !limit.over()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    for (Socket& s : sockets) {
                        char buffer[2048];
                        Address from;
                        int n;
                        while (!found && !job.stop && (n = udp_receive(&s, &from, buffer, sizeof(buffer))) >= 0) {
                            const std::string location = header(std::string(buffer, size_t(n)), "location");
                            Url url;
                            if (tried.size() >= 16 || std::find(tried.begin(), tried.end(), location) != tried.end()) continue;
                            tried.push_back(location);
                            if (!parse_url(location, &url) || url.address.host != from.host) continue;
                            Router r;
                            if (!describe(url, &r, &job.stop)) continue;
                            *seen = true;
                            if (forward(job, &r, &job.stop)) { *router = r; found = true; }
                        }
                    }
                }
            }
            for (Socket& s : sockets) udp_close(&s);
            return found;
        }

        void run(PortMapJob* job) {
            const auto report = [job](PortMapState state, Address external = {}) {
                const std::lock_guard<std::mutex> guard(job->lock);
                job->status = {state, external};
            };
            Router router;
            bool seen = false;
            if (!find_router(*job, &router, &seen)) {
                report(seen ? PortMapState::Refused : PortMapState::NoRouter);
                return;
            }
            report(PortMapState::Open, {external_host(router, &job->stop), router.external_port});
            auto renew = Clock::now() + std::chrono::seconds(RENEW);
            while (!job->stop) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                if (Clock::now() < renew) continue;
                renew = Clock::now() + std::chrono::seconds(RENEW);
                if (forward(*job, &router, &job->stop)) report(PortMapState::Open, {external_host(router, &job->stop), router.external_port});
            }
            unforward(router);
        }
    }

    void portmap_start(PortMap* m, uint16_t port, const char* label, const Address* search) {
        portmap_stop(m);
        m->job = std::make_shared<PortMapJob>();
        m->job->port = port;
        m->job->label = label;
        if (search) m->job->search = *search;
        m->job->status.state = PortMapState::Searching;
        m->job->thread = std::thread(run, m->job.get());
    }

    PortMapStatus portmap_status(const PortMap* m) {
        if (!m->job) return {};
        const std::lock_guard<std::mutex> guard(m->job->lock);
        return m->job->status;
    }

    void portmap_stop(PortMap* m) {
        if (!m->job) return;
        m->job->stop = true;
        m->job->thread.join();
        m->job.reset();
    }
}
