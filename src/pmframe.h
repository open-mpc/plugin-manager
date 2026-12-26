/* pmframe.h: what the full-screen app and the display-swap shim (shim/src/dispswap.c) share: reading the frame the Manager's daemon draws,
 * and the picture <-> panel mapping through the panel's rotation (the same as splash.c put() and screen.c touch_point(), measured on a Key 37). */
#ifndef PM_FRAME_H
#define PM_FRAME_H
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <linux/futex.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>

static inline uint32_t pm_rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* The daemon's frame (page.c page_write_png: 8-bit RGB, one IDAT of stored blocks, no filters) into px. Anything else is refused. */
static inline int pm_frame_read(const char *path, uint32_t *px, int w, int h) {
    size_t row = 1 + (size_t)w * 3, raw = row * (size_t)h, max = raw + raw / 65535 * 5 + 1024, n = 0;
    uint8_t *b = malloc(max), *out = NULL;
    int fd = open(path, O_RDONLY | O_CLOEXEC), ret = -1;
    if (fd < 0 || !b) goto done;
    for (ssize_t r; n < max && (r = read(fd, b + n, max - n)) > 0;) n += (size_t)r;
    if (n < 57 || memcmp(b, "\x89PNG\r\n\x1a\n", 8) || pm_rd32(b + 16) != (uint32_t)w || pm_rd32(b + 20) != (uint32_t)h || b[24] != 8 || b[25] != 2) goto done;
    size_t zn = pm_rd32(b + 33), o = 43, got = 0;   /* 33: the IDAT's length; 41: its data, a 2-byte zlib header first */
    if (memcmp(b + 37, "IDAT", 4) || zn > n - 41 || !(out = malloc(raw))) goto done;
    for (int last = 0; !last;) {
        if (o + 5 > 41 + zn || b[o] > 1) goto done;
        size_t k = b[o + 1] | (size_t)b[o + 2] << 8;
        last = b[o];
        o += 5;
        if (o + k > 41 + zn || got + k > raw) goto done;
        memcpy(out + got, b + o, k);
        got += k; o += k;
    }
    if (got != raw) goto done;
    for (int y = 0; y < h; y++) {
        const uint8_t *s = out + (size_t)y * row;
        if (*s++) goto done;
        for (int x = 0; x < w; x++, s += 3) px[y * w + x] = (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2];
    }
    ret = 0;
done:
    if (fd >= 0) close(fd);
    free(b); free(out);
    return ret;
}

/* A picture point (x, y) as a panel buffer point: rot is 0, 90, 180 or 270 as splash.c auto_rot() chooses it (bw x bh: the buffer). */
static inline void pm_to_buf(int rot, int bw, int bh, int x, int y, int *bx, int *by) {
    switch (rot) {
    case 90:  *bx = y;          *by = bh - 1 - x; break;
    case 270: *bx = bw - 1 - y; *by = x;          break;
    case 180: *bx = bw - 1 - x; *by = bh - 1 - y; break;
    default:  *bx = x;          *by = y;          break;
    }
}
/* and back: a panel buffer point as a picture point (touch) */
static inline void pm_to_page(int rot, int bw, int bh, int bx, int by, int *x, int *y) {
    switch (rot) {
    case 90:  *x = bh - 1 - by; *y = bx;          break;
    case 270: *x = by;          *y = bw - 1 - bx; break;
    case 180: *x = bw - 1 - bx; *y = bh - 1 - by; break;
    default:  *x = bx;          *y = by;          break;
    }
}

/* The EXIT button at the free end of the tab bar (screen.c, and the display-swap shim draw and test the same one). */
/* EXIT is the tab bar's last slot, drawn by the page (src/page.c draw_tabbar): a touch that starts on it is the host's */
#define PM_BACK_X 1065
#define PM_BACK_Y 738
static inline int pm_in_back(int x, int y) { return x >= PM_BACK_X && y >= PM_BACK_Y; }

/* "EXIT" in a 8x8 bitmap font, drawn 3x, on a button over the picture (0xRRGGBB, w x h). For the shim, which has no font files of its own. */

