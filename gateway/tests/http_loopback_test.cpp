// Loopback test: serves on an ephemeral port (port 0), so parallel ctest runs
// never collide. Exits 77 (CTest SKIP_RETURN_CODE) when sockets are unavailable.
#include "http_server.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;
using namespace pump;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond "\n"; \
            ++failures;                                                                \
        }                                                                              \
    } while (0)

// Sends `request`, reads until the server closes. Returns false if connect fails.
static bool exchange(std::uint16_t port, const std::string& request, std::string& response,
                     bool& closed_by_server) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
        ::close(fd);
        return false;
    }
    size_t off = 0;
    while (off < request.size()) {
        ssize_t n = ::send(fd, request.data() + off, request.size() - off, MSG_NOSIGNAL);
        if (n <= 0) break;
        off += static_cast<size_t>(n);
    }
    response.clear();
    closed_by_server = false;
    for (int i = 0; i < 100; ++i) {
        pollfd p{fd, POLLIN, 0};
        int rc = ::poll(&p, 1, 100);
        if (rc <= 0) continue;
        char buf[4096];
        ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n > 0) response.append(buf, static_cast<size_t>(n));
        else if (n == 0) { closed_by_server = true; break; }
        else if (errno != EINTR && errno != EAGAIN) break;
    }
    ::close(fd);
    return true;
}

int main() {
    char tmpl[] = "/tmp/http_loopback_testXXXXXX";
    char* dir = mkdtemp(tmpl);
    if (!dir) { std::cerr << "mkdtemp failed\n"; return 1; }
    fs::path logpath = fs::path(dir) / "events.log";
    {
        auto el = EventLog::open(logpath);
        el.append(1, "s1", "rule", "one");
        el.append(2, "s1", "rule", "two \"quoted\"");
        el.append(3, "s2", "rule", "three");
    }
    StatusSource src;
    src.latestStations = [] { return std::vector<StationSnapshot>{}; };
    src.eventsSince = eventLogReader(logpath);

    HttpServer server(src, 0);
    if (!server.listen()) {
        std::cout << "skipping: " << server.error() << "\n";
        fs::remove_all(dir);
        return 77;
    }
    CHECK(server.port() != 0);

    std::thread loop([&] { server.run(); });
    int rc = 0;
    std::string resp;
    bool closed = false;
    if (!exchange(server.port(), "GET /health HTTP/1.1\r\nHost: x\r\n\r\n", resp, closed)) {
        std::cout << "skipping: cannot connect on loopback\n";
        rc = 77;
    } else {
        CHECK(resp.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
        CHECK(resp.size() >= 15 && resp.compare(resp.size() - 15, 15, "{\"status\":\"ok\"}") == 0);
        CHECK(closed);

        exchange(server.port(), "GET /events?since=1 HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
        CHECK(resp.find("\"seq\":1,") == std::string::npos);
        CHECK(resp.find("\"seq\":2,") != std::string::npos);
        CHECK(resp.find("two \\\"quoted\\\"") != std::string::npos);
        CHECK(resp.find("\"seq\":3,") != std::string::npos);
        CHECK(closed);

        exchange(server.port(), "GET /stations HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.find("{\"stations\":[]}") != std::string::npos);

        exchange(server.port(), "GET /nope HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 404", 0) == 0);

        exchange(server.port(), "POST /health HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 405", 0) == 0);
        CHECK(resp.find("Allow: GET") != std::string::npos);

        exchange(server.port(), "garbage\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 400", 0) == 0);
        CHECK(closed);

        exchange(server.port(), "GET /" + std::string(3000, 'a') + " HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 414", 0) == 0);

        exchange(server.port(), "GET /health HTTP/1.1\r\n\r\n", resp, closed);
        CHECK(resp.rfind("HTTP/1.1 200", 0) == 0);
    }
    server.stop();
    loop.join();

    // A throwing source must produce a 500 and leave the server running.
    if (rc == 0) {
        StatusSource bad = src;
        bad.eventsSince = [](std::uint64_t, std::size_t) -> std::vector<EventRecord> {
            throw std::runtime_error("boom");
        };
        bad.latestStations = []() -> std::vector<StationSnapshot> { throw 42; };
        HttpServer s2(bad, 0);
        if (s2.listen()) {
            std::thread loop2([&] { s2.run(); });
            exchange(s2.port(), "GET /events HTTP/1.1\r\n\r\n", resp, closed);
            CHECK(resp.rfind("HTTP/1.1 500", 0) == 0);
            CHECK(resp.find("boom") == std::string::npos);
            CHECK(closed);
            exchange(s2.port(), "GET /stations HTTP/1.1\r\n\r\n", resp, closed);
            CHECK(resp.rfind("HTTP/1.1 500", 0) == 0);
            exchange(s2.port(), "GET /health HTTP/1.1\r\n\r\n", resp, closed);
            CHECK(resp.rfind("HTTP/1.1 200", 0) == 0);
            s2.stop();
            loop2.join();
        }
    }
    // stop() issued before run() starts must not be lost (run() would hang, join() with it).
    if (rc == 0) {
        HttpServer s3(src, 0);
        if (s3.listen()) {
            s3.stop();
            std::thread loop3([&] { s3.run(); });
            loop3.join();
        }
    }
    fs::remove_all(dir);
    if (rc == 0 && failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return rc;
}
