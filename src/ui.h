/* The native screen's drawing kit (DESIGN.md "The native screen for 3.0"): a canvas of RGB bytes, boxes with rounded corners, text in
 * Titillium Web (stb_truetype) with an ellipsis, and chips that size to their text and wrap onto rows, with hit testing.
 * Header only; the including file defines STB_TRUETYPE_IMPLEMENTATION once (page.c does; tests/ui_test.c does). No allocation
 * except the font files, which ui_font_load reads. Sizes are pixel line heights from ascent to descent, as the skin's were. */
#ifndef PM_UI_H
#define PM_UI_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef __STB_INCLUDE_STB_TRUETYPE_H__   /* page.c has it already, with the implementation */
#include "vendor/stb_truetype.h"
#endif

typedef struct {
    uint8_t *fb;               /* W x H x 3, RGB */
    int W, H;
    stbtt_fontinfo font[2];    /* 0 regular (SemiBold), 1 bold */
    unsigned char *fdata[2];
    int fonts;
    int clip, cx0, cy0, cx1, cy1;   /* clip: draw only inside [cx0,cx1) x [cy0,cy1) (a scrolling area); 0: the whole picture */
} ui_t;
#define UI_IN(u, x, y) (!(u)->clip || ((x) >= (u)->cx0 && (x) < (u)->cx1 && (y) >= (u)->cy0 && (y) < (u)->cy1))
static void ui_clip(ui_t *u, int x, int y, int w, int h) { u->clip = 1; u->cx0 = x; u->cy0 = y; u->cx1 = x + w; u->cy1 = y + h; }
static void ui_noclip(ui_t *u) { u->clip = 0; }

static int ui_read_file(const char *path, unsigned char **out) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 && n < (8 << 20) ? malloc((size_t)n) : NULL;
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return -1; }
    fclose(f);
    *out = b;
    return 0;
}

static int ui_font_load(ui_t *u, const char *regular, const char *bold) {
    const char *p[2] = { regular, bold };
    for (int i = 0; i < 2; i++) {
        if (ui_read_file(p[i], &u->fdata[i]) || !stbtt_InitFont(&u->font[i], u->fdata[i], 0)) return -1;
        u->fonts++;
    }
    return 0;
}
__attribute__((unused)) static void ui_free(ui_t *u) { for (int i = 0; i < 2; i++) { free(u->fdata[i]); u->fdata[i] = NULL; } u->fonts = 0; }

static void ui_fill(ui_t *u, int x, int y, int w, int h, uint32_t rgb) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w < u->W ? x + w : u->W, y1 = y + h < u->H ? y + h : u->H;
    if (u->clip) { if (x0 < u->cx0) x0 = u->cx0; if (y0 < u->cy0) y0 = u->cy0; if (x1 > u->cx1) x1 = u->cx1; if (y1 > u->cy1) y1 = u->cy1; }
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) {
            uint8_t *d = u->fb + ((size_t)j * u->W + i) * 3;
            d[0] = (uint8_t)(rgb >> 16); d[1] = (uint8_t)(rgb >> 8); d[2] = (uint8_t)rgb;
        }
}

/* A pixel blended over what is there, a = 0..255 */
static void ui_px(ui_t *u, int x, int y, uint32_t rgb, unsigned a) {
    if (x < 0 || y < 0 || x >= u->W || y >= u->H || !a || !UI_IN(u, x, y)) return;
    uint8_t *d = u->fb + ((size_t)y * u->W + x) * 3;
    d[0] = (uint8_t)((((rgb >> 16) & 255) * a + d[0] * (255 - a)) / 255);
    d[1] = (uint8_t)((((rgb >> 8) & 255) * a + d[1] * (255 - a)) / 255);
    d[2] = (uint8_t)(((rgb & 255) * a + d[2] * (255 - a)) / 255);
}

