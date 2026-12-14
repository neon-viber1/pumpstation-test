#include "event_log.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace pump {
namespace {

constexpr std::array<std::uint32_t, 256> make_table() {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1U) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
        t[i] = c;
    }
    return t;
}
constexpr auto kTable = make_table();

void escape_into(std::string& out, std::string_view s) {
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out += c;
        }
    }
}

std::optional<std::string> unescape(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\') { out += s[i]; continue; }
        if (++i >= s.size()) return std::nullopt;
        switch (s[i]) {
            case '\\': out += '\\'; break;
            case 't': out += '\t'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            default: return std::nullopt;
        }
    }
    return out;
}

std::string hex8(std::uint32_t v) {
    static const char* d = "0123456789abcdef";
    std::string s(8, '0');
    for (int i = 7; i >= 0; --i) { s[static_cast<std::size_t>(i)] = d[v & 0xFU]; v >>= 4; }
    return s;
}

template <typename T>
bool parse_int(std::string_view s, T& out) {
    if (s.empty()) return false;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

std::string format_line(std::uint64_t seq, std::int64_t ts, std::string_view station,
                        std::string_view type, std::string_view message) {
    std::string payload = std::to_string(seq);
    payload += '\t';
    payload += std::to_string(ts);
    payload += '\t';
    escape_into(payload, station);
    payload += '\t';
    escape_into(payload, type);
    payload += '\t';
    escape_into(payload, message);
    std::string line = payload;
    line += '\t';
    line += hex8(crc32(payload));
    line += '\n';
    return line;
}

// Returns nullopt unless the line is a fully valid record.
std::optional<EventRecord> parse_line(std::string_view line) {
    std::array<std::string_view, 6> f;
    std::size_t n = 0, start = 0;
    for (std::size_t i = 0; i <= line.size(); ++i) {
        if (i == line.size() || line[i] == '\t') {
            if (n >= f.size()) return std::nullopt;
            f[n++] = line.substr(start, i - start);
            start = i + 1;
        }
    }
    if (n != 6 || f[5].size() != 8) return std::nullopt;
    std::uint32_t crc = 0;
    {
        auto [p, ec] = std::from_chars(f[5].data(), f[5].data() + 8, crc, 16);
        if (ec != std::errc{} || p != f[5].data() + 8) return std::nullopt;
        for (char c : f[5])
            if (c >= 'A' && c <= 'F') return std::nullopt;  // canonical lowercase only
    }
    if (crc != crc32(line.substr(0, line.size() - 9))) return std::nullopt;
    EventRecord r;
    if (!parse_int(f[0], r.sequence) || !parse_int(f[1], r.timestamp_ms)) return std::nullopt;
    auto st = unescape(f[2]), ty = unescape(f[3]), msg = unescape(f[4]);
    if (!st || !ty || !msg) return std::nullopt;
    r.station_id = std::move(*st);
    r.type = std::move(*ty);
    r.message = std::move(*msg);
    return r;
}

struct Scan {
    ReadResult result;
    bool tail_only = true;  // bad region contains no further complete line
};

Scan scan_file(const std::filesystem::path& path) {
    Scan s;
    std::ifstream in(path, std::ios::binary);
    if (!in) return s;
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::size_t pos = 0;
    std::uint64_t expected = 1;
    while (pos < data.size()) {
        std::size_t nl = data.find('\n', pos);
        if (nl == std::string::npos) {
            s.result.clean_end = false;
            s.result.stop_reason = "truncated final line";
            return s;
        }
        auto rec = parse_line(std::string_view(data).substr(pos, nl - pos));
        if (!rec || rec->sequence != expected) {
            s.result.clean_end = false;
            s.result.stop_reason = rec ? "unexpected sequence number" : "corrupt line";
            s.tail_only = nl + 1 == data.size();
            return s;
        }
        s.result.records.push_back(std::move(*rec));
        ++expected;
        pos = nl + 1;
        s.result.valid_bytes = pos;
    }
    return s;
}

// Internal recovery only: drops an invalid tail so new records start on a clean line.
void discard_tail(const std::filesystem::path& path, std::uint64_t valid_bytes) {
    std::filesystem::resize_file(path, valid_bytes);
}

}  // namespace

std::uint32_t crc32(std::string_view data) noexcept {
    std::uint32_t c = 0xFFFFFFFFU;
    for (const char ch : data) {
        const auto b = static_cast<std::uint8_t>(ch);
        c = kTable[(c ^ b) & 0xFFU] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFU;
}

ReadResult EventLog::read(const std::filesystem::path& path) {
    return scan_file(path).result;
}

EventLog EventLog::open(const std::filesystem::path& path, EventLogOptions options) {
    Scan s = scan_file(path);
    if (!s.result.clean_end) {
        if (!s.tail_only)
            throw std::runtime_error("event log corrupt before end of file: " + path.string() +
                                     " (" + s.result.stop_reason + ")");
        discard_tail(path, s.result.valid_bytes);
    }
    int fd = ::open(path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) throw std::system_error(errno, std::generic_category(), "open " + path.string());
    return EventLog(path, options, fd, s.result.records.size() + 1);
}

EventLog::EventLog(std::filesystem::path path, EventLogOptions options, int fd,
                   std::uint64_t next_seq) noexcept
    : path_(std::move(path)), options_(options), fd_(fd), next_seq_(next_seq) {}

EventLog::EventLog(EventLog&& o) noexcept
    : path_(std::move(o.path_)), options_(o.options_), fd_(std::exchange(o.fd_, -1)),
      next_seq_(o.next_seq_) {}

EventLog& EventLog::operator=(EventLog&& o) noexcept {
    if (this != &o) {
        if (fd_ >= 0) ::close(fd_);
        path_ = std::move(o.path_);
        options_ = o.options_;
        fd_ = std::exchange(o.fd_, -1);
        next_seq_ = o.next_seq_;
    }
    return *this;
}

EventLog::~EventLog() {
    if (fd_ >= 0) ::close(fd_);
}

std::uint64_t EventLog::append(std::string_view station_id, std::string_view type,
                               std::string_view message) {
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();
    return append(static_cast<std::int64_t>(now), station_id, type, message);
}

std::uint64_t EventLog::append(std::int64_t timestamp_ms, std::string_view station_id,
                               std::string_view type, std::string_view message) {
    if (fd_ < 0) throw std::logic_error("EventLog has no open file (moved-from or failed)");
    const std::string line = format_line(next_seq_, timestamp_ms, station_id, type, message);
    // Remember where this record starts so a partial write can be rolled back.
    struct stat st {};
    if (::fstat(fd_, &st) != 0)
        throw std::system_error(errno, std::generic_category(), "stat event log");
    const off_t start = st.st_size;
    std::size_t off = 0;
    while (off < line.size()) {
        ssize_t w = ::write(fd_, line.data() + off, line.size() - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            const int err = errno;
            // Remove the partial line so the next append cannot land after torn bytes.
            // If that is impossible, close the handle rather than risk mid-file corruption.
            if (off > 0 && ::ftruncate(fd_, start) != 0) {
                ::close(fd_);
                fd_ = -1;
            }
            throw std::system_error(err, std::generic_category(), "write event log");
        }
        off += static_cast<std::size_t>(w);
    }
    // The record is in the file now, so its sequence number is consumed even if
    // the fsync below fails; a retry must not reuse it.
    const std::uint64_t seq = next_seq_++;
    if (options_.fsync_on_append && ::fsync(fd_) != 0)
        throw std::system_error(errno, std::generic_category(), "fsync event log");
    return seq;
}

}  // namespace pump
