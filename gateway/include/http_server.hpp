#ifndef PUMP_HTTP_SERVER_HPP
#define PUMP_HTTP_SERVER_HPP

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "http_status.hpp"

namespace pump {

inline constexpr std::size_t kMaxClients = 64;
inline constexpr int kClientIdleTimeoutMs = 5000;

// Single-threaded poll() loop serving the read-only status interface. All
// request/response logic lives in http_status.hpp; this class only moves bytes.
class HttpServer {
public:
    HttpServer(StatusSource source, std::uint16_t port = 0,
               std::string bind_addr = "127.0.0.1");
    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;
    ~HttpServer();

    // Creates, binds and listens. Returns false (see error()) on failure, e.g.
    // when sockets are unavailable. Port 0 picks an ephemeral port.
    bool listen();
    std::uint16_t port() const noexcept { return port_; }
    const std::string& error() const noexcept { return error_; }
    int lastErrno() const noexcept { return errno_; }

    // One poll iteration (accept, read, write, expire idle clients).
    void runOnce(int timeout_ms);
    // Loops runOnce until stop() is called (safe from another thread/handler).
    void run();
    void stop() noexcept { stop_.store(true); }

private:
    struct Client {
        int fd = -1;
        std::string in;
        std::string out;
        std::size_t sent = 0;
        bool responding = false;
        std::chrono::steady_clock::time_point last;
    };
    void closeClient(std::size_t i);
    void onReadable(Client& c);
    bool onWritable(Client& c);  // false when the client should be closed
    void respond(Client& c, const HttpResponse& r);

    StatusSource source_;
    std::uint16_t port_;
    std::string bind_addr_;
    int listen_fd_ = -1;
    std::string error_;
    int errno_ = 0;
    std::atomic<bool> stop_{false};
    std::vector<Client> clients_;
};

}  // namespace pump

#endif
