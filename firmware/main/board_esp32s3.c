#include "bike_board.h"
#include "ble_nimble.h"
#include "board_pins.h"

#include "bike_gps.h"
#include "bike_gpx.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "driver/sdmmc_host.h"
#include "driver/uart.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "sdmmc_cmd.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const char *TAG = "board";

static bike_gps_nmea_src_t nmea_src;
static bike_gps_fix_t last_fix;
static bool have_fix;
static adc_oneshot_unit_handle_t adc;
static i2c_master_bus_handle_t touch_bus;
static i2c_master_dev_handle_t touch_dev;
static uint8_t touch_addr;
static FILE *ride_fp;
static char last_ride[64];
EXT_RAM_BSS_ATTR static char gpx_buf[96 * 1024];

static lv_display_t *disp;
static lv_indev_t *indev;
static esp_lcd_panel_handle_t panel;
static uint8_t *buf1;
static uint8_t *buf2;

uint32_t bike_board_millis(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void bike_board_delay_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static void gnss_init(void)
{
    uart_config_t cfg = {
        .baud_rate = GNSS_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    uart_driver_install(GNSS_UART, 2048, 0, 0, NULL, 0);
    uart_param_config(GNSS_UART, &cfg);
    uart_set_pin(GNSS_UART, PIN_GNSS_TX, PIN_GNSS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    bike_gps_nmea_init(&nmea_src);
}

bool bike_board_gps_poll(bike_gps_fix_t *fix)
{
    uint8_t b;
    bool updated = false;
    while (uart_read_bytes(GNSS_UART, &b, 1, 0) == 1) {
        bike_gps_fix_t tmp;
        if (bike_gps_nmea_feed_byte(&nmea_src, (char)b, bike_board_millis(), &tmp)) {
            last_fix = tmp;
            have_fix = true;
            updated = true;
        }
    }
    if (updated || have_fix) {
        *fix = last_fix;
        return updated;
    }
    return false;
}

float bike_board_battery_percent(void)
{
    int raw = 0;
    if (adc == NULL || adc_oneshot_read(adc, ADC_CHANNEL_7, &raw) != ESP_OK) {
        return 0;
    }
    /* Waveshare demo scales the ADC pin by 3. Approximate 3.30-4.20 V as 0-100%. */
    float v = (raw / 4095.0f) * 3.3f * 3.0f;
    float pct = (v - 3.30f) / (4.20f - 3.30f) * 100.0f;
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    return pct;
}

bool bike_board_battery_charging(void)
{
    return false;
}

int bike_board_battery_mv(void)
{
    int raw = 0;
    if (adc == NULL || adc_oneshot_read(adc, ADC_CHANNEL_7, &raw) != ESP_OK) {
        return 0;
    }
    float v = (raw / 4095.0f) * 3.3f * 3.0f;
    return (int)(v * 1000.0f + 0.5f);
}

bool bike_board_battery_module_attached(void)
{
    /* The extra 3000 mAh module has no detect pin on this board yet. */
    return false;
}

bool bike_board_button_prev(void)
{
    return gpio_get_level(PIN_BOOT) == 0;
}

bool bike_board_button_next(void)
{
    return false;
}

bool bike_board_button_wake_link(void)
{
    return gpio_get_level(PIN_PWR_KEY) == 0;
}

void bike_board_clock(int *hour, int *minute, int *second)
{
    *hour = 0;
    *minute = 0;
    *second = 0;
}

static void sd_init(void)
{
    esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false,
        .max_files = 6,
        .allocation_unit_size = 16 * 1024,
    };
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = PIN_SD_CLK;
    slot.cmd = PIN_SD_CMD;
    slot.d0 = PIN_SD_D0;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    gpio_set_direction(PIN_SD_CS, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_SD_CS, 1);
    sdmmc_card_t *card = NULL;
    esp_err_t err = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mount, &card);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "SD mount failed: %s", esp_err_to_name(err));
    }
}

bool bike_board_load_route(bike_gpx_track_t *track)
{
    FILE *f = fopen("/sdcard/route.gpx", "rb");
    if (f == NULL) {
        f = fopen("/sdcard/aarhus.gpx", "rb");
    }
    if (f == NULL) {
        return false;
    }
    size_t n = fread(gpx_buf, 1, sizeof(gpx_buf) - 1, f);
    fclose(f);
    gpx_buf[n] = 0;
    return bike_gpx_parse(gpx_buf, n, track);
}