/* A rounded box (radius r); the corners are smoothed by 4x4 coverage. ring > 0: only the outline of that width. */
static void ui_rrect(ui_t *u, int x, int y, int w, int h, int r, uint32_t rgb, int ring) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int cx = i < r ? r : i >= w - r ? w - 1 - r : -1, cy = j < r ? r : j >= h - r ? h - 1 - r : -1;
            unsigned cov = 16, covin = 0;
            if (cx >= 0 && cy >= 0) {   /* a corner: count the sub-samples inside the arc */
                cov = 0;
                for (int sy = 0; sy < 4; sy++)
                    for (int sx = 0; sx < 4; sx++) {
                        float dx = i + (sx + .5f) / 4 - (cx + .5f), dy = j + (sy + .5f) / 4 - (cy + .5f);
                        cov += dx * dx + dy * dy <= (float)r * r;
                    }
            }
            if (ring > 0) {   /* inside the box shrunk by ring: the same test at that radius */
                int ii = i - ring, jj = j - ring, ww = w - 2 * ring, hh = h - 2 * ring, rr = r > ring ? r - ring : 0;
                if (ii >= 0 && jj >= 0 && ii < ww && jj < hh) {
                    int cx2 = ii < rr ? rr : ii >= ww - rr ? ww - 1 - rr : -1, cy2 = jj < rr ? rr : jj >= hh - rr ? hh - 1 - rr : -1;
                    covin = 16;
                    if (cx2 >= 0 && cy2 >= 0) {
                        covin = 0;
                        for (int sy = 0; sy < 4; sy++)
                            for (int sx = 0; sx < 4; sx++) {
                                float dx = ii + (sx + .5f) / 4 - (cx2 + .5f), dy = jj + (sy + .5f) / 4 - (cy2 + .5f);
                                covin += dx * dx + dy * dy <= (float)rr * rr;
                            }
                    }
                }
                cov = cov > covin ? cov - covin : 0;
            }
            if (cov) ui_px(u, x + i, y + j, rgb, cov * 255 / 16);
        }
}

static uint32_t ui_utf8(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    uint32_t c = *p++;
    if (c >= 0xc0) {
        int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
        c &= 0x3f >> n;
        while (n-- && (*p & 0xc0) == 0x80) c = (c << 6) | (*p++ & 0x3f);
    }
    *s = (const char *)p;
    return c;
}

static float ui_scale(const stbtt_fontinfo *f, float height) {
    int asc, desc, gap;
    stbtt_GetFontVMetrics(f, &asc, &desc, &gap);
    return height / (float)(asc - desc);
}

#define UI_TEXT_SCALE 1.08f   /* every text a little larger than the sizes the screens name (read at arm's length on a 7" screen) */
static float ui_text_w(const ui_t *u, int bold, float height, const char *text, const char *stop) {
    const stbtt_fontinfo *f = &u->font[bold ? 1 : 0];
    float sc = ui_scale(f, height * UI_TEXT_SCALE), w = 0;
    for (const char *s = text; *s && (!stop || s < stop);) {
        int adv, lsb;
        stbtt_GetCodepointHMetrics(f, (int)ui_utf8(&s), &adv, &lsb);
        w += adv * sc;
    }
    return w;
}

/* The longest start of text that fits in maxw with "..." after it (the text itself when it fits); written into out. Returns the width. */
static float ui_fit(const ui_t *u, int bold, float height, const char *text, float maxw, char *out, size_t n) {
    float w = ui_text_w(u, bold, height, text, NULL);
    if (w <= maxw) { snprintf(out, n, "%s", text); return w; }
    float ell = ui_text_w(u, bold, height, "...", NULL);
    const char *s = text, *last = text;
    while (*s) {
        ui_utf8(&s);
        if (ui_text_w(u, bold, height, text, s) + ell > maxw) break;
        last = s;
    }
    size_t k = (size_t)(last - text);
    if (k > n - 4) k = n - 4;
    while (k > 0 && text[k - 1] == ' ') k--;
    memcpy(out, text, k);
    memcpy(out + k, "...", 4);
    return ui_text_w(u, bold, height, out, NULL);
}

/* Text with its box top-left at x, y and the line height h; cut with an ellipsis past maxw (0: no limit). align 0 left, 1 centre, 2 right
 * of maxw. Returns the width drawn. */
static float ui_text(ui_t *u, int x, int y, float h, int bold, uint32_t rgb, const char *text, float maxw, int align) {
    char cut[256];
    if (maxw > 0) { ui_fit(u, bold, h, text, maxw, cut, sizeof cut); text = cut; }
    const stbtt_fontinfo *f = &u->font[bold ? 1 : 0];
    float sc = ui_scale(f, h * UI_TEXT_SCALE), width = ui_text_w(u, bold, h, text, NULL), px = (float)x;
    if (maxw > 0 && align == 1) px += (maxw - width) / 2;
    else if (maxw > 0 && align == 2) px += maxw - width;
    int asc, desc, gap;
    stbtt_GetFontVMetrics(f, &asc, &desc, &gap);
    float base = y + asc * sc;
    for (const char *s = text; *s;) {
        uint32_t c = ui_utf8(&s);
        int adv, lsb, gw, gh, gx, gy;
        stbtt_GetCodepointHMetrics(f, (int)c, &adv, &lsb);
        unsigned char *bm = stbtt_GetCodepointBitmapSubpixel(f, sc, sc, px - (int)px, 0, (int)c, &gw, &gh, &gx, &gy);
        for (int j = 0; bm && j < gh; j++)
            for (int i = 0; i < gw; i++) ui_px(u, (int)px + gx + i, (int)base + gy + j, rgb, bm[j * gw + i]);
        if (bm) stbtt_FreeBitmap(bm, NULL);
        px += adv * sc;
    }
    return width;
}

