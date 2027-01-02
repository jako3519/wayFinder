#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Custom 128-bit UUIDs. Documented in docs/ble-protocol.md. */
#define BIKE_BLE_UUID_SERVICE     "6b1c0001-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_ROUTE_CTRL  "6b1c0002-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_ROUTE_DATA  "6b1c0003-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_ROUTE_STAT  "6b1c0004-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_RIDE        "6b1c0005-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_DEV_CTRL    "6b1c0006-8f3a-4c2e-9d71-2a7e5b90c4f1"
#define BIKE_BLE_UUID_DEV_INFO    "6b1c0007-8f3a-4c2e-9d71-2a7e5b90c4f1"

#define BIKE_BLE_MAGIC0 0x42 /* 'B' */
#define BIKE_BLE_MAGIC1 0x43 /* 'C' */
#define BIKE_BLE_VERSION 1
#define BIKE_BLE_HEADER_LEN 9
#define BIKE_BLE_CRC_LEN 2
#define BIKE_BLE_MAX_PAYLOAD 480
#define BIKE_BLE_MAX_FRAME (BIKE_BLE_HEADER_LEN + BIKE_BLE_MAX_PAYLOAD + BIKE_BLE_CRC_LEN)

#define BIKE_BLE_FLAG_ACK_REQ 0x01
#define BIKE_BLE_FLAG_LAST    0x02
#define BIKE_BLE_FLAG_RESUME  0x04

typedef enum {
    BIKE_MSG_ROUTE_BEGIN  = 0x01,
    BIKE_MSG_ROUTE_CHUNK  = 0x02,
    BIKE_MSG_ROUTE_END    = 0x03,
    BIKE_MSG_ROUTE_ACK    = 0x04,
    BIKE_MSG_ROUTE_RESUME = 0x05,
    BIKE_MSG_RIDE_DATA    = 0x10,
    BIKE_MSG_RIDE_BEGIN   = 0x11,
    BIKE_MSG_RIDE_CHUNK   = 0x12,
    BIKE_MSG_RIDE_END     = 0x13,
    BIKE_MSG_CTRL         = 0x20,
    BIKE_MSG_CTRL_ACK     = 0x21,
    BIKE_MSG_SETTINGS     = 0x22,
    BIKE_MSG_FIELDS       = 0x23,
    BIKE_MSG_STATUS       = 0x30,
} bike_ble_msg_type_t;

typedef enum {
    BIKE_ROUTE_FMT_GPX     = 0,
    BIKE_ROUTE_FMT_COMPACT = 1,
} bike_route_fmt_t;

typedef enum {
    BIKE_ACK_OK          = 0,
    BIKE_ACK_BAD_FRAME   = 1,
    BIKE_ACK_BAD_OFFSET  = 2,
    BIKE_ACK_CRC         = 3,
    BIKE_ACK_TOO_LARGE   = 4,
    BIKE_ACK_PARSE       = 5,
    BIKE_ACK_BUSY        = 6,
} bike_ack_status_t;

typedef enum {
    BIKE_CTRL_START_NAV   = 1,
    BIKE_CTRL_STOP_NAV    = 2,
    BIKE_CTRL_WAKE_LINK   = 3,
    BIKE_CTRL_SLEEP_LINK  = 4,
    BIKE_CTRL_START_RIDE  = 5,
    BIKE_CTRL_STOP_RIDE   = 6,
    BIKE_CTRL_GET_STATUS  = 7,
    BIKE_CTRL_SYNC_RIDE   = 8,
    BIKE_CTRL_PAUSE_RIDE  = 9,
    BIKE_CTRL_LAP         = 10,
} bike_ctrl_cmd_t;

typedef enum {
    BIKE_SET_BACKLIGHT = 1,
    BIKE_SET_AUTOPAUSE = 2,
    BIKE_SET_LANGUAGE = 3,
} bike_setting_key_t;

typedef struct {
    uint8_t version;
    uint8_t type;
    uint16_t seq;
    uint8_t flags;
    uint16_t length;
    uint8_t payload[BIKE_BLE_MAX_PAYLOAD];
} bike_ble_frame_t;

typedef struct {
    uint8_t buf[BIKE_BLE_MAX_FRAME];
    size_t len;
    size_t need;
} bike_ble_reasm_t;

uint16_t bike_crc16_ccitt(const uint8_t *data, size_t len);
uint32_t bike_crc32(const uint8_t *data, size_t len);

void bike_ble_reasm_init(bike_ble_reasm_t *r);

/* Encode a frame into out. Returns byte count, or 0 on error. */
size_t bike_ble_encode(const bike_ble_frame_t *frame, uint8_t *out, size_t out_len);

/* Decode one complete frame. Returns true on success. */
bool bike_ble_decode(const uint8_t *data, size_t len, bike_ble_frame_t *frame);

/* Push stream bytes. Returns true when a full valid frame is produced. */
bool bike_ble_reasm_push(bike_ble_reasm_t *r, const uint8_t *data, size_t len, bike_ble_frame_t *out);

void bike_ble_frame_init(bike_ble_frame_t *frame, uint8_t type, uint16_t seq, uint8_t flags);

#ifdef __cplusplus
}
#endif
