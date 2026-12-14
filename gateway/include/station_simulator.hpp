#ifndef PUMP_STATION_SIMULATOR_HPP
#define PUMP_STATION_SIMULATOR_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "byte_transport.hpp"

namespace pump {

enum class Scenario { Normal, HighPressure, FallingLevel, Silent, RisingLevel };

// Names accepted by scenarioFromName: normal, high_pressure, falling_level, silent,
// rising_level (level climbs monotonically from kSimStartLevelMm, ending at
// about 2 to 2.25 times kSimStartLevelMm after `ticks` ticks).
std::span<const std::string_view> scenarioNames();
std::optional<Scenario> scenarioFromName(std::string_view name);
std::string_view scenarioName(Scenario s);

// Values the scenarios are built around, so tests and callers can configure
// alarm limits that the scenarios cross (or never cross).
inline constexpr std::uint16_t kSimNormalPressureKpa = 400;    // +-20
inline constexpr std::uint16_t kSimHighPressureKpa = 700;      // 700..749 in alarm phase
inline constexpr std::uint16_t kSimStartLevelMm = 2000;        // normal level +-20
inline constexpr std::uint16_t kSimSilentFrames = 2;           // ticks sent before silence
inline constexpr std::size_t kSimMaxStations = 20;

struct SimConfig {
    std::uint64_t seed = 1;
    std::size_t stations = 1;      // 1..20, addresses 1..stations
    std::uint32_t interval_s = 1;  // timestamp step between ticks
    std::size_t ticks = 10;        // sample rounds
    Scenario default_scenario = Scenario::Normal;
    // Per-station overrides (zero-based station index -> scenario).
    std::vector<std::pair<std::size_t, Scenario>> overrides;
};

// Deterministic multi-station frame stream. For identical SimConfig values the
// bytes are identical (self-contained PRNG, no clock). Frames are ordered
// tick-major, then by ascending station address.
class StationSimulator final : public ByteTransport {
public:
    // Throws std::invalid_argument if stations is not in 1..20 or an override
    // index is out of range.
    explicit StationSimulator(const SimConfig& config);

    std::size_t read(std::span<std::byte> buf) override;

    // Restarts the stream from the first byte.
    void reset() { pos_ = 0; }
    // The complete stream regardless of read position.
    const std::vector<std::byte>& bytes() const { return bytes_; }
    Scenario scenarioOf(std::size_t station_index) const;

private:
    SimConfig config_;
    std::vector<std::byte> bytes_;
    std::size_t pos_ = 0;
};

}  // namespace pump

#endif
