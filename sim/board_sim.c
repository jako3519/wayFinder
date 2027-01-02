#include "board_sim.h"

#include "bike_board.h"
#include "bike_gps.h"
#include "bike_gpx.h"
#include "bike_nav.h"
#include "bike_ride.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define CLOSESOCK closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
#define CLOSESOCK close
#define INVALID_SOCKET (-1)
#endif

static char g_gpx_path[256] = "data/aarhus.gpx";
static char g_tiles_dir[256] = "tiles";
static char g_rides_dir[256] = "rides";
static double g_speed = 8.0;
static int g_tcp_port = 8765;

static bike_gpx_track_t g_play_track;
static bike_gpx_point_t g_play_pts[BIKE_GPX_MAX_POINTS];
static bike_gps_gpx_src_t g_play;
static char g_file_buf[512 * 1024];
static bool g_play_ready;
static bool g_autoplay;
static bool g_route_armed;
static bool g_demo_playing;

static uint32_t g_start_ticks;
static FILE *g_ride_fp;
static char g_last_ride[64];

static sock_t g_listen = INVALID_SOCKET;
static sock_t g_client = INVALID_SOCKET;
static bool g_link_awake;
static uint8_t g_rx[2048];
static size_t g_rx_len;

static bool g_key_prev, g_key_next, g_key_wake;
static bool g_quit;

static bike_sensor_sample_t g_fake;

void bike_sim_configure(const char *gpx_path, const char *tiles_dir, const char *rides_dir,
                        double speed_factor, int tcp_port)
{
    if (gpx_path) {
        strncpy(g_gpx_path, gpx_path, sizeof(g_gpx_path) - 1);
    }
    if (tiles_dir) {
        strncpy(g_tiles_dir, tiles_dir, sizeof(g_tiles_dir) - 1);
    }
    if (rides_dir) {
        strncpy(g_rides_dir, rides_dir, sizeof(g_rides_dir) - 1);
    }
    if (speed_factor > 0) {
        g_speed = speed_factor;
    }
    if (tcp_port > 0) {
        g_tcp_port = tcp_port;
    }
}

void bike_sim_set_autoplay(bool autoplay)
{
    g_autoplay = autoplay;
}

static void set_nonblock(sock_t s)
{
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
#else
    int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
#endif
}

static void tcp_start(void)
{
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    g_listen = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(g_listen, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)g_tcp_port);
    if (bind(g_listen, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(g_listen, 1) != 0) {
        fprintf(stderr, "TCP listen failed on port %d\n", g_tcp_port);
        CLOSESOCK(g_listen);
        g_listen = INVALID_SOCKET;
        return;
    }
    set_nonblock(g_listen);
    printf("TCP fallback listening on port %d (same framed BLE messages)\n", g_tcp_port);
}

static void tcp_poll(void)
{
    if (g_listen == INVALID_SOCKET) {
        return;
    }
    if (g_client == INVALID_SOCKET) {
        sock_t c = accept(g_listen, NULL, NULL);
        if (c != INVALID_SOCKET) {
            g_client = c;
            set_nonblock(g_client);
            g_link_awake = true;
            printf("Phone/client connected over TCP\n");
        }
    }
    if (g_client != INVALID_SOCKET && g_rx_len < sizeof(g_rx)) {
        int n = recv(g_client, (char *)g_rx + g_rx_len, (int)(sizeof(g_rx) - g_rx_len), 0);
        if (n > 0) {
            g_rx_len += (size_t)n;
        } else if (n == 0) {
            CLOSESOCK(g_client);
            g_client = INVALID_SOCKET;
            printf("TCP client disconnected\n");
        }
    }
}

uint32_t bike_board_millis(void)
{
    return SDL_GetTicks() - g_start_ticks;
}

void bike_board_delay_ms(uint32_t ms)
{
    SDL_Delay(ms);
}

bool bike_board_gps_poll(bike_gps_fix_t *fix)
{
    if (!g_play_ready) {
        return false;
    }
    return bike_gps_gpx_poll(&g_play, bike_board_millis(), fix);
}

