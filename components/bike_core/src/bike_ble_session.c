#include "bike_ble_session.h"

#include <string.h>

static void queue_frame(bike_ble_session_t *s, bike_ble_frame_t *frame)
{
    if (s->txq_count >= 6) {
        /* Drop the oldest notify so an ACK still gets through. */
        s->txq_head = (uint8_t)((s->txq_head + 1) % 6);
        s->txq_count--;
    }
    size_t n = bike_ble_encode(frame, s->txq[s->txq_tail], BIKE_BLE_MAX_FRAME);
    if (n == 0) {
        return;
    }
    s->txq_len[s->txq_tail] = n;
    s->txq_tail = (uint8_t)((s->txq_tail + 1) % 6);
    s->txq_count++;
}

static void send_ack(bike_ble_session_t *s, uint16_t seq, uint8_t status, uint32_t offset)
{
    bike_ble_frame_t f;
    bike_ble_frame_init(&f, BIKE_MSG_ROUTE_ACK, seq, 0);
    f.payload[0] = status;
    f.payload[1] = (uint8_t)(offset);
    f.payload[2] = (uint8_t)(offset >> 8);
    f.payload[3] = (uint8_t)(offset >> 16);
    f.payload[4] = (uint8_t)(offset >> 24);
    f.length = 5;
    queue_frame(s, &f);
}

static void send_resume(bike_ble_session_t *s, uint16_t seq)
{
    bike_ble_frame_t f;
    bike_ble_frame_init(&f, BIKE_MSG_ROUTE_RESUME, seq, BIKE_BLE_FLAG_RESUME);
    f.payload[0] = (uint8_t)(s->route_id);
    f.payload[1] = (uint8_t)(s->route_id >> 8);
    f.payload[2] = (uint8_t)(s->route_id >> 16);
    f.payload[3] = (uint8_t)(s->route_id >> 24);
    f.payload[4] = (uint8_t)(s->route_got);
    f.payload[5] = (uint8_t)(s->route_got >> 8);
    f.payload[6] = (uint8_t)(s->route_got >> 16);
    f.payload[7] = (uint8_t)(s->route_got >> 24);
    f.length = 8;
    queue_frame(s, &f);
}

