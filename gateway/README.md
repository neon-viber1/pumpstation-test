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
