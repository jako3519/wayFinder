#include "ble_nimble.h"

#include "bike_ble_proto.h"
#include "bike_sensors.h"

#include "esp_log.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include <string.h>

static const char *TAG = "ble";

/* 6b1c0001-8f3a-4c2e-9d71-2a7e5b90c4f1 stored little-endian for NimBLE. */
#define UUID128(b15) BLE_UUID128_INIT(0xf1, 0xc4, 0x90, 0x5b, 0x7e, 0x2a, 0x71, 0x9d, \
                                      0x2e, 0x4c, 0x3a, 0x8f, (b15), 0x00, 0x1c, 0x6b)

#define MAX_SENSOR_LINKS 3
#define WHEEL_CIRC_MM 2105

static const ble_uuid128_t uuid_svc = UUID128(0x01);
static const ble_uuid128_t uuid_route_ctrl = UUID128(0x02);
static const ble_uuid128_t uuid_route_data = UUID128(0x03);
static const ble_uuid128_t uuid_route_stat = UUID128(0x04);
static const ble_uuid128_t uuid_ride = UUID128(0x05);
static const ble_uuid128_t uuid_dev_ctrl = UUID128(0x06);
static const ble_uuid128_t uuid_dev_info = UUID128(0x07);

static const uint16_t sensor_svc_uuid[BIKE_SENSOR_COUNT] = {0x180D, 0x1816, 0x1818};
static const uint16_t sensor_chr_uuid[BIKE_SENSOR_COUNT] = {0x2A37, 0x2A5B, 0x2A63};

typedef struct {
    bool used;
    uint16_t conn;
    ble_addr_t addr;
    char name[20];
    uint16_t svc_start[BIKE_SENSOR_COUNT];
    uint16_t svc_end[BIKE_SENSOR_COUNT];
    uint16_t val_handle[BIKE_SENSOR_COUNT];
    uint8_t kind;
    bool subscribing;
} sensor_link_t;

static uint16_t handle_route_stat;
static uint16_t handle_ride;
static uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE;
static bool awake;
static bool synced;

static uint8_t rx_buf[1024];
static size_t rx_len;

static bike_sensor_sample_t sensors;
static bool scanning;
static sensor_link_t links[MAX_SENSOR_LINKS];
static bool connecting_sensor;
static ble_addr_t pending_addr;
static char pending_name[20];

static int gap_event(struct ble_gap_event *event, void *arg);
static void start_advertising(void);
static void start_scan(void);

static bool uuid16_eq(const ble_uuid_t *uuid, uint16_t value)
{
    return uuid != NULL && uuid->type == BLE_UUID_TYPE_16 && BLE_UUID16(uuid)->value == value;
}

static sensor_link_t *link_by_conn(uint16_t conn)
{
    for (int i = 0; i < MAX_SENSOR_LINKS; i++) {
        if (links[i].used && links[i].conn == conn) {
            return &links[i];
        }
    }
    return NULL;
}

static bool addr_known(const ble_addr_t *addr)
{
    if (connecting_sensor && ble_addr_cmp(&pending_addr, addr) == 0) {
        return true;
    }
    for (int i = 0; i < MAX_SENSOR_LINKS; i++) {
        if (links[i].used && ble_addr_cmp(&links[i].addr, addr) == 0) {
            return true;
        }
    }
    return false;
}

static int free_link_slot(void)
{
    for (int i = 0; i < MAX_SENSOR_LINKS; i++) {
        if (!links[i].used) {
            return i;
        }
    }
    return -1;
}

static void copy_name(char *dst, size_t dst_len, const uint8_t *name, uint8_t name_len)
{
    size_t n = name_len;
    if (n >= dst_len) {
        n = dst_len - 1;
    }
    if (name != NULL && n > 0) {
        memcpy(dst, name, n);
        dst[n] = 0;
    } else {
        strncpy(dst, "Sensor", dst_len - 1);
        dst[dst_len - 1] = 0;
    }
}

static void mark_present(sensor_link_t *link, uint8_t kind)
{
    if (kind == BIKE_SENSOR_HR) {
        sensors.hr_present = true;
        strncpy(sensors.hr_name, link->name, sizeof(sensors.hr_name) - 1);
    } else if (kind == BIKE_SENSOR_CSC) {
        sensors.csc_present = true;
        strncpy(sensors.csc_name, link->name, sizeof(sensors.csc_name) - 1);
    } else if (kind == BIKE_SENSOR_POWER) {
        sensors.power_present = true;
        strncpy(sensors.power_name, link->name, sizeof(sensors.power_name) - 1);
    }
}

