/* pmtouch.h: the touchscreen for the app's own screens: finding it, reading its first finger, mapping it to the page, and the messages the
 * daemon's page expects on input.sock. Shared by the full-screen app (screen.c) and the display-swap shim (modeslot/src/dispswap.c). */
#ifndef PM_TOUCH_H
#define PM_TOUCH_H
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "pmframe.h"

#define EVBIT(a, b) ((a)[(b) / (8 * sizeof(long))] >> ((b) % (8 * sizeof(long))) & 1)
#define EVLONGS(n) ((n) / (8 * sizeof(long)) + 1)

typedef struct { int fd, x0, x1, y0, y1, rx, ry, down, was, slot; } touch_t;

/* The touchscreen: the first multitouch device, a real one before a virtual one (an addin's, or the emulator's). */
static int touch_find(touch_t *t) {
    int best = 0;
    memset(t, 0, sizeof *t);
    t->fd = -1;
    for (int i = 0; i < 32; i++) {
        char p[64];
        unsigned long abs[EVLONGS(ABS_MAX)] = {0};
        struct input_id id = {0};
        struct input_absinfo ax, ay;
        snprintf(p, sizeof p, "/dev/input/event%d", i);
        int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (f < 0) continue;
        int score = 0;
        if (ioctl(f, EVIOCGBIT(EV_ABS, sizeof abs), abs) >= 0 && EVBIT(abs, ABS_MT_POSITION_X) && EVBIT(abs, ABS_MT_POSITION_Y)
            && !ioctl(f, EVIOCGABS(ABS_MT_POSITION_X), &ax) && !ioctl(f, EVIOCGABS(ABS_MT_POSITION_Y), &ay)
            && ax.maximum > ax.minimum && ay.maximum > ay.minimum)
            score = !ioctl(f, EVIOCGID, &id) && id.bustype == BUS_VIRTUAL ? 1 : 2;
        if (score <= best) { close(f); continue; }
        if (t->fd >= 0) close(t->fd);
        best = score;
        t->fd = f; t->x0 = ax.minimum; t->x1 = ax.maximum; t->y0 = ay.minimum; t->y1 = ay.maximum;
        fprintf(stderr, "touch: from %s (%d..%d, %d..%d)\n", p, t->x0, t->x1, t->y0, t->y1);
    }
    return t->fd < 0 ? -1 : 0;
}

/* A panel position as a point of the picture (pm_to_buf backwards), for a buffer of bw x bh turned by rot. */
static inline void pm_touch_point(const touch_t *t, int rot, int bw, int bh, int *x, int *y) {
    int bx = (int)((long long)(t->rx - t->x0) * bw / (t->x1 - t->x0 + 1));
    int by = (int)((long long)(t->ry - t->y0) * bh / (t->y1 - t->y0 + 1));
    if (bx < 0) bx = 0;
    if (by < 0) by = 0;
    if (bx >= bw) bx = bw - 1;
    if (by >= bh) by = bh - 1;
    pm_to_page(rot, bw, bh, bx, by, x, y);
}

/* One input event into the first finger's state. 1 when it completes a report (SYN_REPORT): the state is then a whole sample. */
static inline int pm_touch_feed(touch_t *t, const struct input_event *e) {
    if (e->type == EV_ABS && e->code == ABS_MT_SLOT) t->slot = e->value;
    else if (e->type == EV_ABS && t->slot == 0 && e->code == ABS_MT_POSITION_X) t->rx = e->value;
    else if (e->type == EV_ABS && t->slot == 0 && e->code == ABS_MT_POSITION_Y) t->ry = e->value;
    else if (e->type == EV_ABS && t->slot == 0 && e->code == ABS_MT_TRACKING_ID) t->down = e->value >= 0;
    else if (e->type == EV_SYN && e->code == SYN_REPORT) return 1;
    return 0;
}

/* After a whole sample: the message for the page ("down x y", "drag x y", "up x y", the protocol of src/page.c), or "" for none. lx, ly: the
 * last point sent; t->was is the finger's state at the last sample and is updated here. Returns the message length. */
static inline int pm_touch_msg(touch_t *t, int rot, int bw, int bh, int *lx, int *ly, char *out, size_t n) {
    int x, y, len = 0;
    pm_touch_point(t, rot, bw, bh, &x, &y);
    out[0] = 0;
    if (t->down && !t->was) len = snprintf(out, n, "down %d %d", x, y);
    else if (t->down && (x != *lx || y != *ly)) len = snprintf(out, n, "drag %d %d", x, y);
    else if (!t->down && t->was) len = snprintf(out, n, "up %d %d", x, y);
    t->was = t->down; *lx = x; *ly = y;
    return len;
}
#endif