float bike_board_battery_percent(void)
{
    const char *pct = getenv("BIKE_BATTERY_PCT");
    if (pct != NULL && pct[0] != '\0') {
        float v = (float)atof(pct);
        if (v < 0.0f) {
            v = 0.0f;
        }
        if (v > 100.0f) {
            v = 100.0f;
        }
        return v;
    }
    return 100.0f;
}

bool bike_board_battery_charging(void)
{
    return false;
}

int bike_board_battery_mv(void)
{
    float pct = bike_board_battery_percent();
    return (int)(3300.0f + pct * 9.0f + 0.5f);
}

bool bike_board_battery_module_attached(void)
{
    const char *mod = getenv("BIKE_BATTERY_MODULE");
    return mod != NULL && mod[0] == '1';
}

bool bike_board_button_prev(void)
{
    return g_key_prev;
}

bool bike_board_button_next(void)
{
    return g_key_next;
}

bool bike_board_button_wake_link(void)
{
    return g_key_wake;
}

void bike_board_clock(int *hour, int *minute, int *second)
{
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    *hour = tm->tm_hour;
    *minute = tm->tm_min;
    *second = tm->tm_sec;
}

bool bike_board_load_route(bike_gpx_track_t *track)
{
    if (!g_route_armed) {
        return false;
    }
    return bike_gpx_load_file(g_gpx_path, track, g_file_buf, sizeof(g_file_buf));
}

bool bike_board_roads_read(uint8_t *buf, size_t buf_len, size_t *got)
{
    FILE *f = fopen("data/roads.txt", "rb");
    if (f == NULL) {
        return false;
    }
    size_t n = fread(buf, 1, buf_len, f);
    fclose(f);
    *got = n;
    return n > 0;
}

bool bike_board_map_read(uint8_t *buf, size_t buf_len, size_t *got)
{
    FILE *f = fopen("data/aarhus.vmap", "rb");
    if (f == NULL) {
        return false;
    }
    size_t n = fread(buf, 1, buf_len, f);
    fclose(f);
    *got = n;
    return n > 12;
}

bool bike_board_tile_read(int z, int x, int y, uint8_t *buf, size_t buf_len, size_t *got)
{
    char path[320];
    snprintf(path, sizeof(path), "%s/%d/%d/%d.png", g_tiles_dir, z, x, y);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    size_t n = fread(buf, 1, buf_len, f);
    int extra = fgetc(f);
    fclose(f);
    *got = n;
    return n > 0 && extra == EOF;
}

bool bike_board_ride_open(const char *filename)
{
    char path[320];
#ifdef _WIN32
    mkdir(g_rides_dir);
#else
    mkdir(g_rides_dir, 0755);
#endif
    snprintf(path, sizeof(path), "%s/%s", g_rides_dir, filename);
    g_ride_fp = fopen(path, "wb");
    strncpy(g_last_ride, filename, sizeof(g_last_ride) - 1);
    return g_ride_fp != NULL;
}

bool bike_board_ride_write(const char *data, size_t len)
{
    if (g_ride_fp == NULL) {
        return false;
    }
    return fwrite(data, 1, len, g_ride_fp) == len;
}

void bike_board_ride_close(void)
{
    if (g_ride_fp) {
        fclose(g_ride_fp);
        g_ride_fp = NULL;
    }
}

bool bike_board_ride_read(const char *filename, uint8_t *buf, size_t buf_len, size_t *got)
{
    char path[320];
    snprintf(path, sizeof(path), "%s/%s", g_rides_dir, filename);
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
    char path[320];
    snprintf(path, sizeof(path), "%s/%s", g_rides_dir, filename);
    struct stat st;
    if (stat(path, &st) != 0) {
        return false;
    }
    *size = (size_t)st.st_size;
    return true;
}

bool bike_board_ride_read_at(const char *filename, size_t offset, uint8_t *buf, size_t len, size_t *got)
{
    char path[320];
    snprintf(path, sizeof(path), "%s/%s", g_rides_dir, filename);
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
    return g_last_ride;
}

