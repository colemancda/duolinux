/*
 * duo-imu-bridge.c — Zero-Idle Qualcomm ADSP/SSC 6-Axis IMU -> Cemuhook DSU
 * UDP (127.0.0.1:26760) + Linux uinput evdev daemon for Retroid Pocket Duo Lite (SM6125).
 *
 * Exposes QMI8658 accelerometer & gyroscope (via libssc / QRTR QMI Service 400):
 *   1. Cemuhook DSU UDP Server (protocol v1001, IEEE CRC-32, slot 0):
 *      Native plug-and-play motion source for Dolphin (Wii/GC gyro & IR),
 *      Azahar (3DS gyro/tilt), Cemu, Yuzu/Eden, and RetroArch DSU clients.
 *   2. Standard Linux INPUT_PROP_ACCELEROMETER uinput evdev motion device:
 *      - ABS_X / ABS_Y / ABS_Z   : acceleration, 8192 units/g (+/- 4g)
 *      - ABS_RX / ABS_RY / ABS_RZ: angular rate, 1024 units/(deg/s) (+/- 2000 deg/s)
 *      - MSC_TIMESTAMP           : monotonic microsecond timestamp
 *
 * On-demand mode (--on-demand, default for systemd service):
 *   - Idles at 0.000% CPU / 0.00 ctx/s with libssc sensors CLOSED while
 *     blocking cleanly in GMainLoop on the DSU UDP socket.
 *   - Opens QMI8658 accel+gyro immediately on the first DSU 0x100002 request.
 *   - Automatically closes sensors and returns to 0.000% idle 5 s after the
 *     last client subscription heartbeat expires.
 *
 * Usage:
 *   duo-imu-bridge [--name "Retroid Pocket Duo Lite IMU"]
 *                  [--dsu-port 26760] [--dsu-bind 127.0.0.1]
 *                  [--on-demand | --always-on] [--no-uinput]
 *                  [--accel-map "+x,+y,+z"] [--gyro-map "+x,+y,+z"]
 *                  [--verbose]
 */

#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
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

/* Cemuhook DSU protocol v1001 constants */
#define DSU_VERSION        1001U
#define DSU_SERVER_ID      0x61252026U
#define DSU_MSG_VERSION    0x00100000U
#define DSU_MSG_PORTS      0x00100001U
#define DSU_MSG_DATA       0x00100002U
#define DSU_MAX_CLIENTS    8
#define DSU_CLIENT_TTL_MS  5000ULL

static const uint8_t DSU_SLOT0_MAC[6] = { 0x02, 0x61, 0x25, 0xD0, 0x01, 0x00 };

typedef struct {
    int idx[3];
    float sign[3];
} AxisMap;

typedef struct {
    int active;
    struct sockaddr_in addr;
    uint64_t last_seen_ms;
} DsuClient;

typedef struct {
    int ufd;
    int dsu_fd;
    int use_uinput;
    int on_demand;
    int verbose;
    AxisMap accel_map;
    AxisMap gyro_map;

    SSCSensorAccelerometer *accel;
    SSCSensorGyroscope *gyro;
    int accel_open;
    int gyro_open;
    int sensors_active;
    guint idle_timer_id;

    float last_accel_g[3];
    float last_gyro_dps[3];
    uint32_t dsu_pkt_num;
    DsuClient clients[DSU_MAX_CLIENTS];

    uint64_t accel_cnt;
    uint64_t gyro_cnt;
    uint64_t dsu_tx_cnt;
    GMainLoop *loop;
} BridgeCtx;

static uint32_t crc32_table[256];

static void crc32_init(void) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int j = 0; j < 8; j++) {
            c = (c & 1U) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
        }
        crc32_table[i] = c;
    }
}

static uint32_t crc32_compute(const uint8_t *data, size_t len) {
    uint32_t c = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; i++) {
        c = crc32_table[(c ^ data[i]) & 0xFFU] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFU;
}