static void discover_next(sensor_link_t *link);

static int on_cccd_write(uint16_t conn_handle, const struct ble_gatt_error *error,
                         struct ble_gatt_attr *attr, void *arg)
{
    (void)conn_handle;
    (void)attr;
    sensor_link_t *link = arg;
    if (link == NULL || !link->used) {
        return 0;
    }
    if (error->status != 0) {
        ESP_LOGW(TAG, "sensor notify enable failed: %d", error->status);
    } else {
        mark_present(link, link->kind);
    }
    link->subscribing = false;
    link->kind++;
    discover_next(link);
    return 0;
}

static int on_dsc_disc(uint16_t conn, const struct ble_gatt_error *error,
                       uint16_t chr_val_handle, const struct ble_gatt_dsc *dsc, void *arg)
{
    (void)chr_val_handle;
    sensor_link_t *link = arg;
    if (link == NULL || !link->used) {
        return 0;
    }
    if (error->status == 0 && dsc != NULL && uuid16_eq(&dsc->uuid.u, 0x2902) && !link->subscribing) {
        uint8_t enable[2] = {0x01, 0x00};
        link->subscribing = true;
        int rc = ble_gattc_write_flat(conn, dsc->handle, enable, sizeof(enable), on_cccd_write, link);
        if (rc != 0) {
            ESP_LOGW(TAG, "cccd write start failed: %d", rc);
            link->subscribing = false;
        }
        return 0;
    }
    if (error->status == BLE_HS_EDONE && !link->subscribing) {
        /* No CCCD, or the notify write could not start. */
        link->kind++;
        discover_next(link);
    }
    return 0;
}

static int on_chr_disc(uint16_t conn, const struct ble_gatt_error *error,
                       const struct ble_gatt_chr *chr, void *arg)
{
    sensor_link_t *link = arg;
    if (link == NULL || !link->used) {
        return 0;
    }
    if (error->status == 0 && chr != NULL &&
        uuid16_eq(&chr->uuid.u, sensor_chr_uuid[link->kind])) {
        link->val_handle[link->kind] = chr->val_handle;
        return 0;
    }
    if (error->status == BLE_HS_EDONE) {
        uint16_t val = link->val_handle[link->kind];
        uint16_t end = link->svc_end[link->kind];
        if (val != 0 && val < end) {
            int rc = ble_gattc_disc_all_dscs(conn, val, end, on_dsc_disc, link);
            if (rc != 0) {
                link->kind++;
                discover_next(link);
            }
        } else {
            link->kind++;
            discover_next(link);
        }
    }
    return 0;
}

static void discover_next(sensor_link_t *link)
{
    while (link->kind < BIKE_SENSOR_COUNT && link->svc_start[link->kind] == 0) {
        link->kind++;
    }
    if (link->kind >= BIKE_SENSOR_COUNT) {
        ESP_LOGI(TAG, "sensor discovery done for %s", link->name);
        if (scanning && free_link_slot() >= 0) {
            start_scan();
        }
        return;
    }
    int rc = ble_gattc_disc_all_chrs(link->conn, link->svc_start[link->kind],
                                     link->svc_end[link->kind], on_chr_disc, link);
    if (rc != 0) {
        ESP_LOGW(TAG, "chr discovery failed: %d", rc);
        link->kind++;
        discover_next(link);
    }
}

static int on_svc_disc(uint16_t conn, const struct ble_gatt_error *error,
                       const struct ble_gatt_svc *service, void *arg)
{
    (void)conn;
    sensor_link_t *link = arg;
    if (link == NULL || !link->used) {
        return 0;
    }
    if (error->status == 0 && service != NULL) {
        for (int i = 0; i < BIKE_SENSOR_COUNT; i++) {
            if (uuid16_eq(&service->uuid.u, sensor_svc_uuid[i])) {
                link->svc_start[i] = service->start_handle;
                link->svc_end[i] = service->end_handle;
            }
        }
        return 0;
    }
    if (error->status == BLE_HS_EDONE) {
        link->kind = 0;
        discover_next(link);
    }
    return 0;
}

