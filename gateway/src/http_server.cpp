#include "http_server.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

namespace pump {
namespace {

bool setNonBlocking(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    return fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0 &&
           fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}

}  // namespace

HttpServer::HttpServer(StatusSource source, std::uint16_t port, std::string bind_addr)
    : source_(std::move(source)), port_(port), bind_addr_(std::move(bind_addr)) {}

HttpServer::~HttpServer() {
    for (auto& c : clients_) ::close(c.fd);
    if (listen_fd_ >= 0) ::close(listen_fd_);
}

bool HttpServer::listen() {
    auto fail = [&](const char* what) {
        errno_ = errno;
        error_ = std::string(what) + ": " + std::strerror(errno_);
        if (listen_fd_ >= 0) ::close(listen_fd_);
        listen_fd_ = -1;
        return false;
    };
    stop_.store(false);  // cleared here, not in run(), so an early stop() is not lost
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) return fail("socket");
    int one = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_);
    if (inet_pton(AF_INET, bind_addr_.c_str(), &addr.sin_addr) != 1) {
        errno = EINVAL;
        return fail("bind address");
    }
    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) return fail("bind");
    if (::listen(listen_fd_, 16) != 0) return fail("listen");
    if (!setNonBlocking(listen_fd_)) return fail("fcntl");
    socklen_t len = sizeof addr;
    if (::getsockname(listen_fd_, reinterpret_cast<sockaddr*>(&addr), &len) != 0)
        return fail("getsockname");
    port_ = ntohs(addr.sin_port);
    return true;
}

void HttpServer::closeClient(std::size_t i) {
    ::close(clients_[i].fd);
    clients_.erase(clients_.begin() + static_cast<std::ptrdiff_t>(i));
}

void HttpServer::respond(Client& c, const HttpResponse& r) {
    c.out = renderResponse(r);
    c.sent = 0;
    c.responding = true;
    c.in.clear();
}

void HttpServer::onReadable(Client& c) {
    char buf[2048];
    for (;;) {
        ssize_t n = ::recv(c.fd, buf, sizeof buf, 0);
        if (n > 0) {
            c.last = std::chrono::steady_clock::now();
            if (c.responding) continue;  // discard anything after the request
            c.in.append(buf, static_cast<std::size_t>(n));
            HttpRequest req;
            ParseStatus st = parseRequest(c.in, req);
            if (st == ParseStatus::Ok) {
                HttpResponse resp;
                try {
                    resp = handleRequest(req, source_);
                } catch (...) {  // e.g. bad_alloc: fail this request only
                    resp.status = 500;
                    resp.reason = "Internal Server Error";
                    resp.body = "{\"error\":\"internal error\"}";
                }
                respond(c, resp);
            }
            else if (st != ParseStatus::Incomplete) respond(c, errorResponse(st));
            if (c.in.size() > kMaxHeaderBytes + sizeof buf) c.in.clear();  // defensive
            continue;
        }
        if (n == 0) {  // peer closed
            if (!c.responding) { c.responding = true; c.out.clear(); c.sent = 0; }
            return;
        }
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            c.responding = true; c.out.clear(); c.sent = 0;
        }
        return;
    }
}

bool HttpServer::onWritable(Client& c) {
    while (c.sent < c.out.size()) {
        ssize_t n = ::send(c.fd, c.out.data() + c.sent, c.out.size() - c.sent, MSG_NOSIGNAL);
        if (n > 0) {
            c.sent += static_cast<std::size_t>(n);
            c.last = std::chrono::steady_clock::now();
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return true;
        } else {
            return false;
        }
    }
    return false;  // fully sent: close
}

void HttpServer::runOnce(int timeout_ms) {
    if (listen_fd_ < 0) return;
    std::vector<pollfd> fds;
    fds.push_back({listen_fd_, POLLIN, 0});
    for (auto& c : clients_) {
        short ev = c.responding ? (c.out.empty() ? 0 : POLLOUT) : POLLIN;
        fds.push_back({c.fd, ev, 0});
    }
    int rc = ::poll(fds.data(), fds.size(), timeout_ms);
    if (rc < 0 && errno != EINTR) return;

    // Accept (new clients are appended after the polled ones).
    if (rc > 0 && (fds[0].revents & POLLIN)) {
        for (;;) {
            int fd = ::accept(listen_fd_, nullptr, nullptr);
            if (fd < 0) break;
            if (clients_.size() >= kMaxClients || !setNonBlocking(fd)) {
                ::close(fd);
                continue;
            }
            Client c;
            c.fd = fd;
            c.last = std::chrono::steady_clock::now();
            clients_.push_back(std::move(c));
        }
    }

    auto now = std::chrono::steady_clock::now();
    // Iterate backwards so erasing keeps lower indexes valid.
    for (std::size_t k = fds.size() - 1; k >= 1; --k) {
        std::size_t i = k - 1;
        if (i >= clients_.size()) continue;
        Client& c = clients_[i];
        short re = fds[k].revents;
        bool close_it = false;
        if (re & (POLLERR | POLLNVAL)) close_it = true;
        if (!close_it && !c.responding && (re & (POLLIN | POLLHUP))) onReadable(c);
        if (!close_it && c.responding && (c.out.empty() || !onWritable(c))) close_it = true;
        if (!close_it && now - c.last > std::chrono::milliseconds(kClientIdleTimeoutMs))
            close_it = true;
        if (close_it) closeClient(i);
    }
}

void HttpServer::run() {
    while (!stop_.load()) runOnce(200);
}

}  // namespace pump
