// Linux GameSir G7 Pro 8K bridge, for the 3537:1035 receiver in XInput mode.
// Reports: SDL HIDAPI GameSir, Linux xpad, PandaPro8K, Deadband (see README).
#define _GNU_SOURCE
#include <linux/uhid.h>
#include <linux/usbdevice_fs.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <fcntl.h>
#include <glob.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <assert.h>

typedef uint8_t byte;
#define NS 1000000000LL
#define MS 1000000LL
#define DEPTH 64
#define LEN 37
static volatile sig_atomic_t stop;
static volatile sig_atomic_t benchmark, diagnostics;
static void stopping(int signal) {
    (void)signal;
    stop = 1;
}
static void requested(int signal) {
    if (signal == SIGUSR1)
        benchmark = 1;
    if (signal == SIGUSR2)
        diagnostics = 1;
}
static int64_t now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * NS + t.tv_nsec;
}
static int error(const char *s) {
    perror(s);
    return 1;
}
static void swap16(byte *dst, const byte *src) {
    dst[0] = src[1];
    dst[1] = src[0];
}
static void encode(byte *out, const byte *x, const byte *ext) {
    static const byte hat[16] = {0, 1, 5, 0, 7, 8, 6, 0, 3, 2, 4, 0, 0, 0, 0, 0};
    const unsigned a = x[2], b = x[3];
    out[0] = 0x43;
    out[1] = 0xa1;
    out[2] = 0xc8;
    out[3] = ((b >> 4) & 3) | ((b >> 3) & 24) | ((b & 3) << 6);
    out[4] = (x[4] > 30) | ((x[5] > 30) << 1) | ((a & 32) >> 3) | ((a & 16) >> 1) | ((b & 4) << 2) |
             ((a & 192) >> 1) | ((ext[60] & 2) << 6);
    out[5] = hat[a & 15] | ((ext[60] & 24) << 3);
    out[6] = ext[63] & 3;
    // XInput USB reports are positive-up. No evdev Y conversion is needed.
    for (int i = 0; i < 8; i += 2)
        swap16(out + 7 + i, x + 6 + i);
    out[15] = x[4];
    out[16] = x[5];
    for (int i = 0; i < 6; i += 2) {
        swap16(out + 17 + i, ext + 19 + i);
        swap16(out + 23 + i, ext + 13 + i);
    }
}

#include "steam-shortcuts.h"

