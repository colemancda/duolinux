/*
 * duo-imu-bridge.c — Lightweight Qualcomm ADSP/SSC -> Linux uinput evdev
 * 6-axis IMU daemon for Retroid Pocket Duo Lite (SM6125).
 *
 * Bridges libssc (QRTR/QMI Service 400) accelerometer & gyroscope measurements
 * onto a standard Linux INPUT_PROP_ACCELEROMETER evdev motion device:
 *   - ABS_X / ABS_Y / ABS_Z   : acceleration, resolution = 8192 units/g (+/- 4g)
 *   - ABS_RX / ABS_RY / ABS_RZ: angular rate, resolution = 1024 units/(deg/s) (+/- 2000 deg/s)
 *   - MSC_TIMESTAMP           : monotonic microsecond timestamp
 *
 * Event-driven via GLib GMainLoop over QRTR sockets (zero polling overhead).
 * Cleanly closes SSC sensor subscriptions and destroys uinput on SIGINT/SIGTERM.
 *
 * Usage:
 *   duo-imu-bridge [--name "Retroid Pocket Duo Lite IMU"]
 *                  [--accel-map "+x,+y,+z"] [--gyro-map "+x,+y,+z"]
 *                  [--verbose]
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <linux/uinput.h>

#include <glib.h>
#include <glib-unix.h>
#include <libssc.h>

#define GRAVITY_MS2        9.80665f
#define ACCEL_RES_PER_G    8192       /* 8192 LSB/g, range [-32768..32767] (+/- 4g) */
#define ACCEL_MIN          (-32768)
#define ACCEL_MAX          (32767)

#define RAD_TO_DEG         57.29577951308232f
#define GYRO_RES_PER_DPS   1024       /* 1024 LSB/(deg/s), range +/- 2048 deg/s */
#define GYRO_MIN           (-2097152)
#define GYRO_MAX           (2097152)

typedef struct {
    int idx[3];   /* source axis index 0..2 */
    float sign[3];
} AxisMap;

typedef struct {
    int ufd;
    AxisMap accel_map;
    AxisMap gyro_map;
    int verbose;
    uint64_t accel_cnt;
    uint64_t gyro_cnt;
    GMainLoop *loop;
} BridgeCtx;

static int parse_axis_map(const char *spec, AxisMap *m) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", spec);
    char *save = NULL;
    for (int i = 0; i < 3; i++) {
        char *tok = strtok_r(i == 0 ? buf : NULL, ",", &save);
        if (!tok) return -1;
        float s = 1.0f;
        if (*tok == '+') { s = 1.0f; tok++; }
        else if (*tok == '-') { s = -1.0f; tok++; }
        if (tok[0] == 'x' || tok[0] == 'X') m->idx[i] = 0;
        else if (tok[0] == 'y' || tok[0] == 'Y') m->idx[i] = 1;
        else if (tok[0] == 'z' || tok[0] == 'Z') m->idx[i] = 2;
        else return -1;
        m->sign[i] = s;
    }
    return 0;
}

static inline int32_t clamp_i32(long v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int32_t)v;
}