/* ---- chips: a label, an optional count, an on or off look; laid out left to right and wrapped onto rows of the given width ---- */
#define UI_CHIP_MAX 40
typedef struct { char label[48]; int count; int on; int x, y, w, h, shown; } ui_chip_t;

/* Sizes every chip to its text (label, a gap, the count) with padding pad each side, and puts them in rows of at most maxw, rowh + gap
 * apart. At most maxrows rows: a chip that would start a further row is not shown (shown = 0). Returns the number shown. A chip wider
 * than maxw is cut to maxw. */
static int ui_chips_layout(const ui_t *u, ui_chip_t *c, int n, int x, int y, int maxw, int h, int pad, int gap, float fs, int maxrows) {
    int cx = 0, row = 0, shown = 0;
    for (int i = 0; i < n; i++) {
        char cnt[16] = "";
        if (c[i].count >= 0) snprintf(cnt, sizeof cnt, "%d", c[i].count);
        int w = (int)(ui_text_w(u, 1, fs, c[i].label, NULL) + 0.5f) + 2 * pad + (cnt[0] ? (int)(ui_text_w(u, 0, fs, cnt, NULL) + 0.5f) + pad / 2 + 4 : 0);
        if (w > maxw) w = maxw;
        if (cx > 0 && cx + w > maxw) { row++; cx = 0; }
        c[i].shown = row < maxrows;
        c[i].x = x + cx; c[i].y = y + row * (h + gap); c[i].w = w; c[i].h = h;
        cx += w + gap;
        shown += c[i].shown;
    }
    return shown;
}

static void ui_chips_draw(ui_t *u, const ui_chip_t *c, int n, int pad, float fs, uint32_t bg, uint32_t line, uint32_t on, uint32_t ink, uint32_t dim) {
    for (int i = 0; i < n; i++) {
        if (!c[i].shown) continue;
        ui_rrect(u, c[i].x, c[i].y, c[i].w, c[i].h, c[i].h / 2, c[i].on ? on : bg, 0);
        if (!c[i].on) ui_rrect(u, c[i].x, c[i].y, c[i].w, c[i].h, c[i].h / 2, line, 2);
        int ty = c[i].y + (c[i].h - (int)fs) / 2;
        char cnt[16] = "";
        if (c[i].count >= 0) snprintf(cnt, sizeof cnt, "%d", c[i].count);
        uint32_t onink = ((on >> 16 & 255) * 3 + (on >> 8 & 255) * 6 + (on & 255)) > 1400 ? 0x17181a : 0xf7f6f3;   /* dark on a light chip, light on a dark one */
        float tw = ui_text(u, c[i].x + pad, ty, fs, 1, c[i].on ? onink : ink, c[i].label, (float)(c[i].w - 2 * pad + 6), 0);   /* +6: a chip without a count is exactly as wide as its text, which the rounding then cut */
        if (cnt[0]) ui_text(u, c[i].x + pad + (int)tw + pad / 2 + 4, ty, fs, 0, c[i].on ? onink : dim, cnt, 0, 0);
    }
}

/* The shown chip at x, y, or -1 */
__attribute__((unused)) static int ui_chip_at(const ui_chip_t *c, int n, int x, int y) {
    for (int i = 0; i < n; i++)
        if (c[i].shown && x >= c[i].x && x < c[i].x + c[i].w && y >= c[i].y && y < c[i].y + c[i].h) return i;
    return -1;
}

/* A raw RGB tile (w x h x 3 bytes) at x, y, scaled to dw x dh by nearest neighbour; the catalog's thumbnails will come in this form. */
static void ui_blit_rgb(ui_t *u, const uint8_t *src, int w, int h, int x, int y, int dw, int dh) {
    for (int j = 0; j < dh; j++)
        for (int i = 0; i < dw; i++) {
            int xx = x + i, yy = y + j;
            if (xx < 0 || yy < 0 || xx >= u->W || yy >= u->H || !UI_IN(u, xx, yy)) continue;
            const uint8_t *s = src + ((size_t)(j * h / dh) * w + (size_t)(i * w / dw)) * 3;
            memcpy(u->fb + ((size_t)yy * u->W + xx) * 3, s, 3);
        }
}
#endif
