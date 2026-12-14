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
