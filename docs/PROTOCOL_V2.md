# Sys-PadLink UDP protocol v2

## Compatibility

The legacy v1 input datagram remains 25 bytes and continues to be accepted by
the Switch receiver. The 3DS client attempts the v2 handshake first and uses
v1 when the peer does not answer.

## V2 input datagram (28 bytes)

| Offset | Size | Field |
|---:|---:|---|
| 0 | 2 | Magic number: 0x3276 |
| 2 | 2 | Datagram size: 28 |
| 4 | 1 | Protocol version: 2 |
| 5 | 1 | Input packet type flags |
| 6 | 2 | Sequence number (16-bit, native little-endian on supported targets) |
| 8 | 20 | Existing input payload |

The payload remains unchanged from v1: a 32-bit button mask followed by four
signed 32-bit analog axes.

## V2 acknowledgement (8 bytes)

| Offset | Size | Field |
|---:|---:|---|
| 0 | 2 | Magic number: 0x3276 |
| 2 | 1 | Protocol version: 2 |
| 3 | 1 | ACK message type: 0xA1 |
| 4 | 2 | Acknowledged sequence |
| 6 | 2 | Result |

Results: 0 = applied, 1 = duplicate/old sequence, 2 = invalid packet or
state-application error.

## Session negotiation

The 3DS sends the ASCII datagram PADLINK_V2_HELLO. A v2-aware Switch answers
PADLINK_V2_READY and resets its receive-sequence tracking for the new
session. If no matching reply arrives, the 3DS keeps using the legacy v1
packet.

## Sequence handling

The sequence increases for each v2 input packet and wraps at 16 bits. The
Switch accepts only forward sequence movement using signed modular
comparison, and ignores duplicated or older datagrams. A new handshake resets
the sequence window.

## Compatibility boundary

Only the 3DS client and Switch sysmodule need to be updated together to use
v2. Existing v1 senders remain supported by the Switch receiver.
