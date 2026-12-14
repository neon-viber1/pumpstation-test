// End-to-end HTTP views of the scenario's event log.
//   e2e_http_test handler   in-process handleRequest (no sockets, never skips)
//   e2e_http_test loopback  pump::HttpServer on an ephemeral 127.0.0.1 port; exits
//                           77 (CTest SKIP_RETURN_CODE) only when sockets are
//                           unavailable.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "demo_pipeline.hpp"
#include "http_server.hpp"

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

static bool exchange(std::uint16_t port, const std::string& request, std::string& response) {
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
    std::size_t off = 0;
    while (off < request.size()) {
        ssize_t n = ::send(fd, request.data() + off, request.size() - off, MSG_NOSIGNAL);
        if (n <= 0) break;
        off += static_cast<std::size_t>(n);
    }
    response.clear();
    for (int i = 0; i < 100; ++i) {
        pollfd p{fd, POLLIN, 0};
        if (::poll(&p, 1, 100) <= 0) continue;
        char buf[4096];
        ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n > 0) response.append(buf, static_cast<std::size_t>(n));
        else if (n == 0) break;
        else if (errno != EINTR && errno != EAGAIN) break;
    }
    ::close(fd);
    return true;
}

static void runHandler(const std::vector<EventRecord>& ev, const StatusSource& src) {
    // --- HTTP /events (socket-free handler) ----------------------------------
    auto get = [&](const std::string& target) {
        HttpRequest req;
        const std::string raw = "GET " + target + " HTTP/1.1\r\nHost: x\r\n\r\n";
        CHECK(parseRequest(raw, req) == ParseStatus::Ok);
        return handleRequest(req, src);
    };
    {
        auto resp = get("/events?since=0");
        CHECK(resp.status == 200);
        CHECK(resp.body == eventsJson(ev));
        for (const auto& e : ev) {
            CHECK(resp.body.find("\"seq\":" + std::to_string(e.sequence) + ",") != std::string::npos);
            CHECK(resp.body.find("\"type\":\"" + e.type + "\"") != std::string::npos);
        }
        CHECK(resp.body.find("forecast_overflow") != std::string::npos);
        CHECK(resp.body.find("comms_lost") != std::string::npos);
    }
    {
        auto resp = get("/events?since=1");
        CHECK(resp.status == 200);
        CHECK(resp.body.find("\"seq\":1,") == std::string::npos);
        CHECK(resp.body.find("\"seq\":2,") != std::string::npos);
        CHECK(resp.body == eventsJson(std::vector<EventRecord>(ev.begin() + 1, ev.end())));
    }
    {
        auto resp = get("/events?since=" + std::to_string(ev.size()));
        CHECK(resp.status == 200);
        CHECK(resp.body == eventsJson({}));
    }

}

int main(int argc, char** argv) {
    const std::string mode = argc == 2 ? argv[1] : "";
    if (mode != "handler" && mode != "loopback") {
        std::cerr << "usage: e2e_http_test handler|loopback\n";
        return 2;
    }
    char tmpl[] = "/tmp/e2e_httpXXXXXX";
    char* dir = mkdtemp(tmpl);
    if (!dir) { std::cerr << "mkdtemp failed\n"; return 1; }
    const fs::path path = fs::path(dir) / "events.log";
    {
        auto log = EventLog::open(path);
        runDemoPipeline(log);
    }
    const auto ev = EventLog::read(path).records;
    CHECK(ev.size() == 3);

    StatusSource src;
    src.latestStations = [] { return std::vector<StationSnapshot>{}; };
    src.eventsSince = eventLogReader(path);

    if (mode == "handler") {
        runHandler(ev, src);
        fs::remove_all(dir);
        if (failures) {
            std::cerr << failures << " check(s) failed\n";
            return 1;
        }
        return 0;
    }

    HttpServer server(src, 0);
    if (!server.listen()) {
        std::cout << "skipping: " << server.error() << "\n";
        fs::remove_all(dir);
        return 77;
    }
    std::thread loop([&] { server.run(); });
    int rc = 0;
    std::string resp;
    if (!exchange(server.port(), "GET /events?since=0 HTTP/1.1\r\nHost: x\r\n\r\n", resp)) {
        std::cout << "skipping: cannot connect on loopback\n";
        rc = 77;
    } else {
        CHECK(resp.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
        const std::string body = eventsJson(ev);
        CHECK(resp.size() >= body.size() &&
              resp.compare(resp.size() - body.size(), body.size(), body) == 0);
        CHECK(resp.find("forecast_overflow") != std::string::npos);
        CHECK(resp.find("comms_lost") != std::string::npos);

        exchange(server.port(), "GET /events?since=3 HTTP/1.1\r\n\r\n", resp);
        CHECK(resp.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
        CHECK(resp.find("\"seq\"") == std::string::npos);
    }
    server.stop();
    loop.join();
    fs::remove_all(dir);
    if (rc == 0 && failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return rc;
}
