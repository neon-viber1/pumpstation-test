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