bool bike_board_roads_read(uint8_t *buf, size_t buf_len, size_t *got)
{
    FILE *f = fopen("/sdcard/roads.txt", "rb");
    if (f == NULL) {
        return false;
    }
    *got = fread(buf, 1, buf_len, f);
    fclose(f);
    return *got > 0;
}

bool bike_board_map_read(uint8_t *buf, size_t buf_len, size_t *got)
{
    FILE *f = fopen("/sdcard/aarhus.vmap", "rb");
    if (f == NULL) {
        return false;
    }
    *got = fread(buf, 1, buf_len, f);
    fclose(f);
    return *got > 12;
}

bool bike_board_tile_read(int z, int x, int y, uint8_t *buf, size_t buf_len, size_t *got)
{
    char path[96];
    snprintf(path, sizeof(path), "/sdcard/tiles/%d/%d/%d.png", z, x, y);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    *got = fread(buf, 1, buf_len, f);
    int extra = fgetc(f);
    fclose(f);
    return *got > 0 && extra == EOF;
}

bool bike_board_ride_open(const char *filename)
{
    mkdir("/sdcard/rides", 0775);
    char path[96];
    snprintf(path, sizeof(path), "/sdcard/rides/%s", filename);
    ride_fp = fopen(path, "wb");
    strncpy(last_ride, filename, sizeof(last_ride) - 1);
    return ride_fp != NULL;
}

bool bike_board_ride_write(const char *data, size_t len)
{
    if (ride_fp == NULL) {
        return false;
    }
    return fwrite(data, 1, len, ride_fp) == len;
}

void bike_board_ride_close(void)
{
    if (ride_fp) {
        fclose(ride_fp);
        ride_fp = NULL;
    }
}

bool bike_board_ride_read(const char *filename, uint8_t *buf, size_t buf_len, size_t *got)
{
    char path[96];
    snprintf(path, sizeof(path), "/sdcard/rides/%s", filename);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    *got = fread(buf, 1, buf_len, f);
    fclose(f);
    return true;
}

bool bike_board_ride_size(const char *filename, size_t *size)
{
    char path[96];
    snprintf(path, sizeof(path), "/sdcard/rides/%s", filename);
    struct stat st;
    if (stat(path, &st) != 0) {
        return false;
    }
    *size = (size_t)st.st_size;
    return true;
}

