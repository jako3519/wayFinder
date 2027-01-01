#include "bike_gpx.h"

#include "bike_geo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void bike_gpx_track_init(bike_gpx_track_t *track, bike_gpx_point_t *storage, size_t capacity)
{
    memset(track, 0, sizeof(*track));
    track->points = storage;
    track->capacity = capacity;
}

void bike_gpx_track_clear(bike_gpx_track_t *track)
{
    track->count = 0;
    track->name[0] = '\0';
}

static const char *skip_ws(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        p++;
    }
    return p;
}

static bool parse_attr(const char *tag, const char *tag_end, const char *name, double *out)
{
    size_t nlen = strlen(name);
    const char *p = tag;
    while (p + nlen + 2 < tag_end) {
        if ((p == tag || p[-1] == ' ' || p[-1] == '\t') && strncmp(p, name, nlen) == 0 &&
            (p[nlen] == '=')) {
            p += nlen + 1;
            if (p < tag_end && (*p == '"' || *p == '\'')) {
                char quote = *p++;
                char buf[32];
                size_t i = 0;
                while (p < tag_end && *p != quote && i + 1 < sizeof(buf)) {
                    buf[i++] = *p++;
                }
                buf[i] = '\0';
                *out = strtod(buf, NULL);
                return i > 0;
            }
        }
        p++;
    }
    return false;
}

static bool parse_iso_time(const char *s, const char *end, int64_t *unix_s)
{
    /* Accept YYYY-MM-DDTHH:MM:SS with optional fraction and Z. */
    int y, mo, d, h, mi, se;
    if (end - s < 19) {
        return false;
    }
    if (sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) {
        return false;
    }
    /* Days since Unix epoch, civil calendar (Howard Hinnant). */
    y -= mo <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + (int64_t)doe - 719468;
    *unix_s = days * 86400 + h * 3600 + mi * 60 + se;
    return true;
}

static const char *find_close(const char *p, const char *end, const char *close_tag)
{
    size_t n = strlen(close_tag);
    while (p + n <= end) {
        if (strncmp(p, close_tag, n) == 0) {
            return p;
        }
        p++;
    }
    return NULL;
}

static void copy_name(bike_gpx_track_t *track, const char *xml, size_t len)
{
    const char *end = xml + len;
    const char *p = xml;
    while (p < end) {
        const char *n = strstr(p, "<name>");
        if (n == NULL || n >= end) {
            return;
        }
        n += 6;
        const char *c = strstr(n, "</name>");
        if (c == NULL || c >= end) {
            return;
        }
        size_t L = (size_t)(c - n);
        if (L >= BIKE_GPX_MAX_NAME) {
            L = BIKE_GPX_MAX_NAME - 1;
        }
        memcpy(track->name, n, L);
        track->name[L] = '\0';
        return;
    }
}

bool bike_gpx_parse(const char *xml, size_t len, bike_gpx_track_t *track)
{
    if (xml == NULL || track == NULL || track->points == NULL) {
        return false;
    }
    bike_gpx_track_clear(track);
    copy_name(track, xml, len);

    const char *p = xml;
    const char *end = xml + len;
    while (p < end && track->count < track->capacity) {
        const char *trk = strstr(p, "<trkpt");
        const char *rte = strstr(p, "<rtept");
        const char *pt = NULL;
        if (trk && rte) {
            pt = (trk < rte) ? trk : rte;
        } else {
            pt = trk ? trk : rte;
        }
        if (pt == NULL || pt >= end) {
            break;
        }
        const char *tag_end = strchr(pt, '>');
        if (tag_end == NULL || tag_end >= end) {
            break;
        }
        double lat = 0, lon = 0;
        if (!parse_attr(pt, tag_end, "lat", &lat) || !parse_attr(pt, tag_end, "lon", &lon)) {
            p = tag_end + 1;
            continue;
        }
        bike_gpx_point_t *dst = &track->points[track->count];
        memset(dst, 0, sizeof(*dst));
        dst->lat_deg = lat;
        dst->lon_deg = lon;

        const char *body_end = tag_end + 1;
        if (tag_end > pt && tag_end[-1] != '/') {
            const char *close = find_close(tag_end + 1, end, pt[1] == 't' ? "</trkpt>" : "</rtept>");
            if (close) {
                body_end = close;
            }
        }
        const char *ele = strstr(tag_end, "<ele>");
        if (ele && ele < body_end) {
            dst->ele_m = (float)strtod(ele + 5, NULL);
            dst->has_ele = true;
        }
        const char *tm = strstr(tag_end, "<time>");
        if (tm && tm < body_end) {
            parse_iso_time(tm + 6, body_end, &dst->unix_s);
        }
        track->count++;
        p = body_end;
    }
    return track->count >= 2;
}

