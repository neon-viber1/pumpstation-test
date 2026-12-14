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
