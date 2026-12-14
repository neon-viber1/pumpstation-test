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
