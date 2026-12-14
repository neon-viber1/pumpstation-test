#include "http_status.hpp"

#include <charconv>
#include <cmath>

namespace pump {
namespace {

bool isTokenChar(char c) { return c >= 'A' && c <= 'Z'; }

bool validTarget(std::string_view t) {
    if (t.empty() || t[0] != '/') return false;
    for (unsigned char c : t)
        if (c <= 0x20 || c == 0x7f) return false;
    return true;
}

bool parseSince(std::string_view v, std::uint64_t& out) {
    if (v.empty() || v.size() > 20) return false;
    std::uint64_t n = 0;
    for (char c : v) {
        if (c < '0' || c > '9') return false;
        unsigned d = static_cast<unsigned>(c - '0');
        if (n > (UINT64_MAX - d) / 10) return false;
        n = n * 10 + d;
    }
    out = n;
    return true;
}

bool validHeaderBlock(std::string_view headers) {
    // headers: everything after the request line CRLF, up to and including the
    // final CRLF before the blank line (may be empty).
    while (!headers.empty()) {
        auto eol = headers.find("\r\n");
        if (eol == std::string_view::npos) return false;
        std::string_view line = headers.substr(0, eol);
        headers.remove_prefix(eol + 2);
        if (line.empty()) break;
        if (line[0] == ' ' || line[0] == '\t') return false;
        if (line.find(':') == std::string_view::npos || line[0] == ':') return false;
        for (unsigned char c : line)
            if ((c < 0x20 && c != '\t') || c == 0x7f) return false;
    }
    return true;
}

}  // namespace

ParseStatus parseRequest(std::string_view buf, HttpRequest& out) {
    auto lf = buf.find('\n');
    if (lf == std::string_view::npos) {
        return buf.size() > kMaxRequestLine ? ParseStatus::TooLarge : ParseStatus::Incomplete;
    }
    if (lf == 0 || buf[lf - 1] != '\r') return ParseStatus::Malformed;  // bare LF
    std::string_view line = buf.substr(0, lf - 1);
    if (line.size() > kMaxRequestLine) return ParseStatus::TooLarge;

    // METHOD SP TARGET SP VERSION, exactly single spaces.
    auto sp1 = line.find(' ');
    if (sp1 == std::string_view::npos || sp1 == 0) return ParseStatus::Malformed;
    auto sp2 = line.find(' ', sp1 + 1);
    if (sp2 == std::string_view::npos || sp2 == sp1 + 1) return ParseStatus::Malformed;
    std::string_view method = line.substr(0, sp1);
    std::string_view target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    std::string_view version = line.substr(sp2 + 1);
    for (char c : method)
        if (!isTokenChar(c)) return ParseStatus::Malformed;
    if (!validTarget(target)) return ParseStatus::Malformed;
    if (version != "HTTP/1.1" && version != "HTTP/1.0") return ParseStatus::Malformed;

    std::string_view path = target;
    std::string_view query;
    bool has_query = false;
    if (auto q = target.find('?'); q != std::string_view::npos) {
        path = target.substr(0, q);
        query = target.substr(q + 1);
        has_query = true;
    }
    std::optional<std::uint64_t> since;
    if (path == "/events" && has_query) {
        if (query.substr(0, 6) != "since=") return ParseStatus::Malformed;
        std::uint64_t n = 0;
        if (!parseSince(query.substr(6), n)) return ParseStatus::Malformed;
        since = n;
    }

    // Header block framing.
    auto end = buf.find("\r\n\r\n");
    if (end == std::string_view::npos) {
        return buf.size() > kMaxHeaderBytes ? ParseStatus::HeadersTooLarge
                                            : ParseStatus::Incomplete;
    }
    if (end + 4 > kMaxHeaderBytes) return ParseStatus::HeadersTooLarge;
    std::string_view headers = buf.substr(lf + 1, end + 2 - (lf + 1));
    if (end < lf) headers = {};  // no headers: request line CRLF is followed by CRLF
    if (!validHeaderBlock(headers)) return ParseStatus::Malformed;

    out.method = std::string(method);
    out.target = std::string(target);
    out.path = std::string(path);
    out.since = since;
    return ParseStatus::Ok;
}

std::function<std::vector<EventRecord>(std::uint64_t, std::size_t)> eventLogReader(
    std::filesystem::path path) {
    return [path = std::move(path)](std::uint64_t since, std::size_t limit) {
        std::vector<EventRecord> out;
        if (!std::filesystem::exists(path)) return out;
        for (auto& r : EventLog::read(path).records) {
            if (r.sequence <= since) continue;
            if (out.size() >= limit) break;
            out.push_back(std::move(r));
        }
        return out;
    };
}

std::string jsonEscape(std::string_view s) {
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 8);
    std::size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            ++i;
            switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20 || c == 0x7f) {
                        out += "\\u00";
                        out += hex[c >> 4];
                        out += hex[c & 0xf];
                    } else {
                        out += static_cast<char>(c);
                    }
            }
            continue;
        }
        // Multi-byte UTF-8: validate strictly (no overlong, surrogates, > U+10FFFF).
        std::size_t len = 0;
        std::uint32_t cp = 0, min = 0;
        if (c >= 0xC2 && c <= 0xDF) { len = 2; cp = c & 0x1f; min = 0x80; }
        else if (c >= 0xE0 && c <= 0xEF) { len = 3; cp = c & 0x0f; min = 0x800; }
        else if (c >= 0xF0 && c <= 0xF4) { len = 4; cp = c & 0x07; min = 0x10000; }
        bool ok = len != 0 && i + len <= s.size();
        for (std::size_t k = 1; ok && k < len; ++k) {
            unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) ok = false;
            else cp = (cp << 6) | (cc & 0x3f);
        }
        if (ok && (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))) ok = false;
        if (ok) {
            out.append(s.substr(i, len));
            i += len;
        } else {
            out += "\\ufffd";
            ++i;
        }
    }
    return out;
}