static void test(void) {
    test_shortcuts();
    byte x[32] = {0}, e[64] = {0}, p[LEN] = {0};
    encode(p, x, e);
    assert(p[0] == 0x43 && p[1] == 0xa1 && p[2] == 0xc8);
    for (int i = 3; i < LEN; i++)
        assert(!p[i]);
    for (int i = 0; i < 16; i++) {
        e[60] = (i & 3) << 3;
        e[63] = i >> 2;
        encode(p, x, e);
        assert(p[5] == (i & 3) * 64 && p[6] == (i >> 2) && !p[3] && !p[4]);
    }
    memset(e, 0, 64);
    const byte dirs[] = {0, 1, 9, 8, 10, 2, 6, 4, 5};
    for (int i = 0; i <= 8; i++) {
        x[2] = dirs[i];
        encode(p, x, e);
        assert(p[5] == i);
    }
    const byte map[][3] = {{2, 16, 8}, {2, 32, 4},  {2, 64, 32}, {2, 128, 64},
                           {3, 1, 64}, {3, 2, 128}, {3, 4, 16},  {3, 16, 1},
                           {3, 32, 2}, {3, 64, 8},  {3, 128, 16}};
    x[2] = 0;
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) {
        const byte *m = map[i];
        x[m[0]] = m[1];
        encode(p, x, e);
        assert(p[(m[0] == 2 || m[1] == 4) ? 4 : 3] == m[2]);
        x[m[0]] = 0;
    }
    e[60] = 2;
    x[4] = 255;
    x[5] = 127;
    for (int i = 6; i < 14; i++)
        x[i] = i;
    for (int i = 13; i < 25; i++)
        e[i] = i;
    encode(p, x, e);
    assert(p[4] == 131 && p[15] == 255 && p[16] == 127);
    assert(!memcmp(p + 7, (byte[]){7, 6, 9, 8, 11, 10, 13, 12}, 8));
    assert(!memcmp(p + 17, (byte[]){20, 19, 22, 21, 24, 23, 14, 13, 16, 15, 18, 17}, 12));
    puts("PASS: neutral, 16 paddle combinations, hat, primary buttons, triggers, sticks and IMU");
}
struct receiver {
    int usb, extra;
    unsigned bus, dev;
};
static int number(const char *base, const char *key, int radix) {
    char path[1024], buf[64];
    snprintf(path, sizeof path, "%s/%s", base, key);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    int n = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (n <= 0)
        return -1;
    buf[n] = 0;
    return strtol(buf, NULL, radix);
}
static int discover(struct receiver *r) {
    glob_t g = {0};
    if (glob("/sys/bus/usb/devices/*/idVendor", 0, NULL, &g))
        return 0;
    int found = 0;
    for (size_t i = 0; i < g.gl_pathc; i++) {
        char *path = g.gl_pathv[i];
        *strrchr(path, '/') = 0;
        if (number(path, "idVendor", 16) != 0x3537 || number(path, "idProduct", 16) != 0x1035 ||
            number(path, "speed", 10) != 480)
            continue;
        char pattern[512], dev[128];
        snprintf(pattern, sizeof pattern, "%s:1.1/0003:3537:1035.*/hidraw/hidraw*", path);
        glob_t h = {0};
        if (glob(pattern, 0, NULL, &h))
            continue;
        snprintf(dev, sizeof dev, "/dev/%s", strrchr(h.gl_pathv[0], '/') + 1);
        globfree(&h);
        int ex = open(dev, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (ex < 0)
            continue;
        unsigned bus = number(path, "busnum", 10), num = number(path, "devnum", 10);
        snprintf(dev, sizeof dev, "/dev/bus/usb/%03u/%03u", bus, num);
        int usb = open(dev, O_RDWR | O_CLOEXEC);
        byte desc[18];
        if (usb < 0 || pread(usb, desc, 18, 0) != 18 ||
            memcmp(desc + 8, (byte[]){0x37, 0x35, 0x35, 0x10}, 4)) {
            close(ex);
            if (usb >= 0)
                close(usb);
            continue;
        }
        *r = (struct receiver){usb, ex, bus, num};
        found = 1;
        break;
    }
    globfree(&g);
    return found;
}
static int heartbeat(int fd) {
    const byte ping[64] = {0x0f, 0xf2};
    return write(fd, ping, 64) == 64;
}
static int telemetry(int fd, byte *dst, struct shortcuts *keys) {
    byte b[128];
    int updated = 0;
    for (int j = 0; j < 64; j++) {
        ssize_t n = read(fd, b, sizeof b);
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            break;
        if (n <= 0)
            return -1;
        if (n == 64 && b[0] == 0x12) {
            if (keys)
                shortcut_sample(keys, b, now());
            memcpy(dst, b, 64);
            updated++;
        }
    }
    return updated;
}
static int ready(int fd) {
    if (!heartbeat(fd))
        return 0;
    struct pollfd p = {fd, POLLIN, 0};
    byte b[64];
    for (int i = 0; i < 8 && !stop; i++) {
        if (poll(&p, 1, 75) > 0 && telemetry(fd, b, NULL) > 0)
            return 1;
    }
    return 0;
}
// The kernel creates only a hidraw endpoint. SDL HIDAPI translates these reports.
static const byte descriptor[] = {0x05, 1,       0x09, 5,    0xa1, 1,    0x06, 0,    0xff,
                                  0x15, 0,       0x26, 0xff, 0,    0x75, 8,    0x85, 0x43,
                                  0x95, LEN - 1, 0x09, 1,    0x81, 2,    0x85, 0xa2, 0x95,
                                  63,   0x09,    2,    0x91, 2,    0xc0};
static int create(int fd) {
    struct uhid_event ev = {.type = UHID_CREATE2};
    struct uhid_create2_req *c = &ev.u.create2;
    strcpy((char *)c->name, "GameSir-G7 Pro 8K");
    strcpy((char *)c->phys, "gamesir-bridge/input0");
    c->bus = BUS_USB;
    c->vendor = 0x3537;
    c->product = 0x10b8;
    c->version = 0x137;
    c->rd_size = sizeof descriptor;
    memcpy(c->rd_data, descriptor, sizeof descriptor);
    return write(fd, &ev, sizeof ev) == sizeof ev;
}
static int emit(int fd, struct uhid_event *ev) {
    size_t len = sizeof ev->type + sizeof ev->u.input2.size + LEN;
    return write(fd, ev, len) == (ssize_t)len;
}
static void destroy(int fd) {
    uint32_t type = UHID_DESTROY;
    if (fd >= 0 && write(fd, &type, sizeof type) != sizeof type)
        perror("destroy virtual controller");
}
struct transfer {
    byte packet[32];
    struct usbdevfs_urb urb;
};
static void setup(struct transfer *x, int ep, int len) {
    memset(x, 0, sizeof(*x));
    x->urb.type = USBDEVFS_URB_TYPE_INTERRUPT;
    x->urb.endpoint = ep;
    x->urb.buffer = x->packet;
    x->urb.buffer_length = len;
}
static int submit(int fd, struct transfer *x) {
    return ioctl(fd, USBDEVFS_SUBMITURB, &x->urb) == 0;
}
static int rumble(int fd, struct transfer *x, byte lo, byte hi) {
    setup(x, 2, 8);
    x->packet[1] = 8;
    x->packet[3] = lo;
    x->packet[4] = hi;
    return submit(fd, x);
}
static int worker(struct receiver r, int vh, int duration) {
    (void)prctl(PR_SET_DUMPABLE, 0);
    struct shortcuts state = {0};
    struct shortcuts *keys = NULL;
    if (vh >= 0 && access("/etc/gamesir-bridge/steam-shortcuts", F_OK) == 0) {
        keys = &state;
        fprintf(stderr, "Steam shortcuts enabled\n");
    }
    struct transfer in[DEPTH], out;
    byte ext[64] = {0}, last[8] = {0}, pad[32] = {0}, lo = 0, hi = 0;
    int pending = 0, busy = 0, open_count = 0, first = 1, started = 0;
    struct uhid_event ev = {.type = UHID_INPUT2, .u.input2.size = LEN};
    struct pollfd fds[] = {
        {r.usb, POLLOUT, 0}, {r.extra, POLLIN, 0}, {vh, POLLIN, 0}, {-1, POLLIN, 0}};
    int64_t start = now(), beat = start, last_extra = start, last_in = start, t0 = start,
            t1 = start;
    unsigned frames = 0, updates = 0, changed = 0, emitted = 0, errors = 0, buttons = 0, motors = 0,
             received = 0;
    alarm(6);
    for (int j = 0; j < DEPTH; j++) {
        setup(&in[j], 0x82, 32);
        if (!submit(r.usb, &in[j]))
            return error("queue receiver");
    }
    int64_t verbose_until = start + 5 * NS, bench_end = 0;
    int benchfd = -1;
    while (!stop) {
        int64_t t = now();
        if (diagnostics) {
            verbose_until = t + 180 * NS;
            diagnostics = 0;
        }
        // An explicitly requested, eight-second *transport* test. Repeat the
        // live state without injecting any buttons or inventing stick positions.
        // Real USB input always takes priority and ends the test immediately.
        if (benchmark && benchfd < 0 && open_count) {
            benchmark = 0;
            struct itimerspec ts = {{0, 125000}, {0, 125000}};
            benchfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
            if (benchfd >= 0 && timerfd_settime(benchfd, 0, &ts, NULL) < 0) {
                close(benchfd);
                benchfd = -1;
            }
            if (benchfd >= 0) {
                fds[3].fd = benchfd;
                bench_end = t + 8 * NS;
                verbose_until = t + 10 * NS;
                fprintf(stderr, "8k transport check started, repeating current state\n");
            }
        }
        if (benchfd >= 0 && (t >= bench_end || !open_count)) {
            close(benchfd);
            fds[3].fd = benchfd = -1;
            fprintf(stderr, "Transport check finished, resuming event-driven reports\n");
        }
        if (duration && t - start > duration * NS)
            break;
        if (t >= beat) {
            alarm(6);
            if (!heartbeat(r.extra))
                return error("GameSir heartbeat");
            beat = t + 800 * MS;
        }
        if (t - last_extra > 150 * MS) {
            memset(ext, 0, sizeof ext);
            if (state.phase != IDLE && open_count && vh >= 0) {
                encode(ev.u.input2.data, pad, ext);
                if (!emit(vh, &ev))
                    return error("release shortcut");
            }
            state = (struct shortcuts){0};
        }
        if (t - last_extra > 2500 * MS) {
            fprintf(stderr, "Lost controller or telemetry, restoring XInput\n");
            return 1;
        }
        if (vh >= 0 && !started && t - start > 45 * NS) {
            fprintf(stderr, "No client initialized the gamepad, restoring XInput\n");
            return 1;
        }
        if (poll(fds, 4, 15) < 0) {
            if (errno == EINTR)
                continue;
            return error("poll");
        }
        if ((fds[0].revents | fds[1].revents) & (POLLERR | POLLHUP))
            break;
        int fresh = 0;
        if (fds[1].revents & POLLIN) {
            int n = telemetry(r.extra, ext, open_count ? keys : NULL);
            if (n < 0)
                break;
            if (n > 0) {
                fresh = 1;
                last_extra = now();
                updates += n;
                buttons |= ((ext[60] >> 3) & 3) | ((ext[63] & 3) << 2);
            }
        }
        if (fds[2].revents & POLLIN) {
            struct uhid_event u;
            int nr = read(vh, &u, sizeof u);
            if (nr < 0 && errno != EAGAIN && errno != EINTR)
                return error("read uhid");
            if (nr > 0)
                switch (u.type) {
                case UHID_OPEN:
                    open_count = 1;
                    first = 1;
                    break;
                case UHID_CLOSE:
                    state = (struct shortcuts){0};
                    open_count = 0;
                    lo = hi = 0;
                    pending = 1;
                    break;
                case UHID_OUTPUT: {
                    byte *p = u.u.output.data;
                    if (p[0] == 0xa2 && p[1] == 1) {
                        first = 1;
                        started = 1;
                        fprintf(stderr, "GameSir HID initialization received\n");
                    } else if (p[0] == 0xa2 && p[1] == 3 && u.u.output.size >= 4) {
                        lo = p[2];
                        hi = p[3];
                        pending = 1;
                        motors++;
                    }
                    break;
                }
                case UHID_GET_REPORT: {
                    struct uhid_event rep = {.type = UHID_GET_REPORT_REPLY};
                    rep.u.get_report_reply.id = u.u.get_report.id;
                    rep.u.get_report_reply.err = EIO;
                    if (write(vh, &rep, sizeof rep) != sizeof rep)
                        errors++;
                    break;
                }
                case UHID_SET_REPORT: {
                    struct uhid_event rep = {.type = UHID_SET_REPORT_REPLY};
                    rep.u.set_report_reply.id = u.u.set_report.id;
                    rep.u.set_report_reply.err = EIO;
                    if (write(vh, &rep, sizeof rep) != sizeof rep)
                        errors++;
                    break;
                }
                }
        }
        int transition = keys && open_count && shortcut_tick(keys, now());
        if (fds[0].revents & POLLOUT)
            for (int k = 0; k < DEPTH; k++) {
                struct usbdevfs_urb *u = NULL;
                if (ioctl(r.usb, USBDEVFS_REAPURBNDELAY, &u) < 0) {
                    if (errno == EAGAIN || errno == EINTR)
                        break;
                    return error("receive");
                }
                if (u == &out.urb) {
                    busy = 0;
                    if (u->status)
                        errors++;
                    continue;
                }
                const byte *b = u->buffer;
                if (duration && ++received <= 3)
                    fprintf(stderr, "Input length %d status %d header %02x %02x\n",
                            u->actual_length, u->status, b[0], b[1]);
                if (u->status == 0 && u->actual_length >= 14 && b[0] == 0 && b[1] == 20) {
                    frames++;
                    last_in = now();
                    if (benchfd >= 0)
                        bench_end = 0;
                    memcpy(pad, b, 14);
                    if (memcmp(b + 6, last, 8)) {
                        changed++;
                        memcpy(last, b + 6, 8);
                    }
                    if (vh >= 0 && open_count) {
                        if (first && state.phase == IDLE) {
                            const byte zero[64] = {0};
                            encode(ev.u.input2.data, zero, zero);
                            if (!emit(vh, &ev))
                                return error("neutral");
                            first = 0;
                        }
                        encode(ev.u.input2.data, b, ext);
                        shortcut_apply(keys, ev.u.input2.data);
                        transition = 0;
                        if (!emit(vh, &ev))
                            return error("emit report");
                        emitted++;
                    }
                } else if (u->status)
                    errors++;
                if (ioctl(r.usb, USBDEVFS_SUBMITURB, u) < 0)
                    return error("requeue");
            }
        // This receiver can idle the main endpoint even as motion and paddles change.
        if (benchfd >= 0 && bench_end && open_count && (fds[3].revents & POLLIN)) {
            uint64_t ticks = 0;
            if (read(benchfd, &ticks, sizeof ticks) == sizeof ticks) {
                if (ticks > 32)
                    ticks = 32;
                encode(ev.u.input2.data, pad, ext);
                shortcut_apply(keys, ev.u.input2.data);
                while (ticks--) {
                    if (!emit(vh, &ev))
                        return error("test report");
                    emitted++;
                }
            }
        } else if (vh >= 0 && open_count && (transition || (benchfd < 0 && fresh && now() - last_in > MS))) {
            encode(ev.u.input2.data, pad, ext);
            shortcut_apply(keys, ev.u.input2.data);
            if (!emit(vh, &ev))
                return error("emit telemetry");
            emitted++;
        }
        if (pending && !busy) {
            busy = rumble(r.usb, &out, lo, hi);
            pending = 0;
            if (!busy)
                errors++;
        }
        t1 = now();
        if (t1 - t0 >= NS) {
            double scale = (double)NS / (t1 - t0);
            if (t1 < verbose_until || errors || duration) {
                fprintf(stderr,
                        "%sUSB %.1f/s HID %.1f/s stick changes %u/s telemetry %.1f/s extras %s "
                        "motor commands %u errors %u\n",
                        benchfd >= 0 ? "BENCH " : "", frames * scale, emitted * scale, changed,
                        updates * scale, buttons ? "yes" : "no", motors, errors);
            }
            frames = updates = changed = emitted = buttons = errors = motors = 0;
            t0 = t1;
        }
    }
    alarm(0);
    return 0;
}
static void reconnect(int usb) {
    struct usbdevfs_ioctl conn = {.ifno = 0, .ioctl_code = USBDEVFS_CONNECT};
    if (ioctl(usb, USBDEVFS_IOCTL, &conn) < 0 && errno != ENODEV && errno != EBUSY)
        perror("rebind xpad");
}
static int session(struct receiver r, int vh, int duration) {
    struct usbdevfs_disconnect_claim claim = {
        .interface = 0, .flags = USBDEVFS_DISCONNECT_CLAIM_IF_DRIVER, .driver = "xpad"};
    if (ioctl(r.usb, USBDEVFS_DISCONNECT_CLAIM, &claim) < 0)
        return error("claim xpad interface");
    unsigned iface = 0;
    int rc = 1;
    if (vh >= 0 && !create(vh)) {
        error("create UHID");
        goto done;
    }
    pid_t parent = getpid(), pid = fork();
    if (pid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (getppid() != parent)
            _exit(1);
        _exit(worker(r, vh, duration));
    }
    if (pid < 0)
        error("fork");
    else {
        int status = 0;
        for (;;) {
            if (stop)
                kill(pid, SIGTERM);
            pid_t n = waitpid(pid, &status, 0);
            if (n < 0 && errno == EINTR)
                continue;
            if (n > 0 && WIFEXITED(status))
                rc = WEXITSTATUS(status);
            break;
        }
    }
    destroy(vh);
done:
    // usbfs drops outstanding transfers when the claimed interface is released.
    (void)ioctl(r.usb, USBDEVFS_RELEASEINTERFACE, &iface);
    reconnect(r.usb);
    fprintf(stderr, "Released receiver interface 0\n");
    return rc;
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--self-test")) {
        test();
        return 0;
    }
    int probe = argc == 2 && !strcmp(argv[1], "--probe");
    int run = argc == 2 && !strcmp(argv[1], "--service");
    if (!probe && !run) {
        fprintf(stderr, "usage: gamesir-bridge --self-test | --probe | --service\n");
        return 2;
    }
    const int vh = probe ? -1 : 3;
    if (!getuid()) {
        fprintf(stderr, "Run as the unprivileged seat user\n");
        return 2;
    }
    (void)prctl(PR_SET_DUMPABLE, 0);
    if (run && fcntl(vh, F_SETFL, O_NONBLOCK) < 0)
        return error("UHID fd 3");
    struct sigaction sa = {.sa_handler = stopping};
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sa.sa_handler = requested;
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);
    unsigned blockedbus = 0, blockeddev = 0;
    do {
        struct receiver r;
        if (discover(&r)) {
            if ((blockedbus != r.bus || blockeddev != r.dev) && ready(r.extra) && !stop) {
                fprintf(stderr, "Active receiver %u:%u, polling via endpoint 82\n", r.bus, r.dev);
                int rc = session(r, vh, probe ? 24 : 0);
                if (rc) {
                    blockedbus = r.bus;
                    blockeddev = r.dev;
                }
                close(r.usb);
                close(r.extra);
                if (probe)
                    return rc;
            } else {
                close(r.usb);
                close(r.extra);
            }
        } else if (probe) {
            fprintf(stderr, "Receiver unavailable\n");
            return 1;
        }
        if (!stop)
            sleep(1);
    } while (!stop && !probe);
    return probe ? 1 : 0;
}