static uint32_t monotonic_us32(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t us = (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
    return (uint32_t)(us & 0xFFFFFFFFULL);
}

static int setup_abs(int fd, uint16_t code, int32_t minv, int32_t maxv, int32_t res) {
    struct uinput_abs_setup abs;
    memset(&abs, 0, sizeof(abs));
    abs.code = code;
    abs.absinfo.minimum = minv;
    abs.absinfo.maximum = maxv;
    abs.absinfo.resolution = res;
    if (ioctl(fd, UI_SET_ABSBIT, code) < 0) return -1;
    if (ioctl(fd, UI_ABS_SETUP, &abs) < 0) return -1;
    return 0;
}

static int create_uinput_imu(const char *dev_name, int has_accel, int has_gyro) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("open(/dev/uinput)");
        return -1;
    }

    if (ioctl(fd, UI_SET_EVBIT, EV_ABS) < 0 ||
        ioctl(fd, UI_SET_EVBIT, EV_MSC) < 0 ||
        ioctl(fd, UI_SET_MSCBIT, MSC_TIMESTAMP) < 0 ||
        ioctl(fd, UI_SET_PROPBIT, INPUT_PROP_ACCELEROMETER) < 0) {
        perror("ioctl(UI_SET_*BIT)");
        close(fd);
        return -1;
    }

    if (has_accel) {
        if (setup_abs(fd, ABS_X, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0 ||
            setup_abs(fd, ABS_Y, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0 ||
            setup_abs(fd, ABS_Z, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0) {
            perror("setup_abs(accel)");
            close(fd);
            return -1;
        }
    }
    if (has_gyro) {
        if (setup_abs(fd, ABS_RX, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0 ||
            setup_abs(fd, ABS_RY, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0 ||
            setup_abs(fd, ABS_RZ, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0) {
            perror("setup_abs(gyro)");
            close(fd);
            return -1;
        }
    }

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_VIRTUAL;
    usetup.id.vendor  = 0x2026; /* DuoLinux virtual IMU */
    usetup.id.product = 0x6125; /* SM6125 */
    usetup.id.version = 0x0001;
    snprintf(usetup.name, sizeof(usetup.name), "%s", dev_name);

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("ioctl(UI_DEV_SETUP/CREATE)");
        close(fd);
        return -1;
    }
    return fd;
}

static void emit_vec3(int fd, uint16_t c0, uint16_t c1, uint16_t c2,
                      int32_t v0, int32_t v1, int32_t v2) {
    struct input_event ev[5];
    memset(ev, 0, sizeof(ev));
    ev[0].type = EV_ABS; ev[0].code = c0; ev[0].value = v0;
    ev[1].type = EV_ABS; ev[1].code = c1; ev[1].value = v1;
    ev[2].type = EV_ABS; ev[2].code = c2; ev[2].value = v2;
    ev[3].type = EV_MSC; ev[3].code = MSC_TIMESTAMP; ev[3].value = (int32_t)monotonic_us32();
    ev[4].type = EV_SYN; ev[4].code = SYN_REPORT; ev[4].value = 0;
    ssize_t n = write(fd, ev, sizeof(ev));
    (void)n;
}

static void on_accel_cb(SSCSensorAccelerometer *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    BridgeCtx *ctx = (BridgeCtx *)ud;
    float raw[3] = { x, y, z };
    int32_t out[3];
    for (int i = 0; i < 3; i++) {
        float g_val = (raw[ctx->accel_map.idx[i]] * ctx->accel_map.sign[i]) / GRAVITY_MS2;
        out[i] = clamp_i32(lroundf(g_val * (float)ACCEL_RES_PER_G), ACCEL_MIN, ACCEL_MAX);
    }
    emit_vec3(ctx->ufd, ABS_X, ABS_Y, ABS_Z, out[0], out[1], out[2]);
    ctx->accel_cnt++;
    if (ctx->verbose && (ctx->accel_cnt % 100 == 1)) {
        fprintf(stderr, "[duo-imu-bridge] accel #%llu raw=(%.3f,%.3f,%.3f) abs=(%d,%d,%d)\n",
                (unsigned long long)ctx->accel_cnt, x, y, z, out[0], out[1], out[2]);
    }
}

static void on_gyro_cb(SSCSensorGyroscope *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    BridgeCtx *ctx = (BridgeCtx *)ud;
    float raw[3] = { x, y, z };
    int32_t out[3];
    for (int i = 0; i < 3; i++) {
        float dps = (raw[ctx->gyro_map.idx[i]] * ctx->gyro_map.sign[i]) * RAD_TO_DEG;
        out[i] = clamp_i32(lroundf(dps * (float)GYRO_RES_PER_DPS), GYRO_MIN, GYRO_MAX);
    }
    emit_vec3(ctx->ufd, ABS_RX, ABS_RY, ABS_RZ, out[0], out[1], out[2]);
    ctx->gyro_cnt++;
    if (ctx->verbose && (ctx->gyro_cnt % 100 == 1)) {
        fprintf(stderr, "[duo-imu-bridge] gyro  #%llu raw=(%.3f,%.3f,%.3f) abs=(%d,%d,%d)\n",
                (unsigned long long)ctx->gyro_cnt, x, y, z, out[0], out[1], out[2]);
    }
}

static gboolean on_stop_signal(gpointer ud) {
    BridgeCtx *ctx = (BridgeCtx *)ud;
    if (ctx->loop) g_main_loop_quit(ctx->loop);
    return G_SOURCE_REMOVE;
}

int main(int argc, char **argv) {
    const char *dev_name = "Retroid Pocket Duo Lite IMU";
    const char *accel_spec = "+x,+y,+z";
    const char *gyro_spec  = "+x,+y,+z";
    int verbose = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            dev_name = argv[++i];
        } else if (strcmp(argv[i], "--accel-map") == 0 && i + 1 < argc) {
            accel_spec = argv[++i];
        } else if (strcmp(argv[i], "--gyro-map") == 0 && i + 1 < argc) {
            gyro_spec = argv[++i];
        } else if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0) {
            verbose = 1;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [--name STR] [--accel-map +x,+y,+z] [--gyro-map +x,+y,+z] [--verbose]\n", argv[0]);
            return 0;
        }
    }

    BridgeCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.ufd = -1;
    ctx.verbose = verbose;
    if (parse_axis_map(accel_spec, &ctx.accel_map) != 0 ||
        parse_axis_map(gyro_spec, &ctx.gyro_map) != 0) {
        fprintf(stderr, "ERROR: invalid axis map spec\n");
        return 2;
    }

    GError *err = NULL;
    SSCSensorAccelerometer *accel = ssc_sensor_accelerometer_new_sync(NULL, &err);
    if (!accel) {
        fprintf(stderr, "WARN: SSC accelerometer unavailable: %s\n", err ? err->message : "none");
        g_clear_error(&err);
    }
    SSCSensorGyroscope *gyro = ssc_sensor_gyroscope_new_sync(NULL, &err);
    if (!gyro) {
        fprintf(stderr, "WARN: SSC gyroscope unavailable: %s\n", err ? err->message : "none");
        g_clear_error(&err);
    }

    if (!accel && !gyro) {
        fprintf(stderr, "ERROR: Neither SSC accelerometer nor gyroscope found via libssc.\n");
        return 1;
    }

    ctx.ufd = create_uinput_imu(dev_name, accel != NULL, gyro != NULL);
    if (ctx.ufd < 0) {
        if (accel) g_object_unref(accel);
        if (gyro) g_object_unref(gyro);
        return 1;
    }

    int accel_open = 0, gyro_open = 0;
    if (accel) {
        g_signal_connect(accel, "measurement", G_CALLBACK(on_accel_cb), &ctx);
        if (ssc_sensor_accelerometer_open_sync(accel, NULL, &err)) {
            accel_open = 1;
        } else {
            fprintf(stderr, "WARN: failed to open accel: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }
    if (gyro) {
        g_signal_connect(gyro, "measurement", G_CALLBACK(on_gyro_cb), &ctx);
        if (ssc_sensor_gyroscope_open_sync(gyro, NULL, &err)) {
            gyro_open = 1;
        } else {
            fprintf(stderr, "WARN: failed to open gyro: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }

    if (!accel_open && !gyro_open) {
        fprintf(stderr, "ERROR: Could not open any SSC IMU sensor.\n");
        ioctl(ctx.ufd, UI_DEV_DESTROY);
        close(ctx.ufd);
        if (accel) g_object_unref(accel);
        if (gyro) g_object_unref(gyro);
        return 1;
    }

    fprintf(stderr, "[duo-imu-bridge] active: uinput=\"%s\" accel=%d gyro=%d (accel_map=%s gyro_map=%s)\n",
            dev_name, accel_open, gyro_open, accel_spec, gyro_spec);

    ctx.loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGINT, on_stop_signal, &ctx);
    g_unix_signal_add(SIGTERM, on_stop_signal, &ctx);
    g_main_loop_run(ctx.loop);
    g_main_loop_unref(ctx.loop);
    ctx.loop = NULL;

    fprintf(stderr, "[duo-imu-bridge] shutting down (accel=%llu gyro=%llu samples)\n",
            (unsigned long long)ctx.accel_cnt, (unsigned long long)ctx.gyro_cnt);

    if (accel_open) { ssc_sensor_accelerometer_close_sync(accel, NULL, &err); g_clear_error(&err); }
    if (gyro_open)  { ssc_sensor_gyroscope_close_sync(gyro, NULL, &err); g_clear_error(&err); }
    if (accel) g_object_unref(accel);
    if (gyro)  g_object_unref(gyro);

    ioctl(ctx.ufd, UI_DEV_DESTROY);
    close(ctx.ufd);
    return 0;
}