/* ---- the frame in shared memory (3.0): <dir>/frame.raw ----
 * The daemon and the display-swap shim map the same file (in /run: memory). It holds the picture as 0x00RRGGBB, and for each cell of 64 x 16 pixels the
 * number of the frame that last changed it, so the shim copies only what changed since the frame it showed, however many it missed. A new frame wakes it
 * (a futex on the frame's number): no polling, no file written and read for each one. A shim that can read it says so ("size W H raw"); the daemon then
 * removes frame.png, and a frame.png that is there again (a daemon that does not know this) is what the shim shows. */
#define PM_RAW_MAGIC 0x31524d50u   /* "PMR1" */
#define PM_CELL_W 64
#define PM_CELL_H 16
#define PM_CELLS_X 20
#define PM_CELLS_Y 50
typedef struct { uint32_t magic, w, h, seq; uint32_t cell[PM_CELLS_Y * PM_CELLS_X]; uint32_t pad[44]; uint32_t px[1280 * 800]; } pm_raw_file_t;
typedef struct { pm_raw_file_t *f; ino_t ino; uint32_t seen; } pm_raw_t;

static inline pm_raw_file_t *pm_raw_map(const char *path, int create, ino_t *ino) {
    int fd = open(path, (create ? O_RDWR | O_CREAT : O_RDWR) | O_CLOEXEC | O_NOFOLLOW, 0600);
    struct stat st;
    void *p = MAP_FAILED;
    if (fd < 0) return NULL;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && (st.st_size == (off_t)sizeof(pm_raw_file_t) || (create && !ftruncate(fd, sizeof(pm_raw_file_t)))))
        p = mmap(NULL, sizeof(pm_raw_file_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return NULL;
    if (ino) *ino = st.st_ino;
    return p;
}
/* The daemon: fb (RGB bytes, w x h) becomes the frame shown. was: the one before it, kept by the caller, or all of it is sent (all 1). Returns the cells changed. */
static inline int pm_raw_put(pm_raw_file_t *f, const uint8_t *fb, uint8_t *was, int w, int h, int all) {
    uint32_t seq = f->seq + 1;
    int n = 0;
    if (!seq) seq = 1;
    if (f->magic != PM_RAW_MAGIC || f->w != (uint32_t)w || f->h != (uint32_t)h) all = 1;
    for (int cy = 0; cy * PM_CELL_H < h && cy < PM_CELLS_Y; cy++)
        for (int cx = 0; cx * PM_CELL_W < w && cx < PM_CELLS_X; cx++) {
            int x = cx * PM_CELL_W, y = cy * PM_CELL_H, cw = w - x < PM_CELL_W ? w - x : PM_CELL_W, y1 = y + PM_CELL_H < h ? y + PM_CELL_H : h, j = y;
            size_t off = ((size_t)y * w + x) * 3, row = (size_t)w * 3;
            if (!all) while (j < y1 && !memcmp(fb + off + (size_t)(j - y) * row, was + off + (size_t)(j - y) * row, (size_t)cw * 3)) j++;
            if (j == y1) continue;
            for (j = y; j < y1; j++) {
                const uint8_t *s = fb + ((size_t)j * w + x) * 3;
                uint32_t *d = f->px + (size_t)j * 1280 + x;
                memcpy(was + ((size_t)j * w + x) * 3, s, (size_t)cw * 3);
                for (int i = 0; i < cw; i++, s += 3) d[i] = (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2];
            }
            __atomic_store_n(&f->cell[cy * PM_CELLS_X + cx], seq, __ATOMIC_RELEASE);
            n++;
        }
    if (!n) return 0;
    f->w = (uint32_t)w; f->h = (uint32_t)h; f->magic = PM_RAW_MAGIC;
    __atomic_store_n(&f->seq, seq, __ATOMIC_RELEASE);
    syscall(SYS_futex, &f->seq, FUTEX_WAKE, INT_MAX, NULL, NULL, 0);
    return n;
}
/* The shim: waits up to ms for a frame after the one it has seen. 1 there is one, 0 not yet, -1 no such file (it waited all the same). */
static inline int pm_raw_wait(pm_raw_t *r, const char *path, int ms) {
    struct timespec ts = { ms / 1000, ms % 1000 * 1000000L };
    struct stat st;
    int there = !stat(path, &st);
    if (r->f && (!there || st.st_ino != r->ino)) { munmap(r->f, sizeof *r->f); r->f = NULL; }
    if (!r->f && there && (r->f = pm_raw_map(path, 0, &r->ino))) r->seen = 0;
    if (!r->f) { nanosleep(&ts, NULL); return -1; }
    uint32_t seq = __atomic_load_n(&r->f->seq, __ATOMIC_ACQUIRE);
    if (seq != r->seen) return 1;
    syscall(SYS_futex, &r->f->seq, FUTEX_WAIT, seq, &ts, NULL, 0);
    return __atomic_load_n(&r->f->seq, __ATOMIC_ACQUIRE) != r->seen;
}
/* A part of the picture (0x00RRGGBB, stride in pixels) into the panel buffer through the rotation: in squares of 16, so that neither side jumps a line of
 * memory for each pixel. */
static inline void pm_fill_part(const uint32_t *px, int stride, int x0, int y0, int x1, int y1, int rot, uint8_t *buf, int pitch, int bw, int bh) {
    if (rot == 90 || rot == 270) { if (y1 > bw) y1 = bw; if (x1 > bh) x1 = bh; } else { if (x1 > bw) x1 = bw; if (y1 > bh) y1 = bh; }
    if (x1 <= x0 || y1 <= y0) return;   /* off a smaller panel */
    if (rot != 90 && rot != 270) {
        for (int y = y0; y < y1; y++) {
            uint32_t *d = (uint32_t *)(buf + (size_t)(rot == 180 ? bh - 1 - y : y) * pitch);
            if (rot == 180) for (int x = x0; x < x1; x++) d[bw - 1 - x] = px[(size_t)y * stride + x];
            else memcpy(d + x0, px + (size_t)y * stride + x0, (size_t)(x1 - x0) * 4);
        }
        return;
    }
    for (int ty = y0; ty < y1; ty += 16)
        for (int x = x0; x < x1; x++) {
            int e = ty + 16 < y1 ? ty + 16 : y1;
            uint32_t *d = (uint32_t *)(buf + (size_t)(rot == 90 ? bh - 1 - x : x) * pitch);
            const uint32_t *s = px + (size_t)ty * stride + x;
            if (rot == 90) for (int y = ty; y < e; y++, s += stride) d[y] = *s;
            else for (int y = ty; y < e; y++, s += stride) d[bw - 1 - y] = *s;
        }
}
/* The shim: what changed since the frame it showed last goes to the panel buffer. */
static inline void pm_raw_show(pm_raw_t *r, int rot, uint8_t *buf, int pitch, int bw, int bh) {
    pm_raw_file_t *f = r->f;
    uint32_t seq = __atomic_load_n(&f->seq, __ATOMIC_ACQUIRE);
    if (f->magic != PM_RAW_MAGIC) { r->seen = seq; return; }
    for (int cy = 0; cy < PM_CELLS_Y; cy++)
        for (int cx = 0; cx < PM_CELLS_X; cx++) {
            uint32_t c = __atomic_load_n(&f->cell[cy * PM_CELLS_X + cx], __ATOMIC_ACQUIRE);
            if (r->seen ? (int32_t)(c - r->seen) <= 0 : !c) continue;
            pm_fill_part(f->px, 1280, cx * PM_CELL_W, cy * PM_CELL_H, (cx + 1) * PM_CELL_W, (cy + 1) * PM_CELL_H, rot, buf, pitch, bw, bh);
        }
    r->seen = seq;
}

/* The picture (w x h, 0xRRGGBB) into a panel buffer (XR24, pitch in bytes) through the rotation. */
static inline void pm_fill(const uint32_t *px, int w, int h, int rot, uint8_t *buf, int pitch, int bw, int bh) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int bx, by;
            pm_to_buf(rot, bw, bh, x, y, &bx, &by);
            if (bx >= 0 && by >= 0 && bx < bw && by < bh) *(uint32_t *)(buf + (size_t)by * pitch + (size_t)bx * 4) = px[(size_t)y * w + x];
        }
}
#endif
