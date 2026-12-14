#ifndef PUMP_FRAME_COLLECTOR_HPP
#define PUMP_FRAME_COLLECTOR_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "byte_transport.hpp"

namespace pump {

struct Sample {
    std::uint32_t timestamp_s = 0;
    std::uint16_t flow_lpm = 0;
    std::uint16_t pressure_kpa = 0;
    std::uint16_t level_mm = 0;
    std::uint16_t motor_current_ma = 0;
    std::uint16_t flags = 0;

    friend bool operator==(const Sample&, const Sample&) = default;
};

enum class Alarm : std::uint16_t {
    HighPressure = 0x01,
    LowPressure = 0x02,
    HighCurrent = 0x04,
    LowLevel = 0x08,
    HighLevel = 0x10,
};

enum class AlarmEdgeKind { Raised, Cleared };

struct AlarmEdge {
    Alarm alarm = Alarm::HighPressure;
    AlarmEdgeKind kind = AlarmEdgeKind::Raised;
    std::uint32_t timestamp_s = 0;  // timestamp of the sample that caused it

    friend bool operator==(const AlarmEdge&, const AlarmEdge&) = default;
};

// Set of currently active alarms.
class AlarmMask {
public:
    constexpr AlarmMask() = default;
    constexpr explicit AlarmMask(std::uint16_t bits) : bits_(bits) {}
    constexpr bool test(Alarm a) const {
        return (bits_ & static_cast<std::uint16_t>(a)) != 0;
    }
    constexpr bool any() const { return bits_ != 0; }
    constexpr std::uint16_t bits() const { return bits_; }
    friend constexpr bool operator==(AlarmMask, AlarmMask) = default;

private:
    std::uint16_t bits_ = 0;
};

struct AlarmLimit {
    std::uint16_t threshold = 0;
    std::uint16_t hysteresis = 0;
    std::uint8_t persist = 1;  // consecutive violating samples needed
};

// Defaults never trip: low limits only at 0, high limits only at 65535.
struct CollectorConfig {
    std::uint8_t address = 1;
    AlarmLimit high_pressure_kpa{65535, 0, 1};
    AlarmLimit low_pressure_kpa{0, 0, 1};
    AlarmLimit high_current_ma{65535, 0, 1};
    AlarmLimit low_level_mm{0, 0, 1};
    AlarmLimit high_level_mm{65535, 0, 1};
};

// Reads bytes from a transport, decodes sample frames with the device library
// and queues samples and alarm edges. The result does not depend on how the
// byte stream is split across reads; garbage and bad frames only resync.
class FrameCollector {
public:
    // Throws std::runtime_error if the device rejects the configuration.
    FrameCollector(std::unique_ptr<ByteTransport> transport,
                   const CollectorConfig& config);
    ~FrameCollector();
    FrameCollector(const FrameCollector&) = delete;
    FrameCollector& operator=(const FrameCollector&) = delete;

    // Reads until the transport has no more data; returns accepted frames.
    std::size_t poll();
    // Feeds bytes directly; returns accepted frames.
    std::size_t feed(std::span<const std::byte> bytes);

    std::optional<Sample> nextSample();
    std::optional<AlarmEdge> nextAlarmEdge();
    std::span<const Sample> pendingSamples() const;
    AlarmMask alarmState() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace pump

#endif
