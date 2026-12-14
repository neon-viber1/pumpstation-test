#include "frame_collector.hpp"

#include <array>
#include <stdexcept>
#include <utility>
#include <vector>

#include "pump_device.h"

namespace pump {

namespace {
constexpr std::size_t kDeviceCapacity = 8;
constexpr std::size_t kReadSize = 256;

pump_device_limit_t toC(const AlarmLimit& l) {
    pump_device_limit_t r{};
    r.threshold = l.threshold;
    r.hysteresis = l.hysteresis;
    r.persist = l.persist;
    return r;
}

constexpr std::array<Alarm, 5> kAlarms{Alarm::HighPressure, Alarm::LowPressure,
                                       Alarm::HighCurrent, Alarm::LowLevel,
                                       Alarm::HighLevel};

template <typename T>
std::optional<T> popFront(std::vector<T>& v, std::size_t& head) {
    if (head >= v.size()) return std::nullopt;
    T out = v[head++];
    if (head == v.size()) {
        v.clear();
        head = 0;
    }
    return out;
}
}  // namespace

struct FrameCollector::Impl {
    std::unique_ptr<ByteTransport> transport;
    pump_device_sample_t storage[kDeviceCapacity] = {};
    pump_device_t dev{};  // never moved or copied after init (holds pointers)
    std::vector<Sample> samples;
    std::size_t sampleHead = 0;
    std::vector<AlarmEdge> edges;
    std::size_t edgeHead = 0;
    std::uint32_t alarms = 0;

    std::size_t feed(std::span<const std::byte> bytes) {
        std::size_t accepted = 0;
        // One byte at a time so each alarm edge is attributed to the exact
        // sample that caused it, whatever the read boundaries were.
        for (std::byte b : bytes) {
            auto byte = static_cast<std::uint8_t>(b);
            int n = pump_device_feed_bytes(&dev, &byte, 1);
            if (n <= 0) continue;
            accepted += static_cast<std::size_t>(n);
            drain();
        }
        return accepted;
    }

    void drain() {
        pump_device_sample_t s;
        std::uint32_t ts = 0;
        while (pump_device_next_sample(&dev, &s) == 1) {
            samples.push_back(Sample{s.timestamp_s, s.flow_lpm, s.pressure_kpa,
                                     s.level_mm, s.motor_current_ma, s.flags});
            ts = s.timestamp_s;
        }
        std::uint32_t now = pump_device_alarm_state(&dev);
        std::uint32_t changed = now ^ alarms;
        for (Alarm a : kAlarms) {
            auto bit = static_cast<std::uint32_t>(a);
            if (changed & bit)
                edges.push_back(AlarmEdge{
                    a, (now & bit) ? AlarmEdgeKind::Raised : AlarmEdgeKind::Cleared,
                    ts});
        }
        alarms = now;
    }
};

FrameCollector::FrameCollector(std::unique_ptr<ByteTransport> transport,
                               const CollectorConfig& config)
    : impl_(std::make_unique<Impl>()) {
    impl_->transport = std::move(transport);
    pump_device_config_t c{};
    c.address = config.address;
    c.storage = impl_->storage;
    c.capacity = kDeviceCapacity;
    c.high_pressure_kpa = toC(config.high_pressure_kpa);
    c.low_pressure_kpa = toC(config.low_pressure_kpa);
    c.high_current_ma = toC(config.high_current_ma);
    c.low_level_mm = toC(config.low_level_mm);
    c.high_level_mm = toC(config.high_level_mm);
    if (pump_device_init(&impl_->dev, &c) < 0)
        throw std::runtime_error("FrameCollector: device init failed");
}

FrameCollector::~FrameCollector() = default;

std::size_t FrameCollector::poll() {
    std::size_t accepted = 0;
    if (!impl_->transport) return 0;
    std::array<std::byte, kReadSize> buf;
    for (;;) {
        std::size_t n = impl_->transport->read(buf);
        if (n == 0) break;
        if (n > buf.size()) n = buf.size();
        accepted += impl_->feed(std::span<const std::byte>(buf.data(), n));
    }
    return accepted;
}

std::size_t FrameCollector::feed(std::span<const std::byte> bytes) {
    return impl_->feed(bytes);
}

std::optional<Sample> FrameCollector::nextSample() {
    return popFront(impl_->samples, impl_->sampleHead);
}

std::optional<AlarmEdge> FrameCollector::nextAlarmEdge() {
    return popFront(impl_->edges, impl_->edgeHead);
}

std::span<const Sample> FrameCollector::pendingSamples() const {
    return std::span<const Sample>(impl_->samples).subspan(impl_->sampleHead);
}

AlarmMask FrameCollector::alarmState() const {
    return AlarmMask(static_cast<std::uint16_t>(impl_->alarms));
}

}  // namespace pump