bool bike_board_ride_read_at(const char *filename, size_t offset, uint8_t *buf, size_t len, size_t *got)
{
    char path[96];
    snprintf(path, sizeof(path), "/sdcard/rides/%s", filename);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    if (fseek(f, (long)offset, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    *got = fread(buf, 1, len, f);
    fclose(f);
    return true;
}

const char *bike_board_last_ride_name(void)
{
    return last_ride;
}

uint32_t bike_board_unix_time(void)
{
    return 0;
}

bool bike_board_link_has_client(void)
{
    return ble_nimble_is_awake();
}

bool bike_board_config_load(uint8_t *buf, size_t buf_len, size_t *got)
{
    nvs_handle_t h;
    if (nvs_open("wayfinder", NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    size_t n = buf_len;
    esp_err_t err = nvs_get_blob(h, "ui", buf, &n);
    nvs_close(h);
    if (err != ESP_OK) {
        return false;
    }
    *got = n;
    return n > 0;
}

bool bike_board_config_save(const uint8_t *buf, size_t len)
{
    nvs_handle_t h;
    if (nvs_open("wayfinder", NVS_READWRITE, &h) != ESP_OK) {
        return false;
    }
    esp_err_t err = nvs_set_blob(h, "ui", buf, len);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err == ESP_OK;
}

void bike_board_set_backlight(uint8_t percent)
{
    if (percent > 100) {
        percent = 100;
    }
    uint32_t duty = (8191u * percent) / 100u;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static bool g_power_save;

static void gnss_write_sentence(const char *body)
{
    char line[48];
    uint8_t cs = 0;
    for (const char *p = body; *p; p++) {
        cs ^= (uint8_t)*p;
    }
    int n = snprintf(line, sizeof(line), "$%s*%02X\r\n", body, cs);
    if (n > 0) {
        uart_write_bytes(GNSS_UART, line, n);
    }
}

static bool g_cpu_save;
static bool g_gps_save;
static uint16_t g_gps_interval_ms = 200;
static bool g_wifi_off;
static bool g_wifi_syncing;

static void gnss_write_ubx(uint8_t cls, uint8_t id, const uint8_t *payload, uint8_t len)
{
    uint8_t frame[32];
    if (len > 24) {
        return;
    }
    frame[0] = 0xB5;
    frame[1] = 0x62;
    frame[2] = cls;
    frame[3] = id;
    frame[4] = len;
    frame[5] = 0;
    memcpy(frame + 6, payload, len);
    uint8_t ck_a = 0;
    uint8_t ck_b = 0;
    for (int i = 2; i < 6 + len; i++) {
        ck_a = (uint8_t)(ck_a + frame[i]);
        ck_b = (uint8_t)(ck_b + ck_a);
    }
    frame[6 + len] = ck_a;
    frame[7 + len] = ck_b;
    uart_write_bytes(GNSS_UART, frame, 8 + len);
}

void bike_board_set_cpu_save(bool enable)
{
    if (g_cpu_save == enable) {
        return;
    }
    g_cpu_save = enable;
    esp_pm_config_t pm = {
        .max_freq_mhz = enable ? 80 : 240,
        .min_freq_mhz = enable ? 40 : 160,
        .light_sleep_enable = enable,
    };
    esp_err_t pm_err = esp_pm_configure(&pm);
    if (pm_err != ESP_OK) {
        ESP_LOGW(TAG, "esp_pm_configure failed: %s", esp_err_to_name(pm_err));
    }
    ble_nimble_set_power_save(enable);
}

void bike_board_set_gps_save(bool enable, uint16_t interval_ms)
{
    if (interval_ms < 200) {
        interval_ms = 200;
    }
    if (g_gps_save == enable && g_gps_interval_ms == interval_ms) {
        return;
    }
    g_gps_save = enable;
    g_gps_interval_ms = interval_ms;
    char body[24];
    snprintf(body, sizeof(body), "PCAS02,%u", (unsigned)interval_ms);
    gnss_write_sentence(body);
    /* u-blox: measurement period, and cyclic power-save while adaptive GPS is on. */
    uint8_t rate[6] = {(uint8_t)interval_ms, (uint8_t)(interval_ms >> 8), 1, 0, 1, 0};
    gnss_write_ubx(0x06, 0x08, rate, 6);
    uint8_t rxm[2] = {0, enable ? 1 : 0};
    gnss_write_ubx(0x06, 0x11, rxm, 2);
}

void bike_board_set_wifi_policy(bool wifi_off, bool syncing)
{
    g_wifi_off = wifi_off;
    g_wifi_syncing = syncing;
    if (wifi_off && !syncing) {
        esp_wifi_stop();
        return;
    }
    if (syncing) {
        /* Wi-Fi comes up only for a sync. BLE remains the normal ride link. */
        esp_wifi_start();
    }
}

void bike_board_set_power_save(bool enable)
{
    g_power_save = enable;
    bike_board_set_cpu_save(enable);
}

bool bike_board_power_save(void)
{
    return g_power_save;
}

void bike_board_sensors_poll(bike_sensor_sample_t *out)
{
    ble_nimble_sensors_poll(out);
}

void bike_board_sensors_scan(bool start)
{
    ble_nimble_sensors_scan(start);
}

void bike_board_link_set_awake(bool awake)
{
    ble_nimble_set_awake(awake);
}

bool bike_board_link_is_awake(void)
{
    return ble_nimble_is_awake();
}

bool bike_board_link_poll_rx(uint8_t *buf, size_t buf_len, size_t *got)
{
    return ble_nimble_poll_rx(buf, buf_len, got);
}

bool bike_board_link_send(const uint8_t *data, size_t len)
{
    return ble_nimble_send(data, len);
}

static bool flush_ready(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *edata, void *ctx)
{
    (void)io;
    (void)edata;
    lv_display_flush_ready((lv_display_t *)ctx);
    return false;
}

static void flush_cb(lv_display_t *d, const lv_area_t *area, uint8_t *px)
{
    int w = area->x2 - area->x1 + 1;
    int h = area->y2 - area->y1 + 1;
    lv_draw_sw_rgb565_swap(px, w * h);
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, px);
    (void)d;
}

static bool touch_read_xy(uint16_t *x, uint16_t *y)
{
    if (touch_dev == NULL) {
        return false;
    }
    uint8_t buf[8] = {0};
    if (touch_addr == TOUCH_ADDR_CST328) {
        uint8_t reg[2] = {0xD0, 0x00};
        if (i2c_master_transmit_receive(touch_dev, reg, 2, buf, 6, 50) != ESP_OK) {
            return false;
        }
        *x = (uint16_t)(((uint16_t)buf[1] << 4) | ((buf[3] & 0xF0) >> 4));
        *y = (uint16_t)(((uint16_t)buf[2] << 4) | (buf[3] & 0x0F));
        return (buf[0] & 0x0F) != 0 || true;
    }
    uint8_t reg[4] = {0xD0, 0x07, 0x00, 0x00};
    if (i2c_master_transmit_receive(touch_dev, reg, 4, buf, 8, 50) != ESP_OK) {
        return false;
    }
    *x = (uint16_t)(((buf[7] & 0x0F) << 8) + buf[4]);
    *y = (uint16_t)(((buf[7] & 0xF0) << 4) + buf[5]);
    return (buf[3] & 0x0F) != 0;
}

static void touch_cb(lv_indev_t *indev_drv, lv_indev_data_t *data)
{
    (void)indev_drv;
    uint16_t x = 0, y = 0;
    if (touch_read_xy(&x, &y) && x < LCD_H_RES && y < LCD_V_RES) {
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void touch_init(void)
{
    i2c_master_bus_config_t bus = {
        .i2c_port = I2C_NUM_1,
        .sda_io_num = PIN_TP_SDA,
        .scl_io_num = PIN_TP_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&bus, &touch_bus) != ESP_OK) {
        return;
    }
    gpio_set_direction(PIN_TP_RST, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_TP_RST, 0);
    bike_board_delay_ms(10);
    gpio_set_level(PIN_TP_RST, 1);
    bike_board_delay_ms(50);

    uint8_t addrs[] = {TOUCH_ADDR_CST328, TOUCH_ADDR_CST3530};
    for (int i = 0; i < 2; i++) {
        i2c_device_config_t dev = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addrs[i],
            .scl_speed_hz = 400000,
        };
        i2c_master_dev_handle_t h = NULL;
        if (i2c_master_bus_add_device(touch_bus, &dev, &h) == ESP_OK &&
            i2c_master_probe(touch_bus, addrs[i], 50) == ESP_OK) {
            touch_dev = h;
            touch_addr = addrs[i];
            ESP_LOGI(TAG, "touch at 0x%02x", touch_addr);
            return;
        }
    }
    ESP_LOGW(TAG, "no touch controller found");
}

static void lcd_init(void)
{
    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * 40 * 2,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = 80 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &io_cfg, &io));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer);
    ledc_channel_config_t ch = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 5000,
        .hpoint = 0,
    };
    ledc_channel_config(&ch);

    size_t buf_sz = LCD_H_RES * 40 * 2;
    buf1 = heap_caps_malloc(buf_sz, MALLOC_CAP_DMA);
    buf2 = heap_caps_malloc(buf_sz, MALLOC_CAP_DMA);
    disp = lv_display_create(LCD_H_RES, LCD_V_RES);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_buffers(disp, buf1, buf2, buf_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    const esp_lcd_panel_io_callbacks_t cbs = {.on_color_trans_done = flush_ready};
    esp_lcd_panel_io_register_event_callbacks(io, &cbs, disp);

    indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_cb);
}

static void tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(2);
}

void board_esp32s3_init(void)
{
    gpio_set_direction(PIN_PWR_HOLD, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_PWR_HOLD, 1);
    gpio_set_direction(PIN_PWR_KEY, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_BOOT, GPIO_MODE_INPUT);
    gpio_pullup_en(PIN_BOOT);

    adc_oneshot_unit_init_cfg_t adc_cfg = {.unit_id = ADC_UNIT_1};
    adc_oneshot_new_unit(&adc_cfg, &adc);
    adc_oneshot_chan_cfg_t chan = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    adc_oneshot_config_channel(adc, ADC_CHANNEL_7, &chan);

    gnss_init();
    sd_init();
    lv_init();
    lcd_init();
    touch_init();

    const esp_timer_create_args_t tick_args = {.callback = tick_cb, .name = "lv_tick"};
    esp_timer_handle_t tick;
    esp_timer_create(&tick_args, &tick);
    esp_timer_start_periodic(tick, 2000);

    ble_nimble_init();
}
