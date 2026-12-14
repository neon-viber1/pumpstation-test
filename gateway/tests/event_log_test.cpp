#include "event_log.hpp"

#include <sys/resource.h>
#include <unistd.h>

#include <csignal>

#include <fstream>
#include <iostream>
#include <type_traits>

namespace fs = std::filesystem;
using namespace pump;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond "\n"; \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static_assert(!std::is_copy_constructible_v<EventLog>);
static_assert(!std::is_copy_assignable_v<EventLog>);
static_assert(std::is_nothrow_move_constructible_v<EventLog>);

static std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
static void spit(const fs::path& p, const std::string& s) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << s;
}
static void raw_append(const fs::path& p, const std::string& s) {
    std::ofstream out(p, std::ios::binary | std::ios::app);
    out << s;
}
static void flip(const fs::path& p, std::size_t at) {
    std::string d = slurp(p);
    d[at] = static_cast<char>(d[at] ^ 0x01);
    spit(p, d);
}

int main() {
    const fs::path dir = fs::temp_directory_path() / ("pump10-" + std::to_string(::getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    int n = 0;
    auto fresh = [&] { return dir / ("log" + std::to_string(n++) + ".txt"); };

    CHECK(crc32("123456789") == 0xCBF43926U);

    {  // missing and empty
        auto p = fresh();
        auto r = EventLog::read(p);
        CHECK(r.records.empty() && r.clean_end);
        spit(p, "");
        r = EventLog::read(p);
        CHECK(r.records.empty() && r.clean_end);
        CHECK(EventLog::open(p).next_sequence() == 1);
    }
    {  // round trip with special characters
        auto p = fresh();
        auto log = EventLog::open(p);
        CHECK(log.append(100, "st-1", "alarm", "plain") == 1);
        CHECK(log.append(200, "st\t2", "ty\npe", "a\tb\nc\rd\\e") == 2);
        CHECK(log.append(300, "", "", "") == 3);
        auto r = EventLog::read(p);
        CHECK(r.clean_end && r.records.size() == 3 && r.valid_bytes == slurp(p).size());
        CHECK(r.records[1].station_id == "st\t2" && r.records[1].type == "ty\npe");
        CHECK(r.records[1].message == "a\tb\nc\rd\\e" && r.records[1].timestamp_ms == 200);
        CHECK(r.records[2].station_id.empty() && r.records[2].message.empty());
        std::string d = slurp(p);
        std::size_t lines = 0;
        for (char c : d) lines += c == '\n';
        CHECK(lines == 3);
    }
    {  // monotonic across reopen; moved log works
        auto p = fresh();
        {
            auto a = EventLog::open(p);
            a.append("s", "t", "m");
            a.append("s", "t", "m");
            a.append("s", "t", "m");
        }
        for (int i = 0; i < 2; ++i) {
            auto log = EventLog::open(p);
            CHECK(log.next_sequence() == 4 + static_cast<std::uint64_t>(i));
            EventLog moved = std::move(log);
            CHECK(moved.append("s", "t", "m") == 4 + static_cast<std::uint64_t>(i));
        }
        auto r = EventLog::read(p);
        CHECK(r.clean_end && r.records.size() == 5);
        for (std::size_t i = 0; i < r.records.size(); ++i) CHECK(r.records[i].sequence == i + 1);
    }
    {  // torn tail
        auto p = fresh();
        {
            auto log = EventLog::open(p);
            for (int i = 0; i < 3; ++i) log.append(i, "s", "t", "m");
        }
        raw_append(p, "4\t3\ts\tt\tpartial mess");
        auto r = EventLog::read(p);
        CHECK(r.records.size() == 3 && !r.clean_end);
        auto size_before = fs::file_size(p);
        auto log = EventLog::open(p);
        CHECK(fs::file_size(p) < size_before);
        CHECK(log.append(9, "s", "t", "new") == 4);
        r = EventLog::read(p);
        CHECK(r.clean_end && r.records.size() == 4 && r.records[3].message == "new");
    }
    {  // cut exactly after newline is clean; cut inside CRC is torn
        auto p = fresh();
        {
            auto log = EventLog::open(p);
            log.append(1, "s", "t", "a");
            log.append(2, "s", "t", "b");
        }
        std::string d = slurp(p);
        spit(p, d.substr(0, d.size() - 4));
        auto r = EventLog::read(p);
        CHECK(r.records.size() == 1 && !r.clean_end);
        spit(p, d.substr(0, d.find('\n') + 1));
        r = EventLog::read(p);
        CHECK(r.records.size() == 1 && r.clean_end);
    }
    {  // corrupt last line
        auto p = fresh();
        {
            auto log = EventLog::open(p);
            for (int i = 0; i < 3; ++i) log.append(i, "s", "t", "msg");
        }
        flip(p, fs::file_size(p) - 15);
        auto r = EventLog::read(p);
        CHECK(r.records.size() == 2 && !r.clean_end);
        auto log = EventLog::open(p);
        CHECK(log.append(1, "s", "t", "x") == 3);
        r = EventLog::read(p);
        CHECK(r.clean_end && r.records.size() == 3);
    }
    {  // garbage tail and bad CRC field length
        auto p = fresh();
        {
            auto log = EventLog::open(p);
            log.append(1, "s", "t", "a");
        }
        raw_append(p, "\x01\x02garbage\n");
        auto r = EventLog::read(p);
        CHECK(r.records.size() == 1 && !r.clean_end);
        spit(p, slurp(p).substr(0, fs::file_size(p) - 10) );
        raw_append(p, "2\t1\ts\tt\tm\tabc\n");
        r = EventLog::read(p);
        CHECK(r.records.size() == 1 && !r.clean_end);
        CHECK(EventLog::open(p).next_sequence() == 2);
    }
    {  // mid-file corruption
        auto p = fresh();
        {
            auto log = EventLog::open(p);
            for (int i = 0; i < 3; ++i) log.append(i, "s", "t", "msg");
        }
        flip(p, 5);
        auto before = slurp(p);
        auto r = EventLog::read(p);
        CHECK(r.records.empty() && !r.clean_end);
        bool threw = false;
        try { EventLog::open(p); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK(slurp(p) == before);
    }
    {  // fsync option
        auto p = fresh();
        auto log = EventLog::open(p, EventLogOptions{true});
        CHECK(log.append("s", "t", "durable") == 1);
        CHECK(EventLog::read(p).records.size() == 1);
    }

    {  // partial write failure (file size limit) is rolled back; later appends stay valid
        auto p = fresh();
        auto log = EventLog::open(p);
        log.append(1, "s", "t", "a");
        log.append(2, "s", "t", "b");
        const auto size = fs::file_size(p);
        std::signal(SIGXFSZ, SIG_IGN);
        rlimit old{};
        getrlimit(RLIMIT_FSIZE, &old);
        rlimit lim = old;
        lim.rlim_cur = size + 10;
        setrlimit(RLIMIT_FSIZE, &lim);
        bool threw = false;
        try { log.append(3, "s", "t", "this line does not fit"); } catch (const std::system_error&) { threw = true; }
        setrlimit(RLIMIT_FSIZE, &old);
        CHECK(threw);
        CHECK(fs::file_size(p) == size);
        CHECK(log.next_sequence() == 3);
        CHECK(log.append(4, "s", "t", "c") == 3);
        auto r = EventLog::read(p);
        CHECK(r.clean_end && r.records.size() == 3 && r.records[2].message == "c");
        CHECK(EventLog::open(p).next_sequence() == 4);
    }
    {  // fsync failure after a complete write must not reuse the sequence number
        EventLog log = EventLog::open("/dev/null", EventLogOptions{true});
        bool threw = false;
        try { log.append(1, "s", "t", "a"); } catch (const std::system_error&) { threw = true; }
        std::cout << "fsync(/dev/null) failed: " << threw << "\n";
        CHECK(threw);
        CHECK(log.next_sequence() == 2);
    }

    fs::remove_all(dir);
    if (failures) { std::cerr << failures << " check(s) failed\n"; return 1; }
    std::cout << "event_log_test ok\n";
    return 0;
}
