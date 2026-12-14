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
