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
