#include "bike_record.h"

#include "bike_board.h"

#include <stdio.h>
#include <string.h>

static void write_str(const char *s)
{
    bike_board_ride_write(s, strlen(s));
}

void bike_record_init(bike_record_t *rec)
{
    memset(rec, 0, sizeof(*rec));
}

bool bike_record_start(bike_record_t *rec, uint32_t unix_s)
{
    char name[64];
    snprintf(name, sizeof(name), "ride-%lu.gpx", (unsigned long)unix_s);
    if (!bike_board_ride_open(name)) {
        return false;
    }
    rec->state = BIKE_REC_RECORDING;
    rec->points = 0;
    rec->laps = 0;
    rec->started_unix = unix_s;
    strncpy(rec->path, name, sizeof(rec->path) - 1);
    write_str("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
              "<gpx version=\"1.1\" creator=\"JakobBikeComputer\" "
              "xmlns=\"http://www.topografix.com/GPX/1/1\" "
              "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\">\n"
              "  <trk><name>Ride</name><trkseg>\n");
    return true;
}

void bike_record_pause(bike_record_t *rec)
{
    if (rec->state == BIKE_REC_RECORDING) {
        rec->state = BIKE_REC_PAUSED;
    }
}

void bike_record_resume(bike_record_t *rec)
{
    if (rec->state == BIKE_REC_PAUSED) {
        rec->state = BIKE_REC_RECORDING;
    }
}

bool bike_record_lap(bike_record_t *rec)
{
    if (rec->state == BIKE_REC_IDLE) {
        return false;
    }
    rec->laps++;
    char line[64];
    snprintf(line, sizeof(line), "      <!-- lap %lu -->\n", (unsigned long)rec->laps);
    write_str(line);
    return true;
}

bool bike_record_stop(bike_record_t *rec)
{
    if (rec->state == BIKE_REC_IDLE) {
        return false;
    }
    write_str("    </trkseg></trk>\n</gpx>\n");
    bike_board_ride_close();
    rec->state = BIKE_REC_IDLE;
    return true;
}

void bike_record_point(bike_record_t *rec, const bike_gps_fix_t *fix, const bike_sensor_sample_t *sens,
                       int year, int month, int day)
{
    if (rec->state != BIKE_REC_RECORDING || fix == NULL || !fix->has_fix) {
        return;
    }
    char line[256];
    int n = snprintf(line, sizeof(line),
                     "      <trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele>"
                     "<time>%04d-%02d-%02dT%02d:%02d:%02dZ</time>",
                     fix->lat_deg, fix->lon_deg, fix->altitude_m, year, month, day, fix->hour,
                     fix->minute, fix->second);
    if (n < 0) {
        return;
    }
    write_str(line);
    if (sens && (sens->hr_present || sens->csc_present || sens->power_present)) {
        char ext[220];
        snprintf(ext, sizeof(ext),
                 "<extensions><gpxtpx:TrackPointExtension>"
                 "<gpxtpx:hr>%u</gpxtpx:hr><gpxtpx:cad>%u</gpxtpx:cad>"
                 "</gpxtpx:TrackPointExtension><power>%u</power></extensions>",
                 sens->heart_rate, sens->cadence_rpm, sens->power_w);
        write_str(ext);
    }
    write_str("</trkpt>\n");
    rec->points++;
}