uint32_t bike_board_unix_time(void)
{
    return (uint32_t)time(NULL);
}

bool bike_board_link_has_client(void)
{
    tcp_poll();
    return g_client != INVALID_SOCKET;
}

static bool g_power_save;

void bike_board_set_backlight(uint8_t percent)
{
    (void)percent;
}

static bool g_cpu_save;
static bool g_gps_save;
static uint16_t g_gps_interval_ms = 200;
static bool g_wifi_off;

void bike_board_set_cpu_save(bool enable)
{
    g_cpu_save = enable;
}

void bike_board_set_gps_save(bool enable, uint16_t interval_ms)
{
    g_gps_save = enable;
    g_gps_interval_ms = interval_ms;
}

void bike_board_set_wifi_policy(bool wifi_off, bool syncing)
{
    g_wifi_off = wifi_off;
    (void)syncing;
}

void bike_board_set_power_save(bool enable)
{
    g_power_save = enable;
    bike_board_set_cpu_save(enable);
}

bool bike_sim_cpu_save(void)
{
    return g_cpu_save;
}

bool bike_sim_wifi_off(void)
{
    return g_wifi_off;
}

uint16_t bike_sim_gps_interval_ms(void)
{
    return g_gps_save ? g_gps_interval_ms : 200;
}

bool bike_board_power_save(void)
{
    return g_power_save;
}

bool bike_board_config_load(uint8_t *buf, size_t buf_len, size_t *got)
{
    FILE *f = fopen("wayfinder.cfg", "rb");
    if (f == NULL) {
        return false;
    }
    *got = fread(buf, 1, buf_len, f);
    fclose(f);
    return *got > 0;
}

bool bike_board_config_save(const uint8_t *buf, size_t len)
{
    FILE *f = fopen("wayfinder.cfg", "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = fwrite(buf, 1, len, f) == len;
    fclose(f);
    return ok;
}

void bike_board_sensors_poll(bike_sensor_sample_t *out)
{
    uint32_t t = bike_board_millis() / 1000;
    g_fake.hr_present = true;
    g_fake.csc_present = true;
    g_fake.power_present = true;
    g_fake.heart_rate = (uint8_t)(128 + (t % 18));
    g_fake.cadence_rpm = (uint16_t)(78 + (t % 10));
    g_fake.power_w = (uint16_t)(160 + (t % 40));
    g_fake.wheel_kmh = 0;
    strncpy(g_fake.hr_name, "Sim HR", sizeof(g_fake.hr_name) - 1);
    strncpy(g_fake.csc_name, "Sim CSC", sizeof(g_fake.csc_name) - 1);
    strncpy(g_fake.power_name, "Sim PWR", sizeof(g_fake.power_name) - 1);
    *out = g_fake;
}

void bike_board_sensors_scan(bool start)
{
    g_fake.scanning = start;
}

void bike_board_link_set_awake(bool awake)
{
    g_link_awake = awake || g_client != INVALID_SOCKET;
}

bool bike_board_link_is_awake(void)
{
    return g_link_awake;
}

bool bike_board_link_poll_rx(uint8_t *buf, size_t buf_len, size_t *got)
{
    tcp_poll();
    if (g_rx_len == 0) {
        *got = 0;
        return false;
    }
    size_t n = g_rx_len < buf_len ? g_rx_len : buf_len;
    memcpy(buf, g_rx, n);
    memmove(g_rx, g_rx + n, g_rx_len - n);
    g_rx_len -= n;
    *got = n;
    return true;
}

bool bike_board_link_send(const uint8_t *data, size_t len)
{
    if (g_client == INVALID_SOCKET) {
        return false;
    }
    int n = send(g_client, (const char *)data, (int)len, 0);
    return n == (int)len;
}

void bike_sim_poll_keys(void)
{
    SDL_PumpEvents();
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    g_key_prev = k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A];
    g_key_next = k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D];
    g_key_wake = k[SDL_SCANCODE_B];
    if (k[SDL_SCANCODE_ESCAPE] || k[SDL_SCANCODE_Q]) {
        g_quit = true;
    }
    /* Leave mouse and window events on the queue for LVGL's SDL driver.
     * SDL_PollEvent would consume them here and make touch/swipes dead. */
    SDL_Event e;
    while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_QUIT, SDL_QUIT) > 0) {
        g_quit = true;
    }
}

