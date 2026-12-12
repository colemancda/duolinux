/*
 * duo-imu-probe.c — Qualcomm ADSP/SSC IMU discovery & live stream probe
 * for Retroid Pocket Duo Lite (SM6125) using libssc (QRTR/QMI Service 400).
 *
 * Usage:
 *   duo-imu-probe                # Probe all SSC sensors + 3s accel/gyro stream
 *   duo-imu-probe --list-only    # Probe sensor metadata only
 *   duo-imu-probe --stream 5     # Stream live accel+gyro for 5 seconds
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include <glib.h>
#include <glib-unix.h>
#include <libssc.h>
#include <libssc-sensor-magnetometer.h>

typedef struct {
    const char *label;
    uint64_t count;
    double first_ts;
    double last_ts;
    float last_x, last_y, last_z;
    int verbose;
} StreamStats;

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void print_sensor_info(const char *kind, SSCSensor *sensor) {
    guint64 uid_lo = 0, uid_hi = 0;
    gchar *name = NULL, *vendor = NULL, *dtype = NULL;
    gchar *stype = NULL, *avail = NULL, *rate = NULL;

    g_object_get(sensor,
        SSC_SENSOR_UID_LOW, &uid_lo,
        SSC_SENSOR_UID_HIGH, &uid_hi,
        SSC_SENSOR_NAME, &name,
        SSC_SENSOR_VENDOR, &vendor,
        SSC_SENSOR_DATA_TYPE, &dtype,
        SSC_SENSOR_STREAM_TYPE, &stype,
        SSC_SENSOR_AVAILABLE, &avail,
        SSC_SENSOR_SAMPLE_RATE, &rate,
        NULL);

    printf("[FOUND] %-14s name=%s vendor=%s type=%s stream=%s avail=%s rate=%s uid=0x%016llx%016llx\n",
           kind,
           name ? name : "?",
           vendor ? vendor : "?",
           dtype ? dtype : "?",
           stype ? stype : "?",
           avail ? avail : "?",
           rate ? rate : "?",
           (unsigned long long)uid_hi,
           (unsigned long long)uid_lo);

    g_free(name);
    g_free(vendor);
    g_free(dtype);
    g_free(stype);
    g_free(avail);
    g_free(rate);
}

static void on_accel(SSCSensorAccelerometer *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    StreamStats *st = (StreamStats *)ud;
    double t = now_sec();
    if (st->count == 0) st->first_ts = t;
    st->last_ts = t;
    st->count++;
    st->last_x = x; st->last_y = y; st->last_z = z;
    if (st->verbose && (st->count <= 5 || st->count % 50 == 0)) {
        printf("  [accel #%llu] X=%+8.4f Y=%+8.4f Z=%+8.4f m/s^2 (|a|=%.4f)\n",
               (unsigned long long)st->count, x, y, z, sqrtf(x*x + y*y + z*z));
        fflush(stdout);
    }
}

static void on_gyro(SSCSensorGyroscope *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    StreamStats *st = (StreamStats *)ud;
    double t = now_sec();
    if (st->count == 0) st->first_ts = t;
    st->last_ts = t;
    st->count++;
    st->last_x = x; st->last_y = y; st->last_z = z;
    if (st->verbose && (st->count <= 5 || st->count % 50 == 0)) {
        printf("  [gyro  #%llu] X=%+8.4f Y=%+8.4f Z=%+8.4f rad/s\n",
               (unsigned long long)st->count, x, y, z);
        fflush(stdout);
    }
}

static gboolean on_timeout(gpointer ud) {
    GMainLoop *loop = (GMainLoop *)ud;
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

static gboolean on_signal(gpointer ud) {
    GMainLoop *loop = (GMainLoop *)ud;
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(int argc, char **argv) {
    int list_only = 0;
    int stream_secs = 3;
    int verbose = 1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--list-only") == 0) {
            list_only = 1;
        } else if (strcmp(argv[i], "--stream") == 0 && i + 1 < argc) {
            stream_secs = atoi(argv[++i]);
            if (stream_secs < 1) stream_secs = 1;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            verbose = 0;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [--list-only] [--stream SECONDS] [--quiet]\n", argv[0]);
            return 0;
        }
    }

    printf("=== DuoLinux ADSP/SSC IMU Probe (libssc) ===\n");
    fflush(stdout);

    GError *err = NULL;
    int found_any = 0;

    SSCSensorAccelerometer *accel = ssc_sensor_accelerometer_new_sync(NULL, &err);
    if (accel) {
        print_sensor_info("accelerometer", SSC_SENSOR(accel));
        found_any++;
    } else {
        printf("[MISS ] accelerometer : %s\n", err ? err->message : "not found");
        g_clear_error(&err);
    }

    SSCSensorGyroscope *gyro = ssc_sensor_gyroscope_new_sync(NULL, &err);
    if (gyro) {
        print_sensor_info("gyroscope", SSC_SENSOR(gyro));
        found_any++;
    } else {
        printf("[MISS ] gyroscope     : %s\n", err ? err->message : "not found");
        g_clear_error(&err);
    }

    SSCSensorMagnetometer *mag = ssc_sensor_magnetometer_new_sync(NULL, &err);
    if (mag) {
        print_sensor_info("magnetometer", SSC_SENSOR(mag));
        found_any++;
        g_object_unref(mag);
    } else {
        printf("[MISS ] magnetometer  : %s\n", err ? err->message : "not found");
        g_clear_error(&err);
    }

    SSCSensorLight *light = ssc_sensor_light_new_sync(NULL, &err);
    if (light) {
        print_sensor_info("light", SSC_SENSOR(light));
        found_any++;
        g_object_unref(light);
    } else {
        printf("[MISS ] light         : %s\n", err ? err->message : "not found");
        g_clear_error(&err);
    }

    SSCSensorProximity *prox = ssc_sensor_proximity_new_sync(NULL, &err);
    if (prox) {
        print_sensor_info("proximity", SSC_SENSOR(prox));
        found_any++;
        g_object_unref(prox);
    } else {
        printf("[MISS ] proximity     : %s\n", err ? err->message : "not found");
        g_clear_error(&err);
    }

    fflush(stdout);

    if (list_only || (!accel && !gyro)) {
        if (accel) g_object_unref(accel);
        if (gyro) g_object_unref(gyro);
        return found_any > 0 ? 0 : 1;
    }

    StreamStats ast = { .label = "accel", .verbose = verbose };
    StreamStats gst = { .label = "gyro",  .verbose = verbose };

    int accel_open = 0, gyro_open = 0;
    if (accel) {
        g_signal_connect(accel, "measurement", G_CALLBACK(on_accel), &ast);
        if (ssc_sensor_accelerometer_open_sync(accel, NULL, &err)) {
            accel_open = 1;
        } else {
            fprintf(stderr, "WARN: failed to open accel: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }
    if (gyro) {
        g_signal_connect(gyro, "measurement", G_CALLBACK(on_gyro), &gst);
        if (ssc_sensor_gyroscope_open_sync(gyro, NULL, &err)) {
            gyro_open = 1;
        } else {
            fprintf(stderr, "WARN: failed to open gyro: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }

    if (accel_open || gyro_open) {
        printf("Streaming for %d seconds...\n", stream_secs);
        fflush(stdout);
        GMainLoop *loop = g_main_loop_new(NULL, FALSE);
        g_timeout_add_seconds((guint)stream_secs, on_timeout, loop);
        g_unix_signal_add(SIGINT, on_signal, loop);
        g_unix_signal_add(SIGTERM, on_signal, loop);
        g_main_loop_run(loop);
        g_main_loop_unref(loop);
    }

    if (accel_open) {
        ssc_sensor_accelerometer_close_sync(accel, NULL, &err);
        g_clear_error(&err);
    }
    if (gyro_open) {
        ssc_sensor_gyroscope_close_sync(gyro, NULL, &err);
        g_clear_error(&err);
    }
    if (accel) g_object_unref(accel);
    if (gyro) g_object_unref(gyro);

    double a_hz = (ast.count > 1 && ast.last_ts > ast.first_ts)
        ? (double)(ast.count - 1) / (ast.last_ts - ast.first_ts) : 0.0;
    double g_hz = (gst.count > 1 && gst.last_ts > gst.first_ts)
        ? (double)(gst.count - 1) / (gst.last_ts - gst.first_ts) : 0.0;

    printf("=== Stream Summary ===\n");
    printf("  accel: %llu samples (%.1f Hz), last=(%+.4f, %+.4f, %+.4f) m/s^2\n",
           (unsigned long long)ast.count, a_hz, ast.last_x, ast.last_y, ast.last_z);
    printf("  gyro : %llu samples (%.1f Hz), last=(%+.4f, %+.4f, %+.4f) rad/s\n",
           (unsigned long long)gst.count, g_hz, gst.last_x, gst.last_y, gst.last_z);
    return (ast.count > 0 || gst.count > 0) ? 0 : 2;
}