static inline void put_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static inline void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static inline void put_le64(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)((v >> (i * 8)) & 0xFFU);
}

static inline void put_f32(uint8_t *p, float f) {
    uint32_t u = 0;
    memcpy(&u, &f, sizeof(u));
    put_le32(p, u);
}

static inline uint32_t get_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t monotonic_us64(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
}

static uint64_t monotonic_ms64(void) {
    return monotonic_us64() / 1000ULL;
}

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

static int create_uinput_imu(const char *dev_name) {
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

    if (setup_abs(fd, ABS_X, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0 ||
        setup_abs(fd, ABS_Y, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0 ||
        setup_abs(fd, ABS_Z, ACCEL_MIN, ACCEL_MAX, ACCEL_RES_PER_G) < 0 ||
        setup_abs(fd, ABS_RX, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0 ||
        setup_abs(fd, ABS_RY, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0 ||
        setup_abs(fd, ABS_RZ, GYRO_MIN, GYRO_MAX, GYRO_RES_PER_DPS) < 0) {
        perror("setup_abs");
        close(fd);
        return -1;
    }

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_VIRTUAL;
    usetup.id.vendor  = 0x2026;
    usetup.id.product = 0x6125;
    usetup.id.version = 0x0002;
    snprintf(usetup.name, sizeof(usetup.name), "%s", dev_name);

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("ioctl(UI_DEV_SETUP/CREATE)");
        close(fd);
        return -1;
    }
    return fd;
}

static void emit_uinput_vec3(int fd, uint16_t c0, uint16_t c1, uint16_t c2,
                             int32_t v0, int32_t v1, int32_t v2) {
    if (fd < 0) return;
    struct input_event ev[5];
    memset(ev, 0, sizeof(ev));
    ev[0].type = EV_ABS; ev[0].code = c0; ev[0].value = v0;
    ev[1].type = EV_ABS; ev[1].code = c1; ev[1].value = v1;
    ev[2].type = EV_ABS; ev[2].code = c2; ev[2].value = v2;
    ev[3].type = EV_MSC; ev[3].code = MSC_TIMESTAMP; ev[3].value = (int32_t)(monotonic_us64() & 0xFFFFFFFFULL);
    ev[4].type = EV_SYN; ev[4].code = SYN_REPORT; ev[4].value = 0;
    ssize_t n = write(fd, ev, sizeof(ev));
    (void)n;
}

static void dsu_finalize_and_send(int fd, const struct sockaddr_in *dst,
                                  uint8_t *pkt, size_t total_len) {
    if (fd < 0 || total_len < 20) return;
    memcpy(pkt, "DSUS", 4);
    put_le16(pkt + 4, (uint16_t)DSU_VERSION);
    put_le16(pkt + 6, (uint16_t)(total_len - 16));
    put_le32(pkt + 8, 0);
    put_le32(pkt + 12, DSU_SERVER_ID);
    uint32_t crc = crc32_compute(pkt, total_len);
    put_le32(pkt + 8, crc);
    ssize_t n = sendto(fd, pkt, total_len, 0, (const struct sockaddr *)dst, sizeof(*dst));
    (void)n;
}

static void dsu_broadcast_motion(BridgeCtx *ctx) {
    if (ctx->dsu_fd < 0) return;
    uint64_t now_ms = monotonic_ms64();
    int any = 0;
    for (int i = 0; i < DSU_MAX_CLIENTS; i++) {
        if (ctx->clients[i].active) {
            if (now_ms - ctx->clients[i].last_seen_ms > DSU_CLIENT_TTL_MS) {
                ctx->clients[i].active = 0;
            } else {
                any = 1;
            }
        }
    }
    if (!any) return;

    uint8_t pkt[100];
    memset(pkt, 0, sizeof(pkt));
    put_le32(pkt + 16, DSU_MSG_DATA);
    pkt[20] = 0;                         /* slot 0 */
    pkt[21] = 2;                         /* connected */
    pkt[22] = 2;                         /* full gyro model */
    pkt[23] = 1;                         /* USB */
    memcpy(pkt + 24, DSU_SLOT0_MAC, 6);
    pkt[30] = 0x05;                      /* battery full */
    pkt[31] = 1;                         /* active */
    put_le32(pkt + 32, ctx->dsu_pkt_num++);
    put_le64(pkt + 68, monotonic_us64());
    put_f32(pkt + 76, ctx->last_accel_g[0]);
    put_f32(pkt + 80, ctx->last_accel_g[1]);
    put_f32(pkt + 84, ctx->last_accel_g[2]);
    put_f32(pkt + 88, ctx->last_gyro_dps[0]);
    put_f32(pkt + 92, ctx->last_gyro_dps[1]);
    put_f32(pkt + 96, ctx->last_gyro_dps[2]);

    for (int i = 0; i < DSU_MAX_CLIENTS; i++) {
        if (ctx->clients[i].active) {
            dsu_finalize_and_send(ctx->dsu_fd, &ctx->clients[i].addr, pkt, sizeof(pkt));
            ctx->dsu_tx_cnt++;
        }
    }
}

static void on_accel_cb(SSCSensorAccelerometer *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    BridgeCtx *ctx = (BridgeCtx *)ud;
    float raw[3] = { x, y, z };
    int32_t out[3];
    for (int i = 0; i < 3; i++) {
        float g_val = (raw[ctx->accel_map.idx[i]] * ctx->accel_map.sign[i]) / GRAVITY_MS2;
        ctx->last_accel_g[i] = g_val;
        out[i] = clamp_i32(lroundf(g_val * (float)ACCEL_RES_PER_G), ACCEL_MIN, ACCEL_MAX);
    }
    emit_uinput_vec3(ctx->ufd, ABS_X, ABS_Y, ABS_Z, out[0], out[1], out[2]);
    ctx->accel_cnt++;
    if (!ctx->gyro_open) {
        dsu_broadcast_motion(ctx);
    }
}

static void on_gyro_cb(SSCSensorGyroscope *s, gfloat x, gfloat y, gfloat z, gpointer ud) {
    (void)s;
    BridgeCtx *ctx = (BridgeCtx *)ud;
    float raw[3] = { x, y, z };
    int32_t out[3];
    for (int i = 0; i < 3; i++) {
        float dps = (raw[ctx->gyro_map.idx[i]] * ctx->gyro_map.sign[i]) * RAD_TO_DEG;
        ctx->last_gyro_dps[i] = dps;
        out[i] = clamp_i32(lroundf(dps * (float)GYRO_RES_PER_DPS), GYRO_MIN, GYRO_MAX);
    }
    emit_uinput_vec3(ctx->ufd, ABS_RX, ABS_RY, ABS_RZ, out[0], out[1], out[2]);
    ctx->gyro_cnt++;
    dsu_broadcast_motion(ctx);
}

static void sensors_stop(BridgeCtx *ctx) {
    if (!ctx->sensors_active) return;
    GError *err = NULL;
    if (ctx->accel_open && ctx->accel) {
        ssc_sensor_accelerometer_close_sync(ctx->accel, NULL, &err);
        g_clear_error(&err);
        ctx->accel_open = 0;
    }
    if (ctx->gyro_open && ctx->gyro) {
        ssc_sensor_gyroscope_close_sync(ctx->gyro, NULL, &err);
        g_clear_error(&err);
        ctx->gyro_open = 0;
    }
    if (ctx->accel) { g_object_unref(ctx->accel); ctx->accel = NULL; }
    if (ctx->gyro)  { g_object_unref(ctx->gyro);  ctx->gyro = NULL; }
    ctx->sensors_active = 0;
    if (ctx->idle_timer_id) {
        g_source_remove(ctx->idle_timer_id);
        ctx->idle_timer_id = 0;
    }
    if (ctx->verbose) {
        fprintf(stderr, "[duo-imu-bridge] sensors closed (zero-idle sleep; tx=%llu)\n",
                (unsigned long long)ctx->dsu_tx_cnt);
    }
}

static gboolean on_idle_check(gpointer ud) {
    BridgeCtx *ctx = (BridgeCtx *)ud;
    if (!ctx->on_demand) return G_SOURCE_REMOVE;
    uint64_t now_ms = monotonic_ms64();
    int any = 0;
    for (int i = 0; i < DSU_MAX_CLIENTS; i++) {
        if (ctx->clients[i].active) {
            if (now_ms - ctx->clients[i].last_seen_ms > DSU_CLIENT_TTL_MS) {
                ctx->clients[i].active = 0;
            } else {
                any = 1;
            }
        }
    }
    if (!any) {
        sensors_stop(ctx);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static int sensors_start(BridgeCtx *ctx) {
    if (ctx->sensors_active) return 0;
    GError *err = NULL;
    ctx->accel = ssc_sensor_accelerometer_new_sync(NULL, &err);
    if (!ctx->accel) {
        fprintf(stderr, "[duo-imu-bridge] WARN: SSC accel unavailable: %s\n", err ? err->message : "none");
        g_clear_error(&err);
    }
    ctx->gyro = ssc_sensor_gyroscope_new_sync(NULL, &err);
    if (!ctx->gyro) {
        fprintf(stderr, "[duo-imu-bridge] WARN: SSC gyro unavailable: %s\n", err ? err->message : "none");
        g_clear_error(&err);
    }
    if (ctx->accel) {
        g_signal_connect(ctx->accel, "measurement", G_CALLBACK(on_accel_cb), ctx);
        if (ssc_sensor_accelerometer_open_sync(ctx->accel, NULL, &err)) {
            ctx->accel_open = 1;
        } else {
            fprintf(stderr, "[duo-imu-bridge] WARN: open accel failed: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }
    if (ctx->gyro) {
        g_signal_connect(ctx->gyro, "measurement", G_CALLBACK(on_gyro_cb), ctx);
        if (ssc_sensor_gyroscope_open_sync(ctx->gyro, NULL, &err)) {
            ctx->gyro_open = 1;
        } else {
            fprintf(stderr, "[duo-imu-bridge] WARN: open gyro failed: %s\n", err ? err->message : "unknown");
            g_clear_error(&err);
        }
    }
    if (!ctx->accel_open && !ctx->gyro_open) {
        if (ctx->accel) { g_object_unref(ctx->accel); ctx->accel = NULL; }
        if (ctx->gyro)  { g_object_unref(ctx->gyro);  ctx->gyro = NULL; }
        return -1;
    }
    ctx->sensors_active = 1;
    if (ctx->on_demand && !ctx->idle_timer_id) {
        ctx->idle_timer_id = g_timeout_add_seconds(1, on_idle_check, ctx);
    }
    if (ctx->verbose) {
        fprintf(stderr, "[duo-imu-bridge] sensors active (accel=%d gyro=%d)\n",
                ctx->accel_open, ctx->gyro_open);
    }
    return 0;
}

static void register_dsu_client(BridgeCtx *ctx, const struct sockaddr_in *src) {
    uint64_t now_ms = monotonic_ms64();
    int empty_idx = -1;
    int oldest_idx = 0;
    uint64_t oldest_ms = UINT64_MAX;
    for (int i = 0; i < DSU_MAX_CLIENTS; i++) {
        if (ctx->clients[i].active &&
            ctx->clients[i].addr.sin_addr.s_addr == src->sin_addr.s_addr &&
            ctx->clients[i].addr.sin_port == src->sin_port) {
            ctx->clients[i].last_seen_ms = now_ms;
            return;
        }
        if (!ctx->clients[i].active && empty_idx < 0) empty_idx = i;
        if (ctx->clients[i].active && ctx->clients[i].last_seen_ms < oldest_ms) {
            oldest_ms = ctx->clients[i].last_seen_ms;
            oldest_idx = i;
        }
    }
    int idx = (empty_idx >= 0) ? empty_idx : oldest_idx;
    ctx->clients[idx].active = 1;
    ctx->clients[idx].addr = *src;
    ctx->clients[idx].last_seen_ms = now_ms;
}

static gboolean on_dsu_readable(GIOChannel *ch, GIOCondition cond, gpointer ud) {
    (void)ch;
    (void)cond;
    BridgeCtx *ctx = (BridgeCtx *)ud;
    uint8_t buf[256];
    struct sockaddr_in src;
    socklen_t slen = sizeof(src);
    ssize_t n = recvfrom(ctx->dsu_fd, buf, sizeof(buf), 0, (struct sockaddr *)&src, &slen);
    if (n < 20) return G_SOURCE_CONTINUE;
    if (memcmp(buf, "DSUC", 4) != 0) return G_SOURCE_CONTINUE;

    uint32_t msg_type = get_le32(buf + 16);
    if (msg_type == DSU_MSG_VERSION) {
        uint8_t resp[24];
        memset(resp, 0, sizeof(resp));
        put_le32(resp + 16, DSU_MSG_VERSION);
        put_le16(resp + 20, (uint16_t)DSU_VERSION);
        dsu_finalize_and_send(ctx->dsu_fd, &src, resp, sizeof(resp));
    } else if (msg_type == DSU_MSG_PORTS && n >= 24) {
        int32_t count = (int32_t)get_le32(buf + 20);
        if (count < 0) count = 0;
        if (count > 4) count = 4;
        for (int i = 0; i < count && (24 + i) < n; i++) {
            uint8_t slot = buf[24 + i];
            uint8_t resp[32];
            memset(resp, 0, sizeof(resp));
            put_le32(resp + 16, DSU_MSG_PORTS);
            resp[20] = slot;
            if (slot == 0) {
                resp[21] = 2; /* connected */
                resp[22] = 2; /* full gyro */
                resp[23] = 1; /* USB */
                memcpy(resp + 24, DSU_SLOT0_MAC, 6);
                resp[30] = 0x05;
            }
            dsu_finalize_and_send(ctx->dsu_fd, &src, resp, sizeof(resp));
        }
    } else if (msg_type == DSU_MSG_DATA) {
        register_dsu_client(ctx, &src);
        if (!ctx->sensors_active) {
            sensors_start(ctx);
        }
    }
    return G_SOURCE_CONTINUE;
}

static int create_dsu_socket(const char *bind_ip, int port) {
    int fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        perror("socket(DSU)");
        return -1;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, bind_ip, &sa.sin_addr) != 1) {
        fprintf(stderr, "ERROR: invalid --dsu-bind IP: %s\n", bind_ip);
        close(fd);
        return -1;
    }
    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        perror("bind(DSU)");
        close(fd);
        return -1;
    }
    return fd;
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
    const char *dsu_bind   = "127.0.0.1";
    int dsu_port = 26760;
    int on_demand = 1;
    int use_uinput = 1;
    int verbose = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            dev_name = argv[++i];
        } else if (strcmp(argv[i], "--accel-map") == 0 && i + 1 < argc) {
            accel_spec = argv[++i];
        } else if (strcmp(argv[i], "--gyro-map") == 0 && i + 1 < argc) {
            gyro_spec = argv[++i];
        } else if (strcmp(argv[i], "--dsu-port") == 0 && i + 1 < argc) {
            dsu_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--dsu-bind") == 0 && i + 1 < argc) {
            dsu_bind = argv[++i];
        } else if (strcmp(argv[i], "--on-demand") == 0) {
            on_demand = 1;
        } else if (strcmp(argv[i], "--always-on") == 0) {
            on_demand = 0;
        } else if (strcmp(argv[i], "--no-uinput") == 0) {
            use_uinput = 0;
        } else if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0) {
            verbose = 1;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [--name STR] [--dsu-port 26760] [--dsu-bind 127.0.0.1] "
                   "[--on-demand|--always-on] [--no-uinput] [--accel-map +x,+y,+z] [--gyro-map +x,+y,+z] [-v]\n", argv[0]);
            return 0;
        }
    }

    crc32_init();

    BridgeCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.ufd = -1;
    ctx.dsu_fd = -1;
    ctx.use_uinput = use_uinput;
    ctx.on_demand = on_demand;
    ctx.verbose = verbose;
    ctx.last_accel_g[2] = 1.0f;

    if (parse_axis_map(accel_spec, &ctx.accel_map) != 0 ||
        parse_axis_map(gyro_spec, &ctx.gyro_map) != 0) {
        fprintf(stderr, "ERROR: invalid axis map spec\n");
        return 2;
    }

    if (use_uinput) {
        ctx.ufd = create_uinput_imu(dev_name);
        if (ctx.ufd < 0) {
            fprintf(stderr, "[duo-imu-bridge] WARN: uinput unavailable, continuing with DSU UDP only\n");
        }
    }

    if (dsu_port > 0) {
        ctx.dsu_fd = create_dsu_socket(dsu_bind, dsu_port);
        if (ctx.dsu_fd < 0) {
            if (ctx.ufd >= 0) { ioctl(ctx.ufd, UI_DEV_DESTROY); close(ctx.ufd); }
            return 1;
        }
    }

    if (!on_demand) {
        if (sensors_start(&ctx) != 0) {
            fprintf(stderr, "ERROR: Could not open any SSC IMU sensor in --always-on mode.\n");
            if (ctx.dsu_fd >= 0) close(ctx.dsu_fd);
            if (ctx.ufd >= 0) { ioctl(ctx.ufd, UI_DEV_DESTROY); close(ctx.ufd); }
            return 1;
        }
    }

    fprintf(stderr, "[duo-imu-bridge] ready: dsu=%s:%d mode=%s uinput=%s (accel_map=%s gyro_map=%s)\n",
            dsu_bind, dsu_port, on_demand ? "on-demand(zero-idle)" : "always-on",
            ctx.ufd >= 0 ? dev_name : "off", accel_spec, gyro_spec);

    ctx.loop = g_main_loop_new(NULL, FALSE);
    GIOChannel *dsu_ch = NULL;
    guint dsu_watch = 0;
    if (ctx.dsu_fd >= 0) {
        dsu_ch = g_io_channel_unix_new(ctx.dsu_fd);
        dsu_watch = g_io_add_watch(dsu_ch, G_IO_IN, on_dsu_readable, &ctx);
    }

    g_unix_signal_add(SIGINT, on_stop_signal, &ctx);
    g_unix_signal_add(SIGTERM, on_stop_signal, &ctx);
    g_main_loop_run(ctx.loop);

    if (dsu_watch) g_source_remove(dsu_watch);
    if (dsu_ch) g_io_channel_unref(dsu_ch);
    g_main_loop_unref(ctx.loop);
    ctx.loop = NULL;

    sensors_stop(&ctx);
    fprintf(stderr, "[duo-imu-bridge] shutdown (accel=%llu gyro=%llu dsu_tx=%llu)\n",
            (unsigned long long)ctx.accel_cnt, (unsigned long long)ctx.gyro_cnt,
            (unsigned long long)ctx.dsu_tx_cnt);

    if (ctx.dsu_fd >= 0) close(ctx.dsu_fd);
    if (ctx.ufd >= 0) {
        ioctl(ctx.ufd, UI_DEV_DESTROY);
        close(ctx.ufd);
    }
    return 0;
}
