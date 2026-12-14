#include "http_status.hpp"

#include <unistd.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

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

static ParseStatus parse(const std::string& s, HttpRequest* out = nullptr) {
    HttpRequest r;
    auto st = parseRequest(s, r);
    if (out) *out = r;
    return st;
}
static std::string req(const std::string& line) { return line + "\r\n\r\n"; }

static StatusSource memorySource(std::size_t n) {
    StatusSource s;
    s.latestStations = [] {
        StationSnapshot a;
        a.station = "st\"1";
        a.timestamp_ms = 5;
        a.pressure_kpa = std::nan("");
        a.level_mm = 12.5;
        a.alarm_mask = 3;
        a.alarms = {"high", "low\n"};
        return std::vector<StationSnapshot>{a};
    };
    s.eventsSince = [n](std::uint64_t since, std::size_t limit) {
        std::vector<EventRecord> v;
        for (std::uint64_t i = 1; i <= n; ++i) {
            if (i <= since) continue;
            if (v.size() >= limit) break;
            EventRecord e;
            e.sequence = i;
            e.station_id = "s";
            e.type = "t";
            e.message = "m";
            v.push_back(e);
        }
        return v;
    };
    return s;
}

static HttpResponse route(const std::string& line, const StatusSource& s) {
    HttpRequest r;
    auto st = parse(req(line), &r);
    if (st != ParseStatus::Ok) return errorResponse(st);
    return handleRequest(r, s);
}

