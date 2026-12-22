/* pmframe.h: what the full-screen app and the display-swap shim (modeslot/src/dispswap.c) share: reading the frame the Manager's daemon draws,
 * and the picture <-> panel mapping through the panel's rotation (the same as splash.c put() and screen.c touch_point(), measured on a Key 37). */
#ifndef PM_FRAME_H
#define PM_FRAME_H
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
#define PM_BACK_X 1092
#define PM_BACK_Y 748
#define PM_BACK_W 172
#define PM_BACK_H 46
static inline int pm_in_back(int x, int y) { return x >= PM_BACK_X - 8 && y >= PM_BACK_Y - 4; }

/* "EXIT" in a 8x8 bitmap font, drawn 3x, on a button over the picture (0xRRGGBB, w x h). For the shim, which has no font files of its own. */
static inline void pm_back_button(uint32_t *px, int w, int h) {
    static const uint8_t g[4][8] = {{0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xFE, 0}, {0xC6, 0x6C, 0x38, 0x38, 0x38, 0x6C, 0xC6, 0},
                                    {0x7C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7C, 0}, {0xFE, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0}};
    for (int y = PM_BACK_Y; y < PM_BACK_Y + PM_BACK_H && y < h; y++)
        for (int x = PM_BACK_X; x < PM_BACK_X + PM_BACK_W && x < w; x++) px[(size_t)y * w + x] = 0x444850;
    int tx = PM_BACK_X + (PM_BACK_W - 4 * 24 - 3 * 6) / 2, ty = PM_BACK_Y + (PM_BACK_H - 24) / 2;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 8; r++)
            for (int b = 0; b < 8; b++)
                if (g[c][r] >> (7 - b) & 1)
                    for (int dy = 0; dy < 3; dy++)
                        for (int dx = 0; dx < 3; dx++) {
                            int x = tx + c * 30 + b * 3 + dx, y = ty + r * 3 + dy;
                            if (x < w && y < h) px[(size_t)y * w + x] = 0xFFFFFF;
                        }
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
