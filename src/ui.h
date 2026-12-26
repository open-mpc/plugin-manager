/* The native screen's drawing kit (DESIGN.md "The native screen for 3.0"): a canvas of RGB bytes, boxes with rounded corners, text in
 * Titillium Web (stb_truetype) with an ellipsis, and chips that size to their text and wrap onto rows, with hit testing.
 * Header only; the including file defines STB_TRUETYPE_IMPLEMENTATION once (page.c does; tests/ui_test.c does). It allocates
 * the font files (ui_font_load) and one block of drawn letters (ui_glyph). A page is drawn whole for every change, while a finger scrolls too, on a
 * 32-bit MPC: letters and round corners are worked out once and kept, and boxes are filled by the line, not by the pixel. One thread draws. Sizes are pixel line heights from ascent to descent, as the skin's were. */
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

static void ui_span(uint8_t *d, int n, uint32_t rgb) {   /* n pixels of one colour */
    uint8_t a = (uint8_t)(rgb >> 16), b = (uint8_t)(rgb >> 8), c = (uint8_t)rgb;
    if (n <= 0) return;
    if (a == b && b == c) { memset(d, a, (size_t)n * 3); return; }
    int k = n < 8 ? n : 8;
    for (int i = 0; i < k; i++) { d[i * 3] = a; d[i * 3 + 1] = b; d[i * 3 + 2] = c; }
    for (; k < n; k *= 2) memcpy(d + (size_t)k * 3, d, (size_t)(n - k < k ? n - k : k) * 3);   /* the start, doubled until it is long enough */
}
static void ui_fill(ui_t *u, int x, int y, int w, int h, uint32_t rgb) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w < u->W ? x + w : u->W, y1 = y + h < u->H ? y + h : u->H;
    if (u->clip) { if (x0 < u->cx0) x0 = u->cx0; if (y0 < u->cy0) y0 = u->cy0; if (x1 > u->cx1) x1 = u->cx1; if (y1 > u->cy1) y1 = u->cy1; }
    if (x1 <= x0) return;
    for (int j = y0; j < y1; j++) {
        uint8_t *d = u->fb + ((size_t)j * u->W + x0) * 3;
        if (j == y0) ui_span(d, x1 - x0, rgb); else memcpy(d, d - (size_t)u->W * 3, (size_t)(x1 - x0) * 3);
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

/* How much of each pixel of a box's top left corner (r x r) is covered, 0..255: the whole box (ring 0) or its outline of that width. Worked out by
 * 4x4 samples, once for each radius and width. */
#define UI_CORNER_R 48
static const uint8_t *ui_corner(int r, int ring) {
    static struct { int r, ring; uint8_t a[UI_CORNER_R * UI_CORNER_R]; } c[24];
    static int n, at;
    for (int i = 0; i < n; i++) if (c[i].r == r && c[i].ring == ring) return c[i].a;
    int k = n < 24 ? n++ : (at = (at + 1) % 24);
    c[k].r = r; c[k].ring = ring;
    int rr = r > ring ? r - ring : 0;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            unsigned cov = 0, in = 0;
            for (int q = 0; q < 16; q++) {
                float dx = i + (q % 4 + .5f) / 4 - (r + .5f), dy = j + (q / 4 + .5f) / 4 - (r + .5f);
                cov += dx * dx + dy * dy <= (float)r * r;
            }
            if (ring > 0 && i >= ring && j >= ring) {   /* inside the box shrunk by ring: the same at that radius */
                int ii = i - ring, jj = j - ring;
                if (ii >= rr || jj >= rr) in = 16;
                else for (int q = 0; q < 16; q++) {
                    float dx = ii + (q % 4 + .5f) / 4 - (rr + .5f), dy = jj + (q / 4 + .5f) / 4 - (rr + .5f);
                    in += dx * dx + dy * dy <= (float)rr * rr;
                }
            }
            c[k].a[j * r + i] = (uint8_t)((cov > in ? cov - in : 0) * 255 / 16);
        }
    return c[k].a;
}
/* A rounded box (radius r) with smoothed corners. ring > 0: only the outline of that width. */
static void ui_rrect(ui_t *u, int x, int y, int w, int h, int r, uint32_t rgb, int ring) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (r > UI_CORNER_R) r = UI_CORNER_R;
    if (w <= 0 || h <= 0 || y >= u->H || y + h <= 0 || (u->clip && (y >= u->cy1 || y + h <= u->cy0 || x >= u->cx1 || x + w <= u->cx0))) return;
    if (ring > 0) {   /* the straight parts: four bars */
        ui_fill(u, x + r, y, w - 2 * r, ring, rgb); ui_fill(u, x + r, y + h - ring, w - 2 * r, ring, rgb);
        ui_fill(u, x, y + r, ring, h - 2 * r, rgb); ui_fill(u, x + w - ring, y + r, ring, h - 2 * r, rgb);
    } else {
        ui_fill(u, x + r, y, w - 2 * r, r, rgb); ui_fill(u, x, y + r, w, h - 2 * r, rgb); ui_fill(u, x + r, y + h - r, w - 2 * r, r, rgb);
    }
    if (r <= 0) return;
    const uint8_t *a = ui_corner(r, ring);
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++, a++) {
            if (!*a) continue;
            ui_px(u, x + i, y + j, rgb, *a); ui_px(u, x + w - 1 - i, y + j, rgb, *a);
            ui_px(u, x + i, y + h - 1 - j, rgb, *a); ui_px(u, x + w - 1 - i, y + h - 1 - j, rgb, *a);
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
/* A letter's advance in the font's units; asked of the font once */
static int ui_adv(const ui_t *u, int bold, uint32_t c) {
    static struct { const unsigned char *font; int16_t a[0x2200]; } k[2];
    const stbtt_fontinfo *f = &u->font[bold ? 1 : 0];
    int adv = 0, lsb, b = bold ? 1 : 0;
    if (c >= 0x2200) { stbtt_GetCodepointHMetrics(f, (int)c, &adv, &lsb); return adv; }
    if (k[b].font != f->data) { k[b].font = f->data; memset(k[b].a, 0xff, sizeof k[b].a); }
    if (k[b].a[c] < 0) { stbtt_GetCodepointHMetrics(f, (int)c, &adv, &lsb); k[b].a[c] = (int16_t)(adv < 0 ? 0 : adv); }
    return k[b].a[c];
}
static float ui_text_w(const ui_t *u, int bold, float height, const char *text, const char *stop) {
    float sc = ui_scale(&u->font[bold ? 1 : 0], height * UI_TEXT_SCALE), w = 0;
    for (const char *s = text; *s && (!stop || s < stop);) w += ui_adv(u, bold, ui_utf8(&s)) * sc;
    return w;
}

/* A letter drawn at a size, starting at a quarter of a pixel: kept, as the same few hundred come back on every page. When the block is full it starts
 * again. NULL: nothing to draw (a space, no memory). */
#define UI_GLYPHS 4096   /* a power of two */
#define UI_GLYPH_MEM (3 << 20)
typedef struct { uint32_t c; float sc; const unsigned char *font; int16_t w, h, x, y; uint8_t sub, used; uint32_t at; } ui_glyph_t;
static const ui_glyph_t *ui_glyph(const stbtt_fontinfo *f, float sc, uint32_t c, int sub, const uint8_t **bits) {
    static ui_glyph_t *t;
    static uint8_t *mem;
    static uint32_t fill, n;
    if (!t) { t = calloc(UI_GLYPHS, sizeof *t); mem = malloc(UI_GLYPH_MEM); if (!t || !mem) { free(t); free(mem); t = NULL; mem = NULL; return NULL; } }
    uint32_t sb; memcpy(&sb, &sc, 4);
    uint32_t h = (c * 2654435761u) ^ (sb * 40503u) ^ ((uint32_t)sub * 97u) ^ (uint32_t)((uintptr_t)f->data >> 4);
    h ^= h >> 15;
    ui_glyph_t *g;
    for (h &= UI_GLYPHS - 1; (g = &t[h])->used; h = (h + 1) & (UI_GLYPHS - 1))
        if (g->c == c && g->sc == sc && g->sub == sub && g->font == f->data) { *bits = mem + g->at; return g->w > 0 ? g : NULL; }
    int gw = 0, gh = 0, gx = 0, gy = 0;
    unsigned char *bm = stbtt_GetCodepointBitmapSubpixel(f, sc, sc, (float)sub / 4, 0, (int)c, &gw, &gh, &gx, &gy);
    if (!bm) gw = gh = 0;
    uint32_t size = (uint32_t)(gw * gh);
    if (n >= UI_GLYPHS * 3 / 4 || fill + size > UI_GLYPH_MEM) {
        memset(t, 0, UI_GLYPHS * sizeof *t); fill = n = 0;
        if (size > UI_GLYPH_MEM) { stbtt_FreeBitmap(bm, NULL); return NULL; }
        g = &t[h];
    }
    *g = (ui_glyph_t){ .c = c, .sc = sc, .font = f->data, .w = (int16_t)gw, .h = (int16_t)gh, .x = (int16_t)gx, .y = (int16_t)gy, .sub = (uint8_t)sub, .used = 1, .at = fill };
    if (bm) { memcpy(mem + fill, bm, size); stbtt_FreeBitmap(bm, NULL); }
    fill += size; n++;
    *bits = mem + g->at;
    return gw > 0 ? g : NULL;
}

/* The longest start of text that fits in maxw with "..." after it (the text itself when it fits); written into out. Returns the width. */
static float ui_fit(const ui_t *u, int bold, float height, const char *text, float maxw, char *out, size_t n) {
    float w = ui_text_w(u, bold, height, text, NULL);
    if (w <= maxw) { snprintf(out, n, "%s", text); return w; }
    float ell = ui_text_w(u, bold, height, "...", NULL), sc = ui_scale(&u->font[bold ? 1 : 0], height * UI_TEXT_SCALE), at = 0;
    const char *s = text, *last = text;
    while (*s) {
        at += ui_adv(u, bold, ui_utf8(&s)) * sc;
        if (at + ell > maxw) break;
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
    int base = (int)(y + asc * sc), cx0 = u->clip ? u->cx0 : 0, cy0 = u->clip ? u->cy0 : 0, cx1 = u->clip ? u->cx1 : u->W, cy1 = u->clip ? u->cy1 : u->H;
    if (cx0 < 0) cx0 = 0;
    if (cy0 < 0) cy0 = 0;
    if (cx1 > u->W) cx1 = u->W;
    if (cy1 > u->H) cy1 = u->H;
    if (y >= cy1 || y + h * 2 < cy0) return width;   /* scrolled out of its area */
    unsigned cr = rgb >> 16 & 255, cg = rgb >> 8 & 255, cb = rgb & 255;
    for (const char *s = text; *s;) {
        uint32_t c = ui_utf8(&s);
        int ix = (int)px, sub = (int)((px - ix) * 4);
        const uint8_t *bits;
        const ui_glyph_t *g = c == ' ' ? NULL : ui_glyph(f, sc, c, sub < 0 ? 0 : sub, &bits);
        if (g) {
            int gx = ix + g->x, gy = base + g->y, i0 = gx < cx0 ? cx0 - gx : 0, i1 = gx + g->w > cx1 ? cx1 - gx : g->w, j0 = gy < cy0 ? cy0 - gy : 0, j1 = gy + g->h > cy1 ? cy1 - gy : g->h;
            for (int j = j0; j < j1; j++) {
                const uint8_t *m = bits + j * g->w;
                uint8_t *d = u->fb + ((size_t)(gy + j) * u->W + gx + i0) * 3;
                for (int i = i0; i < i1; i++, d += 3) {
                    unsigned a = m[i], b;
                    if (!a) continue;
                    if (a == 255) { d[0] = (uint8_t)cr; d[1] = (uint8_t)cg; d[2] = (uint8_t)cb; continue; }
                    b = 255 - a;
                    d[0] = (uint8_t)((cr * a + d[0] * b + 127) * 257 >> 16); d[1] = (uint8_t)((cg * a + d[1] * b + 127) * 257 >> 16); d[2] = (uint8_t)((cb * a + d[2] * b + 127) * 257 >> 16);
                }
            }
        }
        px += ui_adv(u, bold, c) * sc;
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

/* A raw RGB tile (w x h x 3 bytes) at x, y, scaled to dw x dh (blended between pixels when the size differs): the catalog's thumbnails come in this form. */
static void ui_blit_rgb(ui_t *u, const uint8_t *src, int w, int h, int x, int y, int dw, int dh) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + dw < u->W ? x + dw : u->W, y1 = y + dh < u->H ? y + dh : u->H;
    if (u->clip) { if (x0 < u->cx0) x0 = u->cx0; if (y0 < u->cy0) y0 = u->cy0; if (x1 > u->cx1) x1 = u->cx1; if (y1 > u->cy1) y1 = u->cy1; }
    if (x1 <= x0 || dw > 1280) return;
    static struct { uint16_t a, b; uint8_t f; } col[1280];   /* for each column: the two it lies between (byte offsets), and how far (0..255) */
    if (w != dw || h != dh)
        for (int i = x0 - x; i < x1 - x; i++) {
            int fx = ((2 * i + 1) * w * 128) / dw - 128;   /* the pixel's centre in the picture, in 1/256 */
            if (fx < 0) fx = 0;
            int c = fx >> 8;
            col[i].a = (uint16_t)(c * 3); col[i].b = (uint16_t)((c + 1 < w ? c + 1 : c) * 3); col[i].f = (uint8_t)(fx & 255);
        }
    for (int j = y0 - y; j < y1 - y; j++) {
        uint8_t *d = u->fb + ((size_t)(y + j) * u->W + x0) * 3;
        if (w == dw && h == dh) { memcpy(d, src + ((size_t)j * w + (x0 - x)) * 3, (size_t)(x1 - x0) * 3); continue; }
        int fy = ((2 * j + 1) * h * 128) / dh - 128;
        if (fy < 0) fy = 0;
        int r0 = fy >> 8;
        unsigned v = fy & 255, nv = 256 - v;
        const uint8_t *a = src + (size_t)r0 * w * 3, *b = r0 + 1 < h ? a + w * 3 : a;
        for (int i = x0 - x; i < x1 - x; i++, d += 3) {
            unsigned ca = col[i].a, cb = col[i].b, g = col[i].f, ng = 256 - g;
            d[0] = (uint8_t)(((a[ca] * ng + a[cb] * g) * nv + (b[ca] * ng + b[cb] * g) * v) >> 16);
            d[1] = (uint8_t)(((a[ca + 1] * ng + a[cb + 1] * g) * nv + (b[ca + 1] * ng + b[cb + 1] * g) * v) >> 16);
            d[2] = (uint8_t)(((a[ca + 2] * ng + a[cb + 2] * g) * nv + (b[ca + 2] * ng + b[cb + 2] * g) * v) >> 16);
        }
    }
}
#endif
