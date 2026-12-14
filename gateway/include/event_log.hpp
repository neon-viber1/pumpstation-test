#ifndef PUMP_EVENT_LOG_HPP
#define PUMP_EVENT_LOG_HPP

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace pump {

struct EventRecord {
    std::uint64_t sequence = 0;
    std::int64_t timestamp_ms = 0;
    std::string station_id;
    std::string type;
    std::string message;
};

struct EventLogOptions {
    bool fsync_on_append = false;
};

struct ReadResult {
    std::vector<EventRecord> records;
    bool clean_end = true;           // false if a torn/corrupt tail was ignored
    std::uint64_t valid_bytes = 0;   // offset just after the last good record
    std::string stop_reason;         // empty when clean_end
};

// CRC32 (IEEE 802.3, reflected, poly 0xEDB88320).
std::uint32_t crc32(std::string_view data) noexcept;

// Append-only, file-backed event log. One line per event:
//   seq TAB timestamp_ms TAB station TAB type TAB message TAB crc32hex LF
// Records can only be added; there is no API to modify or delete them.
class EventLog {
public:
    // Opens or creates the log. A torn or corrupt final line is discarded;
    // corruption followed by further data throws std::runtime_error.
    static EventLog open(const std::filesystem::path& path, EventLogOptions options = {});

    // Reads a log without modifying it, stopping at the last good record.
    static ReadResult read(const std::filesystem::path& path);

    EventLog(const EventLog&) = delete;
    EventLog& operator=(const EventLog&) = delete;
    EventLog(EventLog&& other) noexcept;
    EventLog& operator=(EventLog&& other) noexcept;
    ~EventLog();

    std::uint64_t append(std::string_view station_id, std::string_view type,
                         std::string_view message);
    std::uint64_t append(std::int64_t timestamp_ms, std::string_view station_id,
                         std::string_view type, std::string_view message);

    std::uint64_t next_sequence() const noexcept { return next_seq_; }
    const std::filesystem::path& path() const noexcept { return path_; }

private:
    EventLog(std::filesystem::path path, EventLogOptions options, int fd,
             std::uint64_t next_seq) noexcept;

    std::filesystem::path path_;
    EventLogOptions options_;
    int fd_ = -1;
    std::uint64_t next_seq_ = 1;
};

}  // namespace pump

#endif