bool bike_sim_should_quit(void)
{
    return g_quit;
}

void bike_sim_request_quit(void)
{
    g_quit = true;
}

bool bike_sim_demo_playing(void)
{
    return g_demo_playing;
}

void bike_sim_demo_toggle(bike_app_t *app)
{
    if (app == NULL) {
        return;
    }
    if (g_demo_playing) {
        g_demo_playing = false;
        g_play_ready = false;
        app->fix.speed_kmh = 0;
        app->ride.speed_kmh = 0;
        printf("Demo stopped\n");
        return;
    }

    strncpy(g_gpx_path, "data/aarhus.gpx", sizeof(g_gpx_path) - 1);
    g_gpx_path[sizeof(g_gpx_path) - 1] = '\0';
    bike_gpx_track_init(&g_play_track, g_play_pts, BIKE_GPX_MAX_POINTS);
    if (!bike_gpx_load_file(g_gpx_path, &g_play_track, g_file_buf, sizeof(g_file_buf))) {
        fprintf(stderr, "Demo could not load %s\n", g_gpx_path);
        return;
    }
    bike_gps_gpx_init(&g_play, &g_play_track, 8.0);
    bike_gps_gpx_start(&g_play, bike_board_millis());
    g_play_ready = true;
    g_demo_playing = true;
    g_route_armed = true;

    bike_gpx_track_init(&app->route, app->route_pts, BIKE_GPX_MAX_POINTS);
    if (bike_board_load_route(&app->route)) {
        bike_nav_set_route(&app->nav, &app->route);
        bike_nav_start(&app->nav);
    }
    memset(&app->fix, 0, sizeof(app->fix));
    bike_ride_start(&app->ride, bike_board_millis());
    if (app->rec.state == BIKE_REC_IDLE) {
        bike_app_toggle_record(app);
        /* toggle_record restarts the ride clock; keep demo stats running either way. */
        if (!app->ride.active) {
            bike_ride_start(&app->ride, bike_board_millis());
        }
    }
    app->screen = BIKE_SCREEN_RIDE;
    printf("Demo: Aarhus-tur at 8.0x (%zu points)\n", g_play_track.count);
}

void bike_sim_seek_seconds(double seconds)
{
    if (!g_play_ready || seconds <= 0) {
        return;
    }
    /* Playback time is wall time times the speed factor. Start in the past. */
    double factor = g_play.speed_factor > 0.1 ? g_play.speed_factor : 1.0;
    uint32_t back_ms = (uint32_t)((seconds / factor) * 1000.0);
    g_play.start_ms = bike_board_millis() - back_ms;
}

/* Called from main after SDL init. */
void bike_sim_board_start(void)
{
    g_start_ticks = SDL_GetTicks();
    g_play_ready = false;
    g_demo_playing = false;
    g_route_armed = g_autoplay;
    if (g_autoplay) {
        bike_gpx_track_init(&g_play_track, g_play_pts, BIKE_GPX_MAX_POINTS);
        g_play_ready = bike_gpx_load_file(g_gpx_path, &g_play_track, g_file_buf, sizeof(g_file_buf));
        if (g_play_ready) {
            bike_gps_gpx_init(&g_play, &g_play_track, g_speed);
            bike_gps_gpx_start(&g_play, 0);
            g_demo_playing = true;
            printf("GPX playback %s at %.1fx (%zu points)\n", g_gpx_path, g_speed, g_play_track.count);
        } else {
            fprintf(stderr, "Could not load GPX %s\n", g_gpx_path);
        }
    } else {
        printf("Simulator idle. Press Demo: Aarhus-tur to start the route.\n");
    }
    tcp_start();
}
