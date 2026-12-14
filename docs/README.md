# docs/

Project documentation.

## Gateway event log

`gateway/include/event_log.hpp` provides an append-only `EventLog`. Each event is
one line: `seq<TAB>timestamp_ms<TAB>station<TAB>type<TAB>message<TAB>crc32<LF>`;
tab, newline, CR and backslash in text fields are backslash-escaped and the CRC32
(IEEE, 8 lowercase hex digits) covers everything before the final tab. Readers stop
at the last valid record: a final line without a newline, with a bad CRC, or with an
unexpected sequence number is ignored. `EventLog::open` discards such an invalid
tail before appending and continues numbering; corruption followed by further data
makes `open` throw and leaves the file untouched.

## Device frame format

`device/include/pump_frame.h` provides `frame_encode` and `frame_decode` for a
Modbus-RTU-style frame: `address(1) function(1) payload(0..32) crc16(2)`, 4 to 36
bytes in total. The CRC-16/Modbus covers address, function and payload and is sent
low byte first. Supported functions are 0x03, 0x06 and 0x10. `frame_encode`
returns the frame length or a negative error; `frame_decode` returns 0 or a
negative error. Decode checks length, then CRC, then function, so a corrupted
function byte reports a CRC error.

## Device C ABI (`pump_device.h`)

Link with `target_link_libraries(<target> PRIVATE pumpstation::device)`. Version macros: `PUMP_DEVICE_VERSION_MAJOR/MINOR/PATCH` and `PUMP_DEVICE_VERSION` (`MAJOR*10000 + MINOR*100 + PATCH`). The library never allocates; the caller provides the `pump_device_t` object and the sample storage.

- `pump_device_init(dev, cfg)`: 0 or a negative `PUMP_DEVICE_ERR_*`.
- `pump_device_feed_bytes(dev, data, len)`: streams bytes in, returns the number of sample frames accepted. Garbage and bad CRCs only resynchronise.
- `pump_device_next_sample(dev, out)`: pops the oldest sample (1 popped, 0 empty).
- `pump_device_alarm_state(dev)`: bitmask of `PUMP_DEVICE_ALARM_*`.
- `pump_device_encode_report(dev, out, cap)`: builds the reply frame for the latest sample, returns its length (21).

Sample frame (to the device): address, function `0x10`, 14-byte payload, CRC. Payload, big-endian: `timestamp_s` (u32), `flow_lpm`, `pressure_kpa`, `level_mm`, `motor_current_ma`, `flags` (u16 each). Frames for another address, or with another function, are consumed and ignored.

Report frame (from the device): address, function `0x03`, 17-byte payload, CRC. Payload: byte count (16), the 14-byte sample above, alarm mask (u16 big-endian).

## Gateway frame collector

`gateway/include/frame_collector.hpp` provides `pump::FrameCollector`, which reads a `ByteTransport`, decodes sample frames through the C device library and queues samples and alarm edges using C++ types only (see `gateway/README.md`).

The gateway `RulesEngine` turns samples, alarm edges and comms loss into events written through the `EventLog`; see `gateway/README.md`.

`pumpctl` (`gateway/README.md`) is the operator CLI for status, event log queries (`events --since N --station ID`) and rule toggling.

## Station simulator

`pump::StationSimulator` (`gateway/include/station_simulator.hpp`) is a deterministic `ByteTransport` that emits sample frames for up to 20 stations in the scenarios `normal`, `high_pressure`, `falling_level`, `silent` and `rising_level`; see `gateway/README.md`.

See [runbook.md](runbook.md) for building, running the demo and the architecture overview.