std::string jsonNumber(double v) {
    if (!std::isfinite(v)) return "null";
    char buf[64];
    auto r = std::to_chars(buf, buf + sizeof buf, v);
    if (r.ec != std::errc()) return "null";
    return std::string(buf, r.ptr);
}

static std::string q(std::string_view s) { return "\"" + jsonEscape(s) + "\""; }

std::string stationsJson(const std::vector<StationSnapshot>& stations) {
    std::string out = "{\"stations\":[";
    bool first = true;
    for (const auto& s : stations) {
        if (!first) out += ',';
        first = false;
        out += "{\"station\":" + q(s.station);
        out += ",\"timestamp_ms\":" + std::to_string(s.timestamp_ms);
        out += ",\"pressure_kpa\":" + jsonNumber(s.pressure_kpa);
        out += ",\"level_mm\":" + jsonNumber(s.level_mm);
        out += ",\"alarm_mask\":" + std::to_string(s.alarm_mask);
        out += ",\"alarms\":[";
        for (std::size_t i = 0; i < s.alarms.size(); ++i) {
            if (i) out += ',';
            out += q(s.alarms[i]);
        }
        out += "]}";
    }
    out += "]}";
    return out;
}

std::string eventsJson(const std::vector<EventRecord>& events) {
    std::string out = "{\"events\":[";
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        if (i) out += ',';
        out += "{\"seq\":" + std::to_string(e.sequence);
        out += ",\"timestamp_ms\":" + std::to_string(e.timestamp_ms);
        out += ",\"station\":" + q(e.station_id);
        out += ",\"type\":" + q(e.type);
        out += ",\"message\":" + q(e.message) + "}";
    }
    out += "]}";
    return out;
}

static HttpResponse make(int status, const char* reason, std::string body) {
    HttpResponse r;
    r.status = status;
    r.reason = reason;
    r.body = std::move(body);
    return r;
}

static std::string errBody(const char* msg) { return std::string("{\"error\":") + q(msg) + "}"; }

HttpResponse errorResponse(ParseStatus status) {
    switch (status) {
        case ParseStatus::TooLarge:
            return make(414, "URI Too Long", errBody("request line too long"));
        case ParseStatus::HeadersTooLarge:
            return make(431, "Request Header Fields Too Large", errBody("headers too large"));
        default:
            return make(400, "Bad Request", errBody("bad request"));
    }
}

HttpResponse handleRequest(const HttpRequest& req, const StatusSource& source) {
    const std::string& p = req.path;
    if (p != "/health" && p != "/stations" && p != "/events")
        return make(404, "Not Found", errBody("not found"));
    if (req.method != "GET") {
        auto r = make(405, "Method Not Allowed", errBody("method not allowed"));
        r.headers.emplace_back("Allow", "GET");
        return r;
    }
    if (p == "/health") return make(200, "OK", "{\"status\":\"ok\"}");
    // The sources do I/O (e.g. reading the event log) and may throw; a failing
    // source must only fail this request, never the server loop.
    try {
        if (p == "/stations") {
            return make(200, "OK",
                        stationsJson(source.latestStations ? source.latestStations()
                                                           : std::vector<StationSnapshot>{}));
        }
        std::vector<EventRecord> ev;
        if (source.eventsSince)
            ev = source.eventsSince(req.since.value_or(0), kMaxEventsPerResponse);
        if (ev.size() > kMaxEventsPerResponse) ev.resize(kMaxEventsPerResponse);
        return make(200, "OK", eventsJson(ev));
    } catch (...) {
        return make(500, "Internal Server Error", errBody("internal error"));
    }
}

std::string renderResponse(const HttpResponse& r) {
    std::string out = "HTTP/1.1 " + std::to_string(r.status) + " " + r.reason + "\r\n";
    out += "Content-Type: application/json\r\n";
    out += "Content-Length: " + std::to_string(r.body.size()) + "\r\n";
    out += "Connection: close\r\n";
    for (const auto& [k, v] : r.headers) out += k + ": " + v + "\r\n";
    out += "\r\n";
    out += r.body;
    return out;
}

}  // namespace pump