static int gatt_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;
    (void)attr;
    (void)arg;
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (rx_len + len <= sizeof(rx_buf)) {
            ble_hs_mbuf_to_flat(ctxt->om, rx_buf + rx_len, len, NULL);
            rx_len += len;
        }
        return 0;
    }
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        const char *info = "Wayfinder proto 1";
        os_mbuf_append(ctxt->om, info, strlen(info));
        return 0;
    }
    return 0;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc.u,
        .characteristics = (struct ble_gatt_chr_def[]){
            {.uuid = &uuid_route_ctrl.u, .access_cb = gatt_access,
             .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP},
            {.uuid = &uuid_route_data.u, .access_cb = gatt_access,
             .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP},
            {.uuid = &uuid_route_stat.u, .access_cb = gatt_access,
             .val_handle = &handle_route_stat,
             .flags = BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_READ},
            {.uuid = &uuid_ride.u, .access_cb = gatt_access, .val_handle = &handle_ride,
             .flags = BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_READ},
            {.uuid = &uuid_dev_ctrl.u, .access_cb = gatt_access,
             .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY},
            {.uuid = &uuid_dev_info.u, .access_cb = gatt_access, .flags = BLE_GATT_CHR_F_READ},
            {0},
        },
    },
    {0},
};

static void start_advertising(void)
{
    struct ble_gap_adv_params adv = {0};
    struct ble_hs_adv_fields fields = {0};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)"Wayfinder";
    fields.name_len = 9;
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);
    adv.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv.disc_mode = BLE_GAP_DISC_MODE_GEN;
    /* Low-duty advertising: 1.0-1.2 s interval. Units are 0.625 ms. */
    adv.itvl_min = 1600;
    adv.itvl_max = 1920;
    ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &adv, gap_event, NULL);
}

static void start_scan(void)
{
    if (!scanning || !synced || connecting_sensor || free_link_slot() < 0) {
        return;
    }
    struct ble_gap_disc_params p = {0};
    p.passive = 0;
    p.itvl = 160;
    p.window = 80;
    ble_gap_disc(BLE_OWN_ADDR_PUBLIC, BLE_HS_FOREVER, &p, gap_event, NULL);
}

static void handle_sensor_notify(uint16_t conn, uint16_t attr, struct os_mbuf *om)
{
    sensor_link_t *link = link_by_conn(conn);
    if (link == NULL) {
        return;
    }
    uint8_t tmp[32];
    uint16_t len = OS_MBUF_PKTLEN(om);
    if (len > sizeof(tmp)) {
        len = sizeof(tmp);
    }
    ble_hs_mbuf_to_flat(om, tmp, len, NULL);
    if (attr == link->val_handle[BIKE_SENSOR_HR]) {
        bike_sensors_parse_hr(&sensors, tmp, (uint8_t)len);
    } else if (attr == link->val_handle[BIKE_SENSOR_CSC]) {
        bike_sensors_parse_csc(&sensors, tmp, (uint8_t)len, WHEEL_CIRC_MM, 0);
    } else if (attr == link->val_handle[BIKE_SENSOR_POWER]) {
        bike_sensors_parse_power(&sensors, tmp, (uint8_t)len);
    }
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (connecting_sensor) {
            connecting_sensor = false;
            if (event->connect.status == 0) {
                int slot = free_link_slot();
                if (slot >= 0) {
                    sensor_link_t *link = &links[slot];
                    memset(link, 0, sizeof(*link));
                    link->used = true;
                    link->conn = event->connect.conn_handle;
                    link->addr = pending_addr;
                    strncpy(link->name, pending_name, sizeof(link->name) - 1);
                    ESP_LOGI(TAG, "sensor connected: %s", link->name);
                    ble_gattc_disc_all_svcs(link->conn, on_svc_disc, link);
                } else {
                    ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                }
            } else {
                ESP_LOGW(TAG, "sensor connect failed: %d", event->connect.status);
                start_scan();
            }
            if (awake && conn_handle == BLE_HS_CONN_HANDLE_NONE) {
                start_advertising();
            }
            return 0;
        }
        if (event->connect.status == 0) {
            conn_handle = event->connect.conn_handle;
            ESP_LOGI(TAG, "phone connected");
        } else if (awake) {
            start_advertising();
        }
        return 0;
    case BLE_GAP_EVENT_DISCONNECT: {
        uint16_t gone = event->disconnect.conn.conn_handle;
        if (gone == conn_handle) {
            conn_handle = BLE_HS_CONN_HANDLE_NONE;
            if (awake) {
                start_advertising();
            }
            return 0;
        }
        sensor_link_t *link = link_by_conn(gone);
        if (link != NULL) {
            ESP_LOGI(TAG, "sensor disconnected: %s", link->name);
            if (link->val_handle[BIKE_SENSOR_HR]) {
                sensors.hr_present = false;
            }
            if (link->val_handle[BIKE_SENSOR_CSC]) {
                sensors.csc_present = false;
            }
            if (link->val_handle[BIKE_SENSOR_POWER]) {
                sensors.power_present = false;
            }
            memset(link, 0, sizeof(*link));
            start_scan();
        }
        return 0;
    }
    case BLE_GAP_EVENT_DISC: {
        struct ble_hs_adv_fields fields;
        if (ble_hs_adv_parse_fields(&fields, event->disc.data, event->disc.length_data) != 0) {
            return 0;
        }
        if (addr_known(&event->disc.addr) || connecting_sensor || free_link_slot() < 0) {
            return 0;
        }
        for (int i = 0; i < fields.num_uuids16; i++) {
            uint16_t u = ble_uuid_u16(&fields.uuids16[i].u);
            if (u == 0x180D || u == 0x1816 || u == 0x1818) {
                pending_addr = event->disc.addr;
                copy_name(pending_name, sizeof(pending_name), fields.name, fields.name_len);
                connecting_sensor = true;
                ble_gap_disc_cancel();
                int rc = ble_gap_connect(BLE_OWN_ADDR_PUBLIC, &event->disc.addr, 30000, NULL,
                                         gap_event, NULL);
                if (rc != 0) {
                    connecting_sensor = false;
                    start_scan();
                }
                return 0;
            }
        }
        return 0;
    }
    case BLE_GAP_EVENT_NOTIFY_RX:
        handle_sensor_notify(event->notify_rx.conn_handle, event->notify_rx.attr_handle,
                             event->notify_rx.om);
        return 0;
    default:
        return 0;
    }
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    synced = true;
    if (awake) {
        start_advertising();
    }
    if (scanning) {
        start_scan();
    }
}

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void ble_nimble_init(void)
{
    bike_sensors_init(&sensors);
    memset(links, 0, sizeof(links));
    nimble_port_init();
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_gatts_count_cfg(gatt_svcs);
    ble_gatts_add_svcs(gatt_svcs);
    ble_svc_gap_device_name_set("Wayfinder");
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
}

