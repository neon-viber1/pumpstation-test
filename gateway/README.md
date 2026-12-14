# gateway/

Station gateway (C++20).

## HydroModel

`pump::HydroModel` (`include/hydro_model.hpp`) wraps the Fortran hydraulic
model through `hydro/include/hydro.h`: `operatingPoint`, `pumpHead`,
`systemHead`, `pumpEfficiency` and `forecastLevels` (with `std::span`
arguments, plus an overload returning `std::vector<double>`).

- Mismatched `inflow`/`outflow`/`out` sizes, non-finite values and arguments
  outside the Fortran contract throw `std::invalid_argument` before Fortran is
  called.
- An operating point that does not exist in `[0, q_max]` throws
  `std::runtime_error`.
- Empty forecast spans return without calling Fortran.

The `pump_gateway` library links `pumpstation::hydro`.

## FrameCollector

`pump::FrameCollector` (`include/frame_collector.hpp`) owns a
`pump::ByteTransport` (abstract; `pump::FakeTransport` is the in-memory fake in
`include/byte_transport.hpp`) and feeds the bytes into the C device library
(`pumpstation::device`, linked privately by `pump_gateway`).

- `poll()` reads until the transport returns 0 and returns the number of
  accepted sample frames; `feed(std::span<const std::byte>)` feeds directly.
- `nextSample()` / `nextAlarmEdge()` return `std::optional`; `pendingSamples()`
  is a `std::span` over the queued samples; `alarmState()` returns an
  `AlarmMask`. Alarms are an `enum class Alarm`, edges carry
  `AlarmEdgeKind::Raised`/`Cleared` and the timestamp of the causing sample.
- Results do not depend on how the stream is split across reads. Partial
  frames, garbage between frames and bad-CRC frames are handled by the device
  library, which only resynchronises; frames for another address or function
  are ignored.
- No C type, header or macro is part of the public API. `no_c_leak_test` and
  `gateway_headers_no_c` check this.

## RulesEngine

`pump::RulesEngine` (`include/rules_engine.hpp`) evaluates station samples
(`onSample`), device alarm edges (`onAlarmEdge`) and elapsed time (`tick`)
against declarative `Rule` structs. Every match is appended to the `EventLog`
(timestamp = the `now_ms` passed in, type = rule kind, message starts with the
rule name); the engine keeps no event list of its own.

Rule kinds: `pressure_above` (pressure > `threshold` for `samples` consecutive
samples), `level_below` (level < `threshold`), `comms_lost` (no sample for more
than `timeout_ms`; only stations that have sent a frame are monitored, checked
in `tick`) and `alarm_edge` (raised edge intersecting `alarm_mask`; cleared
edges are ignored).

Cooldown: per rule and station, a match fires only if no event of that rule and
station was written within the last `cooldown_ms`. Suppressed matches do not
extend the cooldown. `setEnabled(name, bool)` toggles a rule at runtime (returns
false for unknown names); disabled rules do nothing and their counters reset.

Config (`RulesEngine::loadRules`): `key=value` lines, `#` comments, a rule
starts at `rule=<name>`; keys `kind`, `enabled`, `threshold`, `samples`,
`timeout_ms`, `cooldown_ms`, `station`, `alarm_mask` (hex). Malformed input
throws `std::invalid_argument` with the line number.

## Station simulator

`gateway/include/station_simulator.hpp` provides `pump::StationSimulator`, a
`ByteTransport` that serves a deterministic byte stream for 1..20 simulated
stations (addresses 1..N, otherwise `std::invalid_argument`). Frames are built
with the C frame codec (function 0x10, 14-byte sample payload, CRC-16/Modbus),
which stays private to the library; the public header uses C++ types only. It
can be passed straight to `FrameCollector`.

Scenarios, selectable by name with `scenarioFromName` (list: `scenarioNames()`):
`normal`, `high_pressure` (pressure rises to 700..749 kPa from the middle of the
run), `falling_level` (level falls monotonically from about 2000 mm to 0) and
`silent` (two frames, then nothing, so `comms_lost` can fire). `SimConfig`
sets a default scenario plus per-station overrides, the seed, the tick count and
the interval between ticks. Frames are ordered tick by tick, then by address.

Determinism: the same seed, scenario assignment, station count, tick count and
interval give identical bytes, independent of read chunk size and across
`reset()`. A built-in PRNG is used (no `<random>` distributions, no clock).

CLI: `sim_station_cli [--list] [--scenario <name>] [--seed <n>] [--stations <1..20>]
[--ticks <n>] [--hex]` writes raw bytes (or hex) to stdout; `--list` prints the
scenario names. Bad arguments print a message to stderr and exit with status 2.
