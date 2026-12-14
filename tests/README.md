# tests/

Cross-module tests. Module smoke tests live beside their code.

## device_robustness

Plain C11 robustness test for `frame_decode` and the device feed path
(`pump_device_feed_bytes`), registered with CTest as `device_robustness`
(timeout 10 s, runs in a few seconds).

- A seeded LCG generates 100000 inputs for `frame_decode`: random buffers of
  0..80 bytes and mutated valid frames (bit flips, byte overwrites,
  truncation, appended bytes, changed function byte with and without a
  recomputed CRC). Every result must be 0 or a defined `FRAME_ERR_*` code, with
  guard bytes around the input left intact.
- Random and mutated sample frames are streamed in random chunks through
  `pump_device_feed_bytes`, and the device must still accept a valid frame
  afterwards.
- `tests/data/known_bad_frames.txt` is a corpus of known-bad frames, one per
  line: `<name> <hex bytes, or - for empty> <expected FRAME_ERR_* name>`.
- The seed is printed at start and on every failure. Reproduce with
  `device_robustness <seed>` or `PUMP_ROBUSTNESS_SEED=<seed>`.

## e2e_pipeline

End-to-end tests of a scripted four-station scenario (normal, high pressure,
rising level, silent) through simulator -> `FrameCollector` -> `RulesEngine`
(with `forecast_overflow`) -> `EventLog`. The sources live in `gateway/tests/`.

- `e2e_pipeline`: the log holds exactly the `forecast_overflow` (station 3),
  `comms_lost` (station 4) and `pressure_above` (station 2) events, with
  sequence numbers 1..3 and nothing for station 1; `pumpctl events` (also with
  `--since` and `--station`) prints the same events. No network; never skips.
- `e2e_pipeline_http_handler`: `GET /events?since=N` through `handleRequest`
  returns the same events as JSON. No network; never skips.
- `e2e_pipeline_http_loopback`: the same JSON over a real `HttpServer` on
  127.0.0.1 with an ephemeral port. Exits 77 (skipped) only when sockets cannot
  be created or connected.

The scenario is deterministic (fixed seed, no clock) and each test uses its own
temporary directory, so they can run in parallel.
