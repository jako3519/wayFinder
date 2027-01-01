#include "bike_ble_proto.h"

#include <string.h>

uint16_t bike_crc16_ccitt(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++) {
            if (crc & 0x8000) {
                crc = (uint16_t)((crc << 1) ^ 0x1021);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

uint32_t bike_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

void bike_ble_reasm_init(bike_ble_reasm_t *r)
{
    memset(r, 0, sizeof(*r));
}

void bike_ble_frame_init(bike_ble_frame_t *frame, uint8_t type, uint16_t seq, uint8_t flags)
{
    memset(frame, 0, sizeof(*frame));
    frame->version = BIKE_BLE_VERSION;
    frame->type = type;
    frame->seq = seq;
    frame->flags = flags;
}

size_t bike_ble_encode(const bike_ble_frame_t *frame, uint8_t *out, size_t out_len)
{
    if (frame == NULL || out == NULL || frame->length > BIKE_BLE_MAX_PAYLOAD) {
        return 0;
    }
    size_t total = BIKE_BLE_HEADER_LEN + frame->length + BIKE_BLE_CRC_LEN;
    if (total > out_len) {
        return 0;
    }
    out[0] = BIKE_BLE_MAGIC0;
    out[1] = BIKE_BLE_MAGIC1;
    out[2] = frame->version ? frame->version : BIKE_BLE_VERSION;
    out[3] = frame->type;
    out[4] = (uint8_t)(frame->seq & 0xff);
    out[5] = (uint8_t)(frame->seq >> 8);
    out[6] = frame->flags;
    out[7] = (uint8_t)(frame->length & 0xff);
    out[8] = (uint8_t)(frame->length >> 8);
    if (frame->length) {
        memcpy(out + BIKE_BLE_HEADER_LEN, frame->payload, frame->length);
    }
    uint16_t crc = bike_crc16_ccitt(out, BIKE_BLE_HEADER_LEN + frame->length);
    out[BIKE_BLE_HEADER_LEN + frame->length] = (uint8_t)(crc & 0xff);
    out[BIKE_BLE_HEADER_LEN + frame->length + 1] = (uint8_t)(crc >> 8);
    return total;
}

bool bike_ble_decode(const uint8_t *data, size_t len, bike_ble_frame_t *frame)
{
    if (data == NULL || frame == NULL || len < BIKE_BLE_HEADER_LEN + BIKE_BLE_CRC_LEN) {
        return false;
    }
    if (data[0] != BIKE_BLE_MAGIC0 || data[1] != BIKE_BLE_MAGIC1) {
        return false;
    }
    if (data[2] != BIKE_BLE_VERSION) {
        return false;
    }
    uint16_t plen = (uint16_t)(data[7] | (data[8] << 8));
    if (plen > BIKE_BLE_MAX_PAYLOAD) {
        return false;
    }
    if (len < (size_t)BIKE_BLE_HEADER_LEN + plen + BIKE_BLE_CRC_LEN) {
        return false;
    }
    uint16_t got = (uint16_t)(data[BIKE_BLE_HEADER_LEN + plen] |
                              (data[BIKE_BLE_HEADER_LEN + plen + 1] << 8));
    uint16_t expect = bike_crc16_ccitt(data, BIKE_BLE_HEADER_LEN + plen);
    if (got != expect) {
        return false;
    }
    memset(frame, 0, sizeof(*frame));
    frame->version = data[2];
    frame->type = data[3];
    frame->seq = (uint16_t)(data[4] | (data[5] << 8));
    frame->flags = data[6];
    frame->length = plen;
    if (plen) {
        memcpy(frame->payload, data + BIKE_BLE_HEADER_LEN, plen);
    }
    return true;
}

bool bike_ble_reasm_push(bike_ble_reasm_t *r, const uint8_t *data, size_t len, bike_ble_frame_t *out)
{
    bool produced = false;
    for (size_t i = 0; i < len; i++) {
        if (r->len == 0) {
            if (data[i] != BIKE_BLE_MAGIC0) {
                continue;
            }
        } else if (r->len == 1 && data[i] != BIKE_BLE_MAGIC1) {
            r->len = (data[i] == BIKE_BLE_MAGIC0) ? 1 : 0;
            r->buf[0] = BIKE_BLE_MAGIC0;
            continue;
        }
        if (r->len < sizeof(r->buf)) {
            r->buf[r->len++] = data[i];
        } else {
            r->len = 0;
            r->need = 0;
            continue;
        }
        if (r->len == BIKE_BLE_HEADER_LEN) {
            uint16_t plen = (uint16_t)(r->buf[7] | (r->buf[8] << 8));
            if (plen > BIKE_BLE_MAX_PAYLOAD) {
                r->len = 0;
                r->need = 0;
                continue;
            }
            r->need = BIKE_BLE_HEADER_LEN + plen + BIKE_BLE_CRC_LEN;
        }
        if (r->need && r->len == r->need) {
            if (bike_ble_decode(r->buf, r->len, out)) {
                produced = true;
            }
            r->len = 0;
            r->need = 0;
            if (produced) {
                /* Remaining bytes are ignored until the next call; caller should
                 * feed leftover if needed. For BLE writes each packet is usually
                 * one frame, and TCP callers loop. */
                return true;
            }
        }
    }
    return produced;
}