static void send_ctrl_ack(bike_ble_session_t *s, uint16_t seq, uint8_t cmd, uint8_t status)
{
    bike_ble_frame_t f;
    bike_ble_frame_init(&f, BIKE_MSG_CTRL_ACK, seq, 0);
    f.payload[0] = cmd;
    f.payload[1] = status;
    f.length = 2;
    queue_frame(s, &f);
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void handle_frame(bike_ble_session_t *s, const bike_ble_frame_t *f, uint32_t now_ms,
                         bike_gpx_track_t *route_out)
{
    s->last_activity_ms = now_ms;
    s->link_awake = true;

    switch (f->type) {
    case BIKE_MSG_ROUTE_BEGIN:
        if (f->length < 13) {
            send_ack(s, f->seq, BIKE_ACK_BAD_FRAME, 0);
            return;
        }
        {
            uint32_t id = rd_u32(f->payload);
            uint32_t size = rd_u32(f->payload + 4);
            uint32_t crc = rd_u32(f->payload + 8);
            uint8_t fmt = f->payload[12];
            if (size == 0 || size > BIKE_BLE_ROUTE_BUF) {
                send_ack(s, f->seq, BIKE_ACK_TOO_LARGE, 0);
                return;
            }
            if (s->transferring && s->route_id == id && s->route_size == size && s->route_crc == crc) {
                send_resume(s, f->seq);
                return;
            }
            s->route_id = id;
            s->route_size = size;
            s->route_crc = crc;
            s->route_fmt = fmt;
            s->route_got = 0;
            s->transferring = true;
            s->route_ready = false;
            send_ack(s, f->seq, BIKE_ACK_OK, 0);
        }
        break;

    case BIKE_MSG_ROUTE_CHUNK:
        if (!s->transferring || f->length < 4) {
            send_ack(s, f->seq, BIKE_ACK_BUSY, s->route_got);
            return;
        }
        {
            uint32_t offset = rd_u32(f->payload);
            uint32_t n = (uint32_t)f->length - 4;
            if (offset != s->route_got) {
                send_ack(s, f->seq, BIKE_ACK_BAD_OFFSET, s->route_got);
                return;
            }
            if (offset + n > s->route_size) {
                send_ack(s, f->seq, BIKE_ACK_TOO_LARGE, s->route_got);
                return;
            }
            memcpy(s->route_buf + offset, f->payload + 4, n);
            s->route_got += n;
            send_ack(s, f->seq, BIKE_ACK_OK, s->route_got);
        }
        break;

    case BIKE_MSG_ROUTE_END:
        if (!s->transferring || s->route_got != s->route_size) {
            send_ack(s, f->seq, BIKE_ACK_BAD_OFFSET, s->route_got);
            return;
        }
        if (bike_crc32(s->route_buf, s->route_size) != s->route_crc) {
            send_ack(s, f->seq, BIKE_ACK_CRC, s->route_got);
            s->transferring = false;
            return;
        }
        if (route_out) {
            bool ok = false;
            s->route_buf[s->route_size] = 0;
            if (s->route_fmt == BIKE_ROUTE_FMT_COMPACT) {
                ok = bike_gpx_parse_compact(s->route_buf, s->route_size, route_out);
            } else {
                ok = bike_gpx_parse((const char *)s->route_buf, s->route_size, route_out);
            }
            if (!ok) {
                send_ack(s, f->seq, BIKE_ACK_PARSE, s->route_got);
                s->transferring = false;
                return;
            }
        }
        s->route_ready = true;
        s->transferring = false;
        send_ack(s, f->seq, BIKE_ACK_OK, s->route_got);
        break;

    case BIKE_MSG_CTRL:
        if (f->length < 1) {
            send_ctrl_ack(s, f->seq, 0, BIKE_ACK_BAD_FRAME);
            return;
        }
        switch (f->payload[0]) {
        case BIKE_CTRL_START_NAV:
            s->request_start_nav = true;
            break;
        case BIKE_CTRL_STOP_NAV:
            s->request_stop_nav = true;
            break;
        case BIKE_CTRL_WAKE_LINK:
            bike_ble_session_wake(s, now_ms);
            break;
        case BIKE_CTRL_SLEEP_LINK:
            s->request_sleep = true;
            break;
        case BIKE_CTRL_START_RIDE:
            s->request_start_ride = true;
            break;
        case BIKE_CTRL_STOP_RIDE:
            s->request_stop_ride = true;
            break;
        case BIKE_CTRL_GET_STATUS:
            send_resume(s, f->seq);
            return;
        case BIKE_CTRL_SYNC_RIDE:
            s->request_sync_ride = true;
            break;
        case BIKE_CTRL_PAUSE_RIDE:
            s->request_pause_ride = true;
            break;
        case BIKE_CTRL_LAP:
            s->request_lap = true;
            break;
        default:
            send_ctrl_ack(s, f->seq, f->payload[0], BIKE_ACK_BAD_FRAME);
            return;
        }
        send_ctrl_ack(s, f->seq, f->payload[0], BIKE_ACK_OK);
        break;

    case BIKE_MSG_SETTINGS:
        if (f->length < 2) {
            send_ctrl_ack(s, f->seq, 0, BIKE_ACK_BAD_FRAME);
            return;
        }
        if (f->payload[0] == BIKE_SET_BACKLIGHT) {
            s->settings.backlight = f->payload[1];
        } else if (f->payload[0] == BIKE_SET_AUTOPAUSE) {
            s->settings.autopause = f->payload[1] ? 1 : 0;
        } else if (f->payload[0] == BIKE_SET_LANGUAGE) {
            s->settings.language = f->payload[1] ? 1 : 0;
            s->settings.language_set = 1;
        }
        send_ctrl_ack(s, f->seq, f->payload[0], BIKE_ACK_OK);
        break;

    case BIKE_MSG_FIELDS:
        if (f->length < 7) {
            send_ctrl_ack(s, f->seq, BIKE_MSG_FIELDS, BIKE_ACK_BAD_FRAME);
            return;
        }
        s->fields_layout = f->payload[0];
        memcpy(s->fields_slot, f->payload + 1, 6);
        s->request_fields = true;
        send_ctrl_ack(s, f->seq, BIKE_MSG_FIELDS, BIKE_ACK_OK);
        break;

    default:
        break;
    }
}

void bike_ble_session_init(bike_ble_session_t *s)
{
    memset(s, 0, sizeof(*s));
    bike_ble_reasm_init(&s->reasm);
    s->settings.backlight = 80;
}

void bike_ble_session_wake(bike_ble_session_t *s, uint32_t now_ms)
{
    s->link_awake = true;
    s->last_activity_ms = now_ms;
}

void bike_ble_session_sleep(bike_ble_session_t *s)
{
    s->link_awake = false;
    s->transferring = false;
}

void bike_ble_session_rx(bike_ble_session_t *s, const uint8_t *data, size_t len, uint32_t now_ms,
                         bike_gpx_track_t *route_out)
{
    size_t off = 0;
    while (off < len) {
        bike_ble_frame_t frame;
        /* Feed one byte at a time so leftover bytes after a complete frame stay in the stream. */
        if (bike_ble_reasm_push(&s->reasm, data + off, 1, &frame)) {
            handle_frame(s, &frame, now_ms, route_out);
        }
        off++;
    }
}

void bike_ble_session_notify_ride(bike_ble_session_t *s, const bike_ride_t *ride, uint8_t battery_pct,
                                  uint8_t gps_status, double lat_deg, double lon_deg, uint32_t now_ms)
{
    if (!s->link_awake || s->txq_count >= 5) {
        return;
    }
    bike_ble_frame_t f;
    bike_ble_frame_init(&f, BIKE_MSG_RIDE_DATA, s->tx_seq++, 0);
    uint16_t spd = (uint16_t)(ride->speed_kmh * 10.0f);
    uint32_t dist = (uint32_t)ride->distance_m;
    uint32_t ride_s = ride->active ? ((now_ms - ride->start_ms) / 1000) : 0;
    uint16_t elev = (uint16_t)ride->elev_gain_m;
    int32_t lat_e7 = (int32_t)(lat_deg * 1e7);
    int32_t lon_e7 = (int32_t)(lon_deg * 1e7);
    uint8_t *p = f.payload;
    p[0] = (uint8_t)spd;
    p[1] = (uint8_t)(spd >> 8);
    p[2] = (uint8_t)dist;
    p[3] = (uint8_t)(dist >> 8);
    p[4] = (uint8_t)(dist >> 16);
    p[5] = (uint8_t)(dist >> 24);
    p[6] = (uint8_t)ride_s;
    p[7] = (uint8_t)(ride_s >> 8);
    p[8] = (uint8_t)(ride_s >> 16);
    p[9] = (uint8_t)(ride_s >> 24);
    p[10] = (uint8_t)elev;
    p[11] = (uint8_t)(elev >> 8);
    p[12] = battery_pct;
    p[13] = gps_status;
    p[14] = (uint8_t)lat_e7;
    p[15] = (uint8_t)(lat_e7 >> 8);
    p[16] = (uint8_t)(lat_e7 >> 16);
    p[17] = (uint8_t)(lat_e7 >> 24);
    p[18] = (uint8_t)lon_e7;
    p[19] = (uint8_t)(lon_e7 >> 8);
    p[20] = (uint8_t)(lon_e7 >> 16);
    p[21] = (uint8_t)(lon_e7 >> 24);
    f.length = 22;
    queue_frame(s, &f);
}

void bike_ble_session_tick(bike_ble_session_t *s, uint32_t now_ms)
{
    if (s->request_sleep) {
        bike_ble_session_sleep(s);
        s->request_sleep = false;
        return;
    }
    if (s->link_awake && !s->transferring &&
        (now_ms - s->last_activity_ms) > BIKE_BLE_IDLE_SLEEP_MS) {
        bike_ble_session_sleep(s);
    }
}

bool bike_ble_session_pop_tx(bike_ble_session_t *s, uint8_t *out, size_t out_len, size_t *written)
{
    if (s->txq_count == 0 || s->txq_len[s->txq_head] > out_len) {
        return false;
    }
    size_t n = s->txq_len[s->txq_head];
    memcpy(out, s->txq[s->txq_head], n);
    *written = n;
    s->txq_head = (uint8_t)((s->txq_head + 1) % 6);
    s->txq_count--;
    return true;
}