bool bike_gpx_load_file(const char *path, bike_gpx_track_t *track, char *file_buf, size_t file_buf_len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    size_t n = fread(file_buf, 1, file_buf_len - 1, f);
    fclose(f);
    file_buf[n] = '\0';
    return bike_gpx_parse(file_buf, n, track);
}

bool bike_gpx_parse_compact(const uint8_t *data, size_t len, bike_gpx_track_t *track)
{
    if (data == NULL || len < 2 || track == NULL) {
        return false;
    }
    uint16_t count = (uint16_t)(data[0] | (data[1] << 8));
    if (count < 2 || (size_t)2 + (size_t)count * 10 > len || count > track->capacity) {
        return false;
    }
    bike_gpx_track_clear(track);
    for (uint16_t i = 0; i < count; i++) {
        const uint8_t *p = data + 2 + (size_t)i * 10;
        int32_t lat_e7 = (int32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
        int32_t lon_e7 = (int32_t)(p[4] | (p[5] << 8) | (p[6] << 16) | (p[7] << 24));
        int16_t ele = (int16_t)(p[8] | (p[9] << 8));
        bike_gpx_point_t *dst = &track->points[i];
        dst->lat_deg = lat_e7 / 1e7;
        dst->lon_deg = lon_e7 / 1e7;
        dst->ele_m = (float)ele;
        dst->has_ele = true;
        dst->unix_s = 0;
    }
    track->count = count;
    return true;
}

size_t bike_gpx_write_compact(const bike_gpx_track_t *track, uint8_t *out, size_t out_len)
{
    if (track == NULL || out == NULL || track->count > 65535) {
        return 0;
    }
    size_t need = 2 + track->count * 10;
    if (need > out_len) {
        return 0;
    }
    out[0] = (uint8_t)(track->count & 0xff);
    out[1] = (uint8_t)((track->count >> 8) & 0xff);
    for (size_t i = 0; i < track->count; i++) {
        int32_t lat_e7 = (int32_t)(track->points[i].lat_deg * 1e7);
        int32_t lon_e7 = (int32_t)(track->points[i].lon_deg * 1e7);
        int16_t ele = (int16_t)track->points[i].ele_m;
        uint8_t *p = out + 2 + i * 10;
        p[0] = (uint8_t)(lat_e7);
        p[1] = (uint8_t)(lat_e7 >> 8);
        p[2] = (uint8_t)(lat_e7 >> 16);
        p[3] = (uint8_t)(lat_e7 >> 24);
        p[4] = (uint8_t)(lon_e7);
        p[5] = (uint8_t)(lon_e7 >> 8);
        p[6] = (uint8_t)(lon_e7 >> 16);
        p[7] = (uint8_t)(lon_e7 >> 24);
        p[8] = (uint8_t)(ele);
        p[9] = (uint8_t)(ele >> 8);
    }
    return need;
}

double bike_gpx_length_m(const bike_gpx_track_t *track)
{
    double sum = 0;
    if (track == NULL || track->count < 2) {
        return 0;
    }
    for (size_t i = 1; i < track->count; i++) {
        sum += bike_haversine_m(track->points[i - 1].lat_deg, track->points[i - 1].lon_deg,
                                track->points[i].lat_deg, track->points[i].lon_deg);
    }
    return sum;
}