void ble_nimble_set_awake(bool on)
{
    if (on == awake) {
        return;
    }
    awake = on;
    if (!synced) {
        return;
    }
    if (awake) {
        start_advertising();
        ESP_LOGI(TAG, "advertising");
    } else {
        ble_gap_adv_stop();
        if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
            ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        }
        ESP_LOGI(TAG, "radio idle");
    }
}

bool ble_nimble_is_awake(void)
{
    return awake;
}

bool ble_nimble_poll_rx(uint8_t *buf, size_t buf_len, size_t *got)
{
    if (rx_len == 0) {
        *got = 0;
        return false;
    }
    size_t n = rx_len < buf_len ? rx_len : buf_len;
    memcpy(buf, rx_buf, n);
    memmove(rx_buf, rx_buf + n, rx_len - n);
    rx_len -= n;
    *got = n;
    return true;
}

bool ble_nimble_send(const uint8_t *data, size_t len)
{
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE) {
        return false;
    }
    struct os_mbuf *om = ble_hs_mbuf_from_flat(data, len);
    if (om == NULL) {
        return false;
    }
    /* Ride data and route status share the same framed payload; notify both. */
    ble_gatts_notify_custom(conn_handle, handle_ride, om);
    om = ble_hs_mbuf_from_flat(data, len);
    if (om) {
        ble_gatts_notify_custom(conn_handle, handle_route_stat, om);
    }
    return true;
}

void ble_nimble_sensors_scan(bool start)
{
    scanning = start;
    sensors.scanning = start;
    if (!synced) {
        return;
    }
    if (start) {
        start_scan();
    } else {
        ble_gap_disc_cancel();
    }
}

void ble_nimble_sensors_poll(bike_sensor_sample_t *out)
{
    sensors.scanning = scanning;
    *out = sensors;
}

void ble_nimble_set_power_save(bool enable)
{
    struct ble_gap_upd_params params = {
        .itvl_min = enable ? 80 : 24,
        .itvl_max = enable ? 160 : 40,
        .latency = enable ? 4 : 0,
        .supervision_timeout = 400,
    };
    if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_update_params(conn_handle, &params);
    }
    for (int i = 0; i < MAX_SENSOR_LINKS; i++) {
        if (links[i].used) {
            ble_gap_update_params(links[i].conn, &params);
        }
    }
}
