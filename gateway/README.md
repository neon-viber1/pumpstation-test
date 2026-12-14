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
edges are ignored) and `forecast_overflow` (see below).

`forecast_overflow` runs `HydroModel::forecastLevels` for `horizon_steps` steps
of `step_s` seconds from the latest sample and fires when the predicted level
reaches `high_limit` or falls to `low_limit` (metres; at least one is
required, both within `[0, tank_height_m]`). Event type `forecast_overflow`,
message `... predicted high|low level limit in <t> s (step <k>)`; a level
already past a limit reports `0.0 s (step 0)`. Sample `level_mm` is converted
to metres; the pump state comes from `StationSample::flow_lpm` (0 = stopped,
zero outflow; otherwise `flow_lpm/60000` m3/s, held constant). Inflow is an
estimate: the level change since the previous sample of the station plus the
outflow, clamped to >= 0, or the configured `inflow_m3s` for the first sample.
Samples with a non-finite level or flow are skipped and are not used as the previous sample for the inflow estimate. Config keys: `horizon_steps`,
`step_s`, `tank_area_m2`, `tank_height_m`, `high_limit`, `low_limit`,
`inflow_m3s`.

Cooldown: per rule and station, a match fires only if no event of that rule and
station was written within the last `cooldown_ms`. Suppressed matches do not
extend the cooldown. `setEnabled(name, bool)` toggles a rule at runtime (returns
false for unknown names); disabled rules do nothing and their counters reset.

Config (`RulesEngine::loadRules`): `key=value` lines, `#` comments, a rule
starts at `rule=<name>`; keys `kind`, `enabled`, `threshold`, `samples`,
`timeout_ms`, `cooldown_ms`, `station`, `alarm_mask` (hex). Malformed input
throws `std::invalid_argument` with the line number.

## HttpServer / status interface

Read-only HTTP/1.1 status interface. `http_status.hpp/.cpp` hold the socket-free
parts (`parseRequest`, `handleRequest`, `renderResponse`, `jsonEscape`);
`http_server.hpp/.cpp` hold `pump::HttpServer`, a single-thread `poll()` loop
(POSIX sockets, non-blocking, max 64 clients, 5 s idle timeout, one request per
connection, `Connection: close`). It binds `127.0.0.1` by default.

Routes (`GET` only): `/health` (`{"status":"ok"}`), `/stations` (latest
samples/alarms from `StatusSource::latestStations`) and `/events?since=N`
(events with `sequence > N`, in order, at most 1000 per response; `since` is
1-20 decimal digits fitting `uint64`, default 0; any other query is a 400).

Status codes: 200; 400 malformed request line/headers or bad `since`; 404
unknown path; 405 other method on a known path (with `Allow: GET`); 414 request
line over 2048 bytes; 431 header block over 8192 bytes; 500 if a `StatusSource`
callback throws (only that request fails; the server keeps running). Request bodies are not
read.

JSON strings go through `jsonEscape`: quote, backslash, `\b \f \n \r \t`,
other control bytes and 0x7f as `\u00XX`, invalid UTF-8 bytes as `�`.
Non-finite numbers are rendered as `null`.

Tests: `gateway_http_test` needs no network. `gateway_http_loopback_test`
listens on port 0 (the port is read back with `getsockname`, so parallel ctest
runs do not collide) and exits 77 (CTest `SKIP_RETURN_CODE`) if sockets are
unavailable.

## pumpctl

`pumpctl` is the operator command line (`src/pumpctl_main.cpp`). All logic lives in
in-process handlers (`include/pumpctl.hpp`: `runPumpctl`, `cmdStatus`, `cmdEvents`,
`cmdRules`) that return a `CliResult{exit_code, output}`, so tests call them without
spawning processes. Arguments are parsed by hand.

```
pumpctl [--log PATH] [--snapshot PATH] [--rules PATH] <command> [args]
  status                              latest sample and alarm state per station
  events [--since N] [--station ID]   events with sequence number > N (exclusive)
  rules list | enable <name> | disable <name>
```

- `events` reads the log through `EventLog::read` (never writes; a torn tail is
  ignored). `--since N` takes an unsigned 64-bit decimal; `--since=N` and
  `--station=ID` forms work; both filters combine with AND. Output is one line per
  event: `seq<TAB>timestamp_ms<TAB>station<TAB>type<TAB>message`, with control
  characters escaped.
- `status` reads an in-memory snapshot or `--snapshot PATH`: one station per line,
  whitespace-separated `key=value` tokens (`station`, `timestamp_s`, `flow_lpm`,
  `pressure_kpa`, `level_mm`, `motor_current_ma`, `flags`, `alarm_mask` in hex),
  `#` comments; a later line for the same station replaces an earlier one.
- `rules` operates on a `RulesEngine` loaded from `--rules PATH`. Enable/disable only
  affects the running process and is not persisted. The engine is backed by a scratch
  log in the temp directory, never the real event log.
- Exit codes: 0 success, 1 runtime failure (unreadable log/snapshot, unknown rule,
  malformed file), 2 usage error (unknown subcommand, bad or missing arguments);
  usage errors print the usage text.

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
`silent` (two frames, then nothing, so `comms_lost` can fire) and `rising_level`
(level rises monotonically from about 2000 mm to about twice that over the run,
so a `forecast_overflow` rule can fire). `SimConfig`
sets a default scenario plus per-station overrides, the seed, the tick count and
the interval between ticks. Frames are ordered tick by tick, then by address.

Determinism: the same seed, scenario assignment, station count, tick count and
interval give identical bytes, independent of read chunk size and across
`reset()`. A built-in PRNG is used (no `<random>` distributions, no clock).

CLI: `sim_station_cli [--list] [--scenario <name>] [--seed <n>] [--stations <1..20>]
[--ticks <n>] [--hex]` writes raw bytes (or hex) to stdout; `--list` prints the
scenario names. Bad arguments print a message to stderr and exit with status 2.

## End-to-end demo

`gateway/include/demo_pipeline.hpp` defines a scripted four-station scenario
(station 1 `normal`, 2 `high_pressure`, 3 `rising_level`, 4 `silent`; seed 2024,
10 ticks, one second apart) and `runDemoPipeline`, which runs simulator ->
`FrameCollector` (one per station) -> `RulesEngine` -> `EventLog`. Samples are
replayed in timestamp order with `now_ms = timestamp_s * 1000` and the engine is
ticked after each timestamp, so no wall clock is used. The rules
(`demoRulesConfig()`) are `pressure_above` (> 650 kPa, 2 samples), `comms_lost`
(3000 ms) and `forecast_overflow` (high limit 4 m). The log ends up with exactly
three events: `forecast_overflow` for station 3, `comms_lost` for station 4 and
`pressure_above` for station 2; station 1 has none.

`pump_demo --log <new file>` runs the scenario and prints the events (it refuses
to reuse an existing file). The CTest tests `e2e_pipeline`,
`e2e_pipeline_http_handler` and `e2e_pipeline_http_loopback` check the log, the
`pumpctl events` handler and the HTTP `/events` JSON against each other.