int main() {
    HttpRequest r;
    CHECK(parse(req("GET /health HTTP/1.1"), &r) == ParseStatus::Ok);
    CHECK(r.method == "GET" && r.path == "/health" && !r.since);
    CHECK(parse(req("GET /health HTTP/1.0")) == ParseStatus::Ok);
    CHECK(parse("GET /health HTTP/1.1\r\nHost: x\r\nAccept: */*\r\n\r\n") == ParseStatus::Ok);
    CHECK(parse(req("GET /events?since=5 HTTP/1.1"), &r) == ParseStatus::Ok && r.since == 5u);
    CHECK(parse(req("GET /events HTTP/1.1"), &r) == ParseStatus::Ok && !r.since);
    CHECK(parse(req("GET /events?since=0 HTTP/1.1"), &r) == ParseStatus::Ok && r.since == 0u);
    CHECK(parse(req("GET /events?since=18446744073709551615 HTTP/1.1"), &r) == ParseStatus::Ok &&
          r.since == 18446744073709551615ull);
    CHECK(parse(req("GET /health?x=1 HTTP/1.1"), &r) == ParseStatus::Ok && r.path == "/health");
    for (const char* bad : {"18446744073709551616", "-1", "+1", "abc", "", "1&x=2", "0x10",
                            "111111111111111111111", "1 "}) {
        CHECK(parse(req(std::string("GET /events?since=") + bad + " HTTP/1.1")) !=
              ParseStatus::Ok);
    }
    CHECK(parse(req("GET /events?since=1&since=2 HTTP/1.1")) == ParseStatus::Malformed);
    CHECK(parse(req("GET /events?foo=1 HTTP/1.1")) == ParseStatus::Malformed);

    // Incomplete
    CHECK(parse("GET /hea") == ParseStatus::Incomplete);
    CHECK(parse("") == ParseStatus::Incomplete);
    CHECK(parse("GET /health HTTP/1.1\r\nHost: x\r\n") == ParseStatus::Incomplete);

    // Malformed
    for (const char* bad : {"GET/health HTTP/1.1", "GET  /health HTTP/1.1", "get /health HTTP/1.1",
                            "GET /health HTTP/2", "GET /health HTTP/1.1 ", "GET health HTTP/1.1",
                            "GET /health", "GET /health HTTP/1.1 x", " GET /health HTTP/1.1",
                            "", "GET /a\x01b HTTP/1.1", "GET /a\x7f HTTP/1.1"}) {
        CHECK(parse(req(bad)) == ParseStatus::Malformed);
    }
    CHECK(parse(std::string("GET /a\0b HTTP/1.1\r\n\r\n", 22)) == ParseStatus::Malformed);
    CHECK(parse("GET /health HTTP/1.1\n\n") == ParseStatus::Malformed);
    CHECK(parse("\nGET /health HTTP/1.1\r\n\r\n") == ParseStatus::Malformed);
    CHECK(parse("GET /health HTTP/1.1\r\n bad: fold\r\n\r\n") == ParseStatus::Malformed);
    CHECK(parse("GET /health HTTP/1.1\r\nnocolon\r\n\r\n") == ParseStatus::Malformed);

    // Oversized
    CHECK(parse("GET /" + std::string(kMaxRequestLine + 1, 'a')) == ParseStatus::TooLarge);
    CHECK(parse("GET /" + std::string(kMaxRequestLine + 1, 'a') + " HTTP/1.1\r\n\r\n") ==
          ParseStatus::TooLarge);
    {
        std::string base = "GET /";
        std::string tail = " HTTP/1.1";
        std::string ok = base + std::string(kMaxRequestLine - base.size() - tail.size(), 'a') + tail;
        CHECK(ok.size() == kMaxRequestLine);
        CHECK(parse(req(ok)) == ParseStatus::Ok);
        CHECK(parse(req("x" + ok)) != ParseStatus::Ok);
    }
    {
        std::string h = "GET /health HTTP/1.1\r\n";
        std::string big = h;
        while (big.size() <= kMaxHeaderBytes) big += "X-Fill: aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\r\n";
        CHECK(parse(big) == ParseStatus::HeadersTooLarge);  // unterminated
        CHECK(parse(big + "\r\n") == ParseStatus::HeadersTooLarge);
        CHECK(errorResponse(ParseStatus::HeadersTooLarge).status == 431);
    }
    CHECK(errorResponse(ParseStatus::TooLarge).status == 414);
    CHECK(errorResponse(ParseStatus::Malformed).status == 400);

    // Routing
    auto src = memorySource(1500);
    CHECK(route("GET /health HTTP/1.1", src).status == 200);
    CHECK(route("GET /health HTTP/1.1", src).body == "{\"status\":\"ok\"}");
    CHECK(route("GET /nope HTTP/1.1", src).status == 404);
    CHECK(route("GET / HTTP/1.1", src).status == 404);
    CHECK(route("GET /health/ HTTP/1.1", src).status == 404);
    CHECK(route("POST /nope HTTP/1.1", src).status == 404);
    for (const char* m : {"POST", "PUT", "DELETE", "HEAD", "PATCH", "OPTIONS"}) {
        for (const char* p : {"/health", "/stations", "/events", "/events?since=3"}) {
            auto resp = route(std::string(m) + " " + p + " HTTP/1.1", src);
            CHECK(resp.status == 405);
            CHECK(!resp.headers.empty() && resp.headers[0].first == "Allow" &&
                  resp.headers[0].second == "GET");
        }
    }
    CHECK(route("GET /events?since=abc HTTP/1.1", src).status == 400);

    // /stations: NaN -> null, escaping
    auto st = route("GET /stations HTTP/1.1", src);
    CHECK(st.status == 200);
    CHECK(st.body ==
          "{\"stations\":[{\"station\":\"st\\\"1\",\"timestamp_ms\":5,\"pressure_kpa\":null,"
          "\"level_mm\":12.5,\"alarm_mask\":3,\"alarms\":[\"high\",\"low\\n\"]}]}");

    // /events since filter and cap
    auto ev = route("GET /events HTTP/1.1", src);
    std::size_t count = 0;
    for (auto p = ev.body.find("\"seq\""); p != std::string::npos; p = ev.body.find("\"seq\"", p + 1)) ++count;
    CHECK(count == kMaxEventsPerResponse);
    CHECK(ev.body.find("\"seq\":1,") != std::string::npos);
    CHECK(ev.body.find("\"seq\":1001,") == std::string::npos);
    auto ev2 = route("GET /events?since=1498 HTTP/1.1", src);
    CHECK(ev2.body.find("\"seq\":1499,") != std::string::npos);
    CHECK(ev2.body.find("\"seq\":1500,") != std::string::npos);
    CHECK(ev2.body.find("\"seq\":1498,") == std::string::npos);
    CHECK(route("GET /events?since=1500 HTTP/1.1", src).body == "{\"events\":[]}");

    // Rendering
    {
        auto resp = route("POST /health HTTP/1.1", src);
        std::string raw = renderResponse(resp);
        CHECK(raw.rfind("HTTP/1.1 405 Method Not Allowed\r\n", 0) == 0);
        CHECK(raw.find("Allow: GET\r\n") != std::string::npos);
        CHECK(raw.find("Connection: close\r\n") != std::string::npos);
        CHECK(raw.find("Content-Type: application/json\r\n") != std::string::npos);
        auto split = raw.find("\r\n\r\n");
        CHECK(split != std::string::npos);
        CHECK(raw.find("Content-Length: " + std::to_string(raw.size() - split - 4) + "\r\n") !=
              std::string::npos);
    }

    // JSON escaping
    CHECK(jsonEscape("a\"b\\c") == "a\\\"b\\\\c");
    CHECK(jsonEscape("\n\r\t\b\f") == "\\n\\r\\t\\b\\f");
    CHECK(jsonEscape("\x01") == "\\u0001");
    CHECK(jsonEscape("\x1f") == "\\u001f");
    CHECK(jsonEscape("\x7f") == "\\u007f");
    CHECK(jsonEscape(std::string("a\0b", 3)) == "a\\u0000b");
    CHECK(jsonEscape("\xff") == "\\ufffd");
    CHECK(jsonEscape("a\xc3") == "a\\ufffd");             // truncated
    CHECK(jsonEscape("\xc0\xaf") == "\\ufffd\\ufffd");    // overlong
    CHECK(jsonEscape("\xed\xa0\x80") == "\\ufffd\\ufffd\\ufffd");  // surrogate
    CHECK(jsonEscape("\xf4\x90\x80\x80") == "\\ufffd\\ufffd\\ufffd\\ufffd");  // > U+10FFFF
    CHECK(jsonEscape("\xc3\xa9") == "\xc3\xa9");
    CHECK(jsonEscape("\xf0\x9f\x98\x80") == "\xf0\x9f\x98\x80");
    CHECK(jsonNumber(std::numeric_limits<double>::infinity()) == "null");
    CHECK(jsonNumber(-std::numeric_limits<double>::infinity()) == "null");
    CHECK(jsonNumber(1.5) == "1.5");

    // Round trip through a real EventLog
    {
        char tmpl[] = "/tmp/http_status_testXXXXXX";
        char* d = mkdtemp(tmpl);
        CHECK(d != nullptr);
        if (d) {
            fs::path log = fs::path(d) / "events.log";
            {
                auto el = EventLog::open(log);
                el.append(10, "s1", "rule", "tab\there\nnew \"q\" \\ \x01");
                el.append(11, "s2", "rule", "second");
            }
            auto reader = eventLogReader(log);
            StatusSource s;
            s.eventsSince = reader;
            HttpRequest rq;
            CHECK(parse(req("GET /events?since=1 HTTP/1.1"), &rq) == ParseStatus::Ok);
            auto resp = handleRequest(rq, s);
            CHECK(resp.body ==
                  "{\"events\":[{\"seq\":2,\"timestamp_ms\":11,\"station\":\"s2\","
                  "\"type\":\"rule\",\"message\":\"second\"}]}");
            CHECK(parse(req("GET /events HTTP/1.1"), &rq) == ParseStatus::Ok);
            resp = handleRequest(rq, s);
            CHECK(resp.body.find("tab\\there\\nnew \\\"q\\\" \\\\ \\u0001") != std::string::npos);
            CHECK(resp.body.find('\n') == std::string::npos);
            CHECK(eventLogReader(fs::path(d) / "missing.log")(0, 10).empty());
            fs::remove_all(d);
        }
    }

    // Throwing sources become 500, not an escaping exception.
    {
        StatusSource thr;
        thr.latestStations = []() -> std::vector<StationSnapshot> { throw std::runtime_error("x"); };
        thr.eventsSince = [](std::uint64_t, std::size_t) -> std::vector<EventRecord> {
            throw std::runtime_error("x");
        };
        CHECK(route("GET /stations HTTP/1.1", thr).status == 500);
        CHECK(route("GET /events?since=1 HTTP/1.1", thr).status == 500);
        CHECK(route("GET /events HTTP/1.1", thr).body == "{\"error\":\"internal error\"}");
        CHECK(route("GET /health HTTP/1.1", thr).status == 200);
        CHECK(route("POST /events HTTP/1.1", thr).status == 405);
    }

    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    return 0;
}
