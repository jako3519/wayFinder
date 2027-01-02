# BLE and TCP protocol

The phone talks to the bike computer with the same framed messages over BLE or, for the PC simulator, over TCP port 8765.

## GATT

Device name: `Wayfinder`

| Role | UUID | Properties |
| --- | --- | --- |
| Service | `6b1c0001-8f3a-4c2e-9d71-2a7e5b90c4f1` | |
| Route control | `6b1c0002-8f3a-4c2e-9d71-2a7e5b90c4f1` | Write |
| Route data | `6b1c0003-8f3a-4c2e-9d71-2a7e5b90c4f1` | Write |
| Route status | `6b1c0004-8f3a-4c2e-9d71-2a7e5b90c4f1` | Notify, Read |
| Ride | `6b1c0005-8f3a-4c2e-9d71-2a7e5b90c4f1` | Notify, Read |
| Device control | `6b1c0006-8f3a-4c2e-9d71-2a7e5b90c4f1` | Write, Notify |
| Device info | `6b1c0007-8f3a-4c2e-9d71-2a7e5b90c4f1` | Read |

The firmware advertises only after the link is woken (PWR key on the board, **BLE** on the settings screen, or key `B` in the simulator). Advertising uses a 1.0–1.2 s interval. The link sleeps after 45 s without traffic.

On the real device the phone writes frames to Route data. The simulator accepts the same bytes on TCP. Notifications carry ACKs, ride samples, and ride-file chunks.

nRF Connect can write a hex frame to Route data after connecting. The Android app is the normal client.

## Frame

Little-endian. CRC16-CCITT, init `0xFFFF`, poly `0x1021`, over header and payload. CRC is stored low byte first.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 2 | Magic `B` `C` |
| 2 | 1 | Version `1` |
| 3 | 1 | Type |
| 4 | 2 | Sequence |
| 6 | 1 | Flags: bit0 ACK requested, bit1 last, bit2 resume |
| 7 | 2 | Payload length, max 480 |
| 9 | N | Payload |
| 9+N | 2 | CRC16 |

## Types

| Type | Name | Direction | Payload |
| --- | --- | --- | --- |
| `0x01` | Route begin | Phone → device | `u32 id`, `u32 size`, `u32 crc32`, `u8 format` (`0` GPX, `1` compact) |
| `0x02` | Route chunk | Phone → device | `u32 offset` + bytes |
| `0x03` | Route end | Phone → device | empty |
| `0x04` | Route ACK | Device → phone | `u8 status`, `u32 offset` |
| `0x05` | Route resume | Device → phone | `u32 id`, `u32 bytes received` |
| `0x10` | Ride data | Device → phone | see below |
| `0x11` | Ride file begin | Device → phone | `u32 size`, `u32 crc32`, `u8 name_len`, name |
| `0x12` | Ride file chunk | Device → phone | `u32 offset` + bytes |
| `0x13` | Ride file end | Device → phone | empty |
| `0x20` | Control | Phone → device | `u8 command` |
| `0x21` | Control ACK | Device → phone | `u8 command`, `u8 status` |
| `0x22` | Settings | Phone → device | `u8 key`, `u8 value` |
| `0x23` | Data fields | Phone → device | `u8 layout` (`2`, `4` or `6`), then 6 slot ids |

CRC32 is the zlib/ISO polynomial, init and final xor `0xFFFFFFFF`.

ACK status: `0` OK, `1` bad frame, `2` bad offset, `3` CRC, `4` too large, `5` parse, `6` busy.

### Ride data (`0x10`), 22 bytes

| Offset | Field |
| --- | --- |
| 0 | speed, 0.1 km/h, `u16` |
| 2 | distance, metres, `u32` |
| 6 | ride seconds, `u32` |
| 10 | elevation gain, metres, `u16` |
| 12 | battery percent, `u8` |
| 13 | GPS fix, `u8` |
| 14 | latitude × 1e7, `i32` |
| 18 | longitude × 1e7, `i32` |

### Control commands

| Value | Command |
| --- | --- |
| 1 | Start navigation |
| 2 | Stop navigation |
| 3 | Wake link |
| 4 | Sleep link |
| 5 | Start ride recording |
| 6 | Stop ride recording |
| 7 | Get status (returns resume payload) |
| 8 | Sync last finished ride |
| 9 | Pause or resume recording |
| 10 | Lap |

Settings keys: `1` backlight percent, `2` autopause `0/1`, `3` language (`0` Danish, `1` English).

### Data fields (`0x23`)

Slot ids: `0` speed, `1` heart rate, `2` power, `3` cadence, `4` distance, `5` ride time, `6` average speed, `7` elevation gain, `8` clock, `9` lap time, `10` next-turn distance, `11` remaining route. The device stores the layout in NVS, or in `wayfinder.cfg` in the simulator.

## Compact route

`u16 count`, then `count` records of `i32 lat_e7`, `i32 lon_e7`, `i16 elevation_m`.

## Sensor services (bike computer as central)

Standard Bluetooth SIG services, not part of the phone protocol:

- Heart rate `0x180D`, measurement `0x2A37`
- Cycling speed and cadence `0x1816`, measurement `0x2A5B`
- Cycling power `0x1818`, measurement `0x2A63`

The simulator injects fake values and does not use the radio.
