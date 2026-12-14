#ifndef PUMP_HTTP_STATUS_HPP
#define PUMP_HTTP_STATUS_HPP

// Socket-free part of the read-only HTTP status interface: request parsing,
// routing, JSON rendering and response rendering. All functions are pure (apart
// from the StatusSource callbacks) so they can be tested without a network.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "event_log.hpp"

namespace pump {

inline constexpr std::size_t kMaxRequestLine = 2048;   // bytes, excluding CRLF
inline constexpr std::size_t kMaxHeaderBytes = 8192;   // request line + headers + CRLFCRLF
inline constexpr std::size_t kMaxEventsPerResponse = 1000;

struct HttpRequest {
    std::string method;
    std::string target;
    std::string path;                    // target without the query
    std::optional<std::uint64_t> since;  // /events?since=N (absent => nullopt)
};

enum class ParseStatus {
    Ok,
    Incomplete,        // need more bytes
    Malformed,         // 400
    TooLarge,          // request line too long (414)
    HeadersTooLarge    // header block too large (431)
};

// Parses the request line and checks the header block framing. Never reads
// beyond `buf`. On Ok, `out` is filled; request bodies are not read.
ParseStatus parseRequest(std::string_view buf, HttpRequest& out);

struct HttpResponse {
    int status = 200;
    std::string reason = "OK";
    std::vector<std::pair<std::string, std::string>> headers;  // extra headers
    std::string body;
};

struct StationSnapshot {
    std::string station;
    std::int64_t timestamp_ms = 0;
    double pressure_kpa = 0;
    double level_mm = 0;
    std::uint32_t alarm_mask = 0;
    std::vector<std::string> alarms;  // active alarm names
};

struct StatusSource {
    std::function<std::vector<StationSnapshot>()> latestStations;
    // Events with sequence > since, in order, at most `limit` of them.
    std::function<std::vector<EventRecord>(std::uint64_t since, std::size_t limit)> eventsSince;
};

// Source for /events backed by an EventLog file (read-only; re-read per call).
std::function<std::vector<EventRecord>(std::uint64_t, std::size_t)> eventLogReader(
    std::filesystem::path path);

// Escapes `s` as the contents of a JSON string (no surrounding quotes).
// Invalid UTF-8 bytes become U+FFFD.
std::string jsonEscape(std::string_view s);
// Finite doubles in shortest form, non-finite as null.
std::string jsonNumber(double v);

std::string stationsJson(const std::vector<StationSnapshot>& stations);
std::string eventsJson(const std::vector<EventRecord>& events);

HttpResponse errorResponse(ParseStatus status);  // for non-Ok, non-Incomplete
HttpResponse handleRequest(const HttpRequest& req, const StatusSource& source);
std::string renderResponse(const HttpResponse& resp);

}  // namespace pump

#endif
