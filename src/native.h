/* The native DISCOVER screen (DESIGN.md "The native screen for 3.0"): draws an nview_t with ui.h and records what a tap on each part does.
 * A tap becomes "set this key to this value" on the engine, the same keys the skin page used (momentary ones are pressed and released);
 * the filter sheet uses keys of its own (flt_*, nv_kind<N>, sort_set<N>, style_set<N>, tag_set<N>, dev_set<N>, src_set<N>, az_set<N>). No engine access here: a snapshot in, a picture
 * and a list of hit areas out, so the host test can draw it and tap it. */
#ifndef PM_NATIVE_H
#define PM_NATIVE_H
#include "ui.h"
#include "nview.h"

static int nat_light;   /* the theme of the screen being drawn (the snapshot's) */
#define NAT_C(dark, light) ((uint32_t)(nat_light ? (light) : (dark)))
#define C_BG     NAT_C(0x131416, 0xe9e7e2)   /* the website's colours (tools/catalog_proto/app.css) */
#define C_PANEL  NAT_C(0x1d1e21, 0xf7f6f3)
#define C_LINE   NAT_C(0x3b3d43, 0xcdcac2)
#define C_INK    NAT_C(0xecebe7, 0x1b1c1f)
#define C_DIM    NAT_C(0x8f9198, 0x60636b)
#define C_MUTED  NAT_C(0xa3a5ab, 0x5d6068)
#define C_EDGE   NAT_C(0x2c2e33, 0xd8d5ce)   /* a panel's outline, a rule */
#define C_HOLD   NAT_C(0x2a2b2f, 0xdedbd4)   /* where a picture will be */
#define C_TRACK  NAT_C(0x1d1e21, 0xd8d5ce)   /* a scroll bar's track */
#define C_BAR    NAT_C(0x26272b, 0xdcd9d3)   /* the status bar: the website's sidebar, with its rule */
#define C_BARLINE NAT_C(0x3e4046, 0xc8c5be)
#define C_ACCENT 0xd63a30u                   /* the one main action, with white on it */
#define C_ACCTXT NAT_C(0xff7a72, 0xb8281f)   /* the accent as ink */
#define C_SOLID  C_INK                       /* what is chosen (a filter, a view): the page turned inside out, with C_BG on it */
#define C_RED    NAT_C(0xff7a72, 0xb8281f)
#define C_AMBER  0xe0a100u                   /* warnings only */
#define C_WARN   NAT_C(0xe0a100, 0x8a6200)
#define C_GREEN  NAT_C(0x5cc58a, 0x1f7a4a)
#define C_PURPLE NAT_C(0xc3a6ff, 0x6a3bd0)
#define C_BLUE   NAT_C(0x7fb5ff, 0x1d62c4)

/* Sizes. The panel is 7" on most MPCs, about 8.5 pixels a millimetre, read at arm's length with a finger to hit it: no text under 24 (ui_text's
 * height), what is read in a list 26 or more, and nothing to tap lower than 60 (7 mm), bar the buttons on a grid card and a section's head. */
#define FS_NAME  34   /* a plugin's name in a list, an option */
#define FS_BODY  28   /* running text, values */
#define FS_SMALL 26   /* the line under a name, labels */
#define FS_MIN   24   /* dense spots only: a grid card, the footer's second line */
#define NAT_BTN  64   /* a button's height */
#define NAT_FOOT 72   /* the footer */
#define NAT_LISTR 1168   /* where rows and text end, so that the scroll buttons never cover a button */
#define NAT_SHELFW (NAT_LISTR - 24)   /* a home shelf: three whole tiles, clear of the scroll buttons */
#define NAT_TILE_H 176   /* a home tile */
#define NAT_SHELVES 7   /* the home's rows of tiles */
typedef struct { int x, y, w, h; char key[24], val[8]; int momentary, r; } nhit_t;   /* r: how round its corners are, for the look of a press */
typedef struct {
    nhit_t hit[200]; int nhit;
    /* a thumbnail for a plugin id: RGB bytes with its size, or NULL (the screen then shows initials) */
    const uint8_t *(*tile)(void *ud, const char *id, int large, int *w, int *h);
    void *tile_ud;
    int fit;   /* rows the list had room for at the last draw */
    /* scrolling: the host sets sy / sx before native_draw (pixels, clamped by it to max_y / max_sx from the last draw) */
    int sy, sx[NAT_SHELVES];
    int max_y, max_sx[NAT_SHELVES];   /* how far the page and each shelf can scroll */
    int vp_y0, vp_y1;              /* the area sy scrolls (0, 0: nothing scrolls vertically) */
    int shelf_y0[NAT_SHELVES], shelf_y1[NAT_SHELVES];  /* the rows of tiles on the home that swipe sideways, in the order drawn (0: none) */
    int pos_a, pos_b, pos_n;       /* the list's visible rows a..b of n, for the footer */
    int hdr_h;                     /* the list: the height of the chips above its first row (they scroll away with it) */
    int list_view;                 /* the host's: 0 the grid (three a line), 1 the list */
    int item_h, cols;              /* the last draw's: a line's height and how many plugins it holds */
    int sel;                       /* the host's: the card the data wheel is on, 1 the first; 0 none */
    int nsel, sel_first;           /* the draw's: how many cards the wheel can go to (0: it scrolls instead), and the first one wholly in view */
    int sel_top, sel_h;            /* where the highlighted card is, from the top of the scrolled page */
    int sel_shelf, sel_left, sel_w;/* on a home shelf (else -1): which, and where in its row */
    char sel_key[24];              /* the hit key that opens it */
} native_t;
#define NAT_RH 116                  /* a list row, with its gap */
#define NAT_GRID_H 192              /* a line of the grid, with its gap */

static void nat_hit(native_t *n, int x, int y, int w, int h, const char *key, const char *val, int momentary) {
    if (n->nhit >= (int)(sizeof n->hit / sizeof *n->hit)) return;
    nhit_t *t = &n->hit[n->nhit++];
    t->x = x; t->y = y; t->w = w; t->h = h; t->momentary = momentary; t->r = 10;
    snprintf(t->key, sizeof t->key, "%s", key);
    snprintf(t->val, sizeof t->val, "%s", val);
}
/* the topmost hit area at x, y, or NULL (later ones are drawn over earlier ones) */
static const nhit_t *nat_at(const native_t *n, int x, int y) {
    for (int i = n->nhit - 1; i >= 0; i--)
        if (x >= n->hit[i].x && x < n->hit[i].x + n->hit[i].w && y >= n->hit[i].y && y < n->hit[i].y + n->hit[i].h) return &n->hit[i];
    return NULL;
}

/* keep the hit areas added since from inside [y0, y1) (what scrolled out of its area cannot be tapped) and inside [x0, x1) */
static void nat_clamp_hits(native_t *n, int from, int x0, int x1, int y0, int y1) {
    for (int i = from; i < n->nhit; i++) {
        nhit_t *h = &n->hit[i];
        int xa = h->x < x0 ? x0 : h->x, xb = h->x + h->w > x1 ? x1 : h->x + h->w, ya = h->y < y0 ? y0 : h->y, yb = h->y + h->h > y1 ? y1 : h->y + h->h;
        if (xb <= xa || yb <= ya) { h->w = h->h = 0; continue; }
        h->x = xa; h->w = xb - xa; h->y = ya; h->h = yb - ya;
    }
}

static void nat_button(ui_t *u, native_t *n, int x, int y, int w, int h, const char *label, uint32_t bg, uint32_t ink, int ring, const char *key, const char *val, int mom) {
    if (ring) { ui_rrect(u, x, y, w, h, h / 2, C_PANEL, 0); ui_rrect(u, x, y, w, h, h / 2, bg, 2); }
    else ui_rrect(u, x, y, w, h, h / 2, bg, 0);
    int fs = h >= 72 ? 32 : h >= 56 ? FS_SMALL : FS_MIN;
    ui_text(u, x, y + (h - fs) / 2 - 1, (float)fs, 1, ink, label, (float)w, 1);
    if (key && key[0]) { nat_hit(n, x, y, w, h, key, val ? val : "1", mom); n->hit[n->nhit - 1].r = h / 2; }
}

static void nat_initials(const char *name, char *b) {
    int k = 0, word = 1;
    for (const char *c = name; *c && k < 2; c++) {
        int al = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z');
        if (al && word) { b[k++] = (*c >= 'a' && *c <= 'z') ? (char)(*c - 32) : *c; word = 0; }
        else if (*c == ' ' || *c == '-' || *c == '_') word = 1;
    }
    if (!k) b[k++] = '?';
    b[k] = 0;
}

/* a picture box: the tile scaled to the box, or the initials on a dark tile */
static void nat_thumb(ui_t *u, native_t *n, const char *id, const char *name, int x, int y, int w, int h, int large) {
    int tw = 0, th = 0;
    const uint8_t *px = n->tile ? n->tile(n->tile_ud, id, large, &tw, &th) : NULL;
    if (px && tw > 0 && th > 0) ui_blit_rgb(u, px, tw, th, x, y, w, h);
    else {
        char ini[4];
        nat_initials(name, ini);
        ui_rrect(u, x, y, w, h, 6, C_HOLD, 0);
        ui_text(u, x, y + (h - 34) / 2, 34, 1, C_INK, ini, (float)w, 1);
    }
}

static const char *nat_state_label(int s, uint32_t *bg, uint32_t *ink, int *ring) {   /* a row's button: outlines, filled only once it is queued */
    *ring = 1; *ink = C_INK; *bg = C_LINE;
    switch (s) {
    case 1: *bg = C_MUTED; return "INSTALL";
    case 2: *ink = C_ACCTXT; *bg = C_ACCENT; return "UPDATE";
    case 3: *ink = C_DIM; return "INSTALLED";
    case 4: case 5: *ring = 0; *ink = 0xffffff; *bg = C_ACCENT; return "QUEUED";
    case 6: *ring = 0; *ink = 0xffffff; *bg = C_ACCENT; return "REMOVING";
    case 7: *ink = C_DIM; return "DISABLED";
    case 9: *bg = C_MUTED; return "REGISTER";
    case 10: *ring = 0; *ink = 0xffffff; *bg = C_ACCENT; return "QUEUED";
    default: return NULL;
    }
}

/* the data wheel's highlight: a ring round the card */
static void nat_ring(ui_t *u, int x, int y, int w, int h) { ui_rrect(u, x - 2, y - 2, w + 4, h + 4, 12, C_INK, 4); }
static void nat_select(ui_t *u, native_t *n, int x, int y, int w, int h, int top, int shelf, int left, const char *key) {
    nat_ring(u, x, y, w, h);
    n->sel_top = top; n->sel_h = h; n->sel_shelf = shelf; n->sel_left = left; n->sel_w = w;
    snprintf(n->sel_key, sizeof n->sel_key, "%s", key);
}
static void nat_sel_reset(native_t *n) { n->nsel = n->sel_first = n->sel_top = n->sel_h = n->sel_left = n->sel_w = 0; n->sel_shelf = -1; n->sel_key[0] = 0; }
/* a small x, for "take this away" */
static void nat_cross(ui_t *u, int cx, int cy, int r, uint32_t col) {
    for (int i = -r; i <= r; i++) { ui_fill(u, cx + i - 2, cy + i, 4, 1, col); ui_fill(u, cx + i - 2, cy - i, 4, 1, col); }
}

/* downloads, likes and "works for me": a small picture and the number each, what is 0 left out. Returns the width; draw 0 only measures. */
static void nat_count(int v, char *b, size_t n) {
    if (v >= 10000) snprintf(b, n, "%dk", v / 1000);
    else if (v >= 1000) snprintf(b, n, "%d.%dk", v / 1000, v % 1000 / 100);
    else snprintf(b, n, "%d", v);
}
/* The counts' pictures, drawn as smooth shapes: how much of each pixel is inside, by 4x4 samples, worked out once for each picture and size.
 * The shapes are on a 24x24 grid: a downloads arrow over its tray and a tick as round-ended strokes, a filled heart. */
#define NAT_ICON_MAX 32
static float nat_seg2(float px, float py, float ax, float ay, float bx, float by) {   /* squared distance from a point to a stroke */
    float dx = bx - ax, dy = by - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float ex = px - ax - t * dx, ey = py - ay - t * dy;
    return ex * ex + ey * ey;
}
static int nat_inside(int kind, float x, float y) {
    static const float down[4][4] = { { 12, 3, 12, 15 }, { 6.5f, 10, 12, 15.5f }, { 17.5f, 10, 12, 15.5f }, { 4, 21, 20, 21 } };
    static const float tick[2][4] = { { 3.5f, 13, 9, 18.5f }, { 9, 18.5f, 20.5f, 5.5f } };
    if (kind == 1) {   /* (a^2 + b^2 - 1)^3 <= a^2 b^3 */
        float a = (x - 12) / 9.6f, b = (11 - y) / 9.0f, c = a * a + b * b - 1;
        return c * c * c <= a * a * b * b * b;
    }
    const float (*s)[4] = kind ? tick : down;
    for (int k = 0; k < (kind ? 2 : 4); k++)
        if (nat_seg2(x, y, s[k][0], s[k][1], s[k][2], s[k][3]) <= 1.6f * 1.6f) return 1;
    return 0;
}
static void nat_icon(ui_t *u, int x, int y, int sz, int kind, uint32_t rgb) {   /* kind: 0 downloads, 1 likes, 2 works */
    static struct { int sz; uint8_t a[NAT_ICON_MAX * NAT_ICON_MAX]; } c[3][2];
    int slot = sz > 20;
    if (sz > NAT_ICON_MAX) sz = NAT_ICON_MAX;
    if (c[kind][slot].sz != sz) {
        for (int j = 0; j < sz; j++)
            for (int i = 0; i < sz; i++) {
                int in = 0;
                for (int q = 0; q < 16; q++) in += nat_inside(kind, (i + (q % 4 + .5f) / 4) * 24 / sz, (j + (q / 4 + .5f) / 4) * 24 / sz);
                c[kind][slot].a[j * sz + i] = (uint8_t)(in * 255 / 16);
            }
        c[kind][slot].sz = sz;
    }
    for (int j = 0; j < sz; j++)
        for (int i = 0; i < sz; i++) ui_px(u, x + i, y + j, rgb, c[kind][slot].a[j * sz + i]);
}
static int nat_signals(ui_t *u, int x, int y, int downloads, int likes, int works, int big, int draw) {
    /* big: 0 a grid card, else a list row or a home tile */
    int v[3] = { downloads, likes, works }, at = x, sz = big ? 26 : 20, fs = big ? FS_SMALL : FS_MIN, off = (fs - sz) / 2 + (big ? 3 : 4);
    uint32_t col[3] = { C_DIM, C_RED, C_GREEN };
    for (int k = 0; k < 3; k++) {
        if (v[k] <= 0) continue;
        char b[16];
        nat_count(v[k], b, sizeof b);
        if (draw) nat_icon(u, at, y + off, sz, k, col[k]);
        at += sz + 7;
        float w = draw ? ui_text(u, at, y, (float)fs, 1, C_MUTED, b, 0, 0) : ui_text_w(u, 1, (float)fs, b, NULL);
        at += (int)w + 16;
    }
    return at > x ? at - x - 16 : 0;
}

static int nat_para(ui_t *u, int x, int y, int w, float fs, int bold, uint32_t col, const char *text, int maxlines, int lh);
static void nat_footer(ui_t *u, native_t *n, const nview_t *v, int Hc, int paging) {
    int fy = Hc - NAT_FOOT;
    ui_fill(u, 0, fy, u->W, NAT_FOOT, C_BAR);
    ui_fill(u, 0, fy, u->W, 1, C_BARLINE);
    int fx = 1256;
    if (v->apply) {
        static const char *al[5] = { "", "APPLY", "PREPARING...", "RESTART MPC", "RETRY" };
        fx -= 220;
        nat_button(u, n, fx, fy + 6, 220, 60, al[v->apply], C_ACCENT, 0xffffff, 0, v->apply == 2 ? "" : "apply", "1", 1);
        fx -= 10;
    }
    if (paging && v->updates > 0 && !v->home) { fx -= 200; nat_button(u, n, fx, fy + 6, 200, 60, "UPDATE ALL", C_ACCENT, C_ACCTXT, 1, "update_all", "1", 1); fx -= 10; }
    if (paging && !v->home && n->pos_n > 0) {   /* where in the list; TOP when scrolled down */
        char pg[48];
        snprintf(pg, sizeof pg, "%d\xe2\x80\x93%d of %d", n->pos_a, n->pos_b, n->pos_n);
        int pw = (int)ui_text_w(u, 1, FS_BODY, pg, NULL) + 2;
        fx -= pw + 8;
        ui_text(u, fx, fy + 21, FS_BODY, 1, C_INK, pg, 0, 0);
    }
    /* the status, in what the buttons leave: one line, or two smaller ones (a warning must be read to its end) */
    int sw = fx - 24 - 20;
    uint32_t sc = v->status_kind == 2 ? C_RED : C_MUTED;
    if (ui_text_w(u, 0, FS_SMALL, v->status, NULL) <= (float)sw) ui_text(u, 24, fy + 22, FS_SMALL, 0, sc, v->status, (float)sw, 0);
    else nat_para(u, 24, fy + 7, sw, FS_MIN, 0, sc, v->status, 2, 29);
}

/* a scroll button: one arrow a row, two a page, one against a bar the end; dimmed when there is nowhere to go */
enum { ARROW_ROW, ARROW_PAGE, ARROW_END };
static void nat_arrow(ui_t *u, native_t *n, int x, int y, int bh, int up, int kind, int live, const char *key) {
    uint32_t ink = live ? C_INK : C_DIM;
    int bw = 72, cx = x + bw / 2, th = kind == ARROW_PAGE ? 15 : 20, gh = kind == ARROW_PAGE ? 2 * th + 4 : kind == ARROW_END ? th + 9 : th, gy = y + (bh - gh) / 2;
    ui_rrect(u, x, y, bw, bh, 14, C_LINE, 0);
    if (kind == ARROW_END) { ui_fill(u, cx - 19, up ? gy : gy + th + 4, 39, 5, ink); if (up) gy += 9; }
    for (int k = 0; k <= (kind == ARROW_PAGE); k++, gy += th + 4)
        for (int r = 0; r < th; r++) { int w = r * 19 / (th - 1); ui_fill(u, cx - w, up ? gy + r : gy + th - 1 - r, 2 * w + 1, 1, ink); }
    nat_hit(n, x, y, bw, bh, key, "1", 1);
    n->hit[n->nhit - 1].r = 14;
}
static void nat_bar(ui_t *u, const native_t *n, int x, int top, int h, int sy) {   /* where in the page */
    int th = h * h / (h + n->max_y);
    if (th < 40) th = 40;
    ui_fill(u, x, top, 4, h, C_TRACK);
    ui_fill(u, x, top + (h - th) * (sy > n->max_y ? n->max_y : sy) / n->max_y, 4, th, C_DIM);
}
/* every page that scrolls, at the right, beside what scrolls: up to the top, a page and a row, then down a row, a page and to the end. They share the
 * height, up to 84 each; a page too low for six keeps the four without the rows. */
static void nat_ends(ui_t *u, native_t *n, int top, int h, int sy) {
    static const struct { const char *key; int up, kind; } b[6] = { {"scroll_top", 1, ARROW_END}, {"scroll_pgup", 1, ARROW_PAGE}, {"scroll_up", 1, ARROW_ROW},
                                                                   {"scroll_down", 0, ARROW_ROW}, {"scroll_pgdn", 0, ARROW_PAGE}, {"scroll_end", 0, ARROW_END} };
    if (n->max_y <= 0) return;
    nat_bar(u, n, 1268, top, h, sy);
    int rows = h >= 6 * 64 + 5 * 10, cnt = rows ? 6 : 4, gap = 10, bh = (h - (cnt - 1) * gap) / cnt, y = top;
    if (bh > 84) bh = 84;
    for (int i = 0; i < 6; i++) {
        if (!rows && b[i].kind == ARROW_ROW) continue;
        nat_arrow(u, n, 1184, y, bh, b[i].up, b[i].kind, b[i].up ? sy > 0 : sy < n->max_y, b[i].key);
        y += bh + gap;
    }
}

/* word-wrapped text (a '\n' ends a line); at most maxlines, the last one cut with "..." when there is more. Returns the y below it. */
static int nat_para(ui_t *u, int x, int y, int w, float fs, int bold, uint32_t col, const char *text, int maxlines, int lh) {
    char line[320] = "";
    int lines = 0;
    const char *p = text;
    while (*p && lines < maxlines) {
        while (*p == ' ') p++;
        if (*p == '\n') { if (*line) { ui_text(u, x, y, fs, bold, col, line, (float)w, 0); y += lh; lines++; line[0] = 0; } p++; continue; }
        const char *e = p;
        while (*e && *e != ' ' && *e != '\n') e++;
        char t[700];
        snprintf(t, sizeof t, "%s%s%.*s", line, *line ? " " : "", (int)(e - p), p);
        if (*line && ui_text_w(u, bold, fs, t, NULL) > (float)w) {
            int last = lines + 1 >= maxlines;
            if (last) snprintf(t, sizeof t, "%s...", line); else snprintf(t, sizeof t, "%s", line);
            ui_text(u, x, y, fs, bold, col, t, (float)w, 0);
            y += lh; lines++;
            if (last) return y;
            snprintf(line, sizeof line, "%.*s", (int)(e - p), p);
        } else snprintf(line, sizeof line, "%.*s", (int)sizeof line - 1, t);
        p = e;
    }
    if (*line && lines < maxlines) { ui_text(u, x, y, fs, bold, col, line, (float)w, 0); y += lh; }
    return y;
}

/* the height nat_para would take (same wrapping, nothing drawn) */
static int nat_para_h(const ui_t *u, int w, float fs, int bold, const char *text, int maxlines, int lh) {
    char line[320] = "";
    int lines = 0;
    const char *p = text;
    while (*p && lines < maxlines) {
        while (*p == ' ') p++;
        if (*p == '\n') { if (*line) { lines++; line[0] = 0; } p++; continue; }
        const char *e = p;
        while (*e && *e != ' ' && *e != '\n') e++;
        char t[700];
        snprintf(t, sizeof t, "%s%s%.*s", line, *line ? " " : "", (int)(e - p), p);
        if (*line && ui_text_w(u, bold, fs, t, NULL) > (float)w) { lines++; snprintf(line, sizeof line, "%.*s", (int)(e - p), p); }
        else snprintf(line, sizeof line, "%.*s", (int)sizeof line - 1, t);
        p = e;
    }
    if (*line && lines < maxlines) lines++;
    return lines * lh;
}

/* One plugin's details (the same things the skin page shows): picture and facts on the left; the actions, text, notes and tags on the right.
 * Keys are the skin page's own: d_back, d_act, d_more, d_reinstall, d_remove, d_tag1..8. */
static void native_draw_detail(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    nat_sel_reset(n);
    const ndet_t *d = &v->d;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    nat_button(u, n, 24, y, 160, NAT_BTN, "BACK", C_LINE, C_INK, 1, "d_back", "1", 1);
    /* the actions, right to left */
    {
        int rx = 1256;
        uint32_t bg, ink; int ring;
        if (d->state == 8) {   /* its menu is open */
            rx -= 130; nat_button(u, n, rx, y, 130, NAT_BTN, "CLOSE", C_LINE, C_INK, 1, "d_more", "1", 1); rx -= 12;
            rx -= 160; nat_button(u, n, rx, y, 160, NAT_BTN, "REMOVE", C_RED, C_RED, 1, "d_remove", "1", 1); rx -= 12;
            rx -= 190; nat_button(u, n, rx, y, 190, NAT_BTN, "REINSTALL", C_ACCENT, 0xffffff, 0, "d_reinstall", "1", 1);
        } else {
            const char *lab = nat_state_label(d->state, &bg, &ink, &ring);
            if (d->installed) { rx -= 130; nat_button(u, n, rx, y, 130, NAT_BTN, "MORE", C_LINE, C_INK, 1, "d_more", "1", 1); rx -= 12; }
            if (d->state == 1 || d->state == 2) { bg = C_ACCENT; ink = 0xffffff; ring = 0; }   /* the details' one action: filled */
            if (lab) { rx -= 190; nat_button(u, n, rx, y, 190, NAT_BTN, lab, bg, ink, ring, d->state == 3 ? "" : "d_act", "1", 1); }
        }
    }
    int hx = 24 + 160 + 18, hw = (d->state == 8 ? 1256 - 504 : 1256 - 332) - 18 - hx;   /* clear of the buttons */
    ui_text(u, hx, y - 8, 42, 1, C_INK, d->name, (float)hw, 0);
    ui_text(u, hx, y + 37, FS_SMALL, 0, C_MUTED, d->by, (float)hw, 0);
    y += NAT_BTN + 18;
    /* the body scrolls (sy) under the header and above the footer */
    int vtop = y, vh = Hc - NAT_FOOT - vtop, hit0 = n->nhit;
    n->vp_y0 = vtop; n->vp_y1 = vtop + vh;
    int sy = n->sy < 0 ? 0 : n->sy;
    y = vtop - sy;
    ui_clip(u, 0, vtop, u->W, vh);
    /* left: the picture and the facts */
    int lx = 24, lw = 520, top = y;
    nat_thumb(u, n, d->id, d->name, lx, y, lw, 250, 1);
    y += 250 + 16;
    if (d->ndev > 1) {   /* the way to the rest of what this developer made */
        char lab[64];
        snprintf(lab, sizeof lab, "All %d by %s", d->ndev, d->dev);
        nat_button(u, n, lx, y, lw, NAT_BTN, lab, C_MUTED, C_INK, 1, "d_dev", "1", 1);
        y += NAT_BTN + 18;
    }
    int lend;
    {
        struct { const char *l; const char *val; uint32_t col; } f[9] = {
            { "VERSION", d->ver, C_INK }, { "CHANNEL", d->chan, !strcmp(d->chan, "Beta") ? C_WARN : C_INK },
            { "SIZE", d->size, C_INK }, { "RELEASED", d->released, C_INK },
            { "DOWNLOADS", d->downloads, C_INK }, { "CPU", d->cpu, d->cpuk == 3 ? C_RED : d->cpuk == 2 ? C_WARN : d->cpuk == 1 ? C_GREEN : C_DIM },
            { "TESTED ON", d->tested, d->tested_ok ? C_GREEN : C_DIM }, { d->social[0] ? "COMMUNITY" : NULL, d->social, C_INK }, { NULL, NULL, 0 } };
        for (int i = 0; f[i].l; i++) {   /* two a line; the last two, which are longer, a line each */
            int wide = i >= 6, fx = lx + (wide ? 0 : i % 2 * 264), fy = y + (wide ? i - 3 : i / 2) * 78;
            ui_text(u, fx, fy, FS_MIN, 1, C_DIM, f[i].l, 0, 0);
            ui_text(u, fx, fy + 28, 30, 1, f[i].col, f[i].val, wide ? lw : 254, 0);
        }
        lend = y + (f[7].l ? 5 : 4) * 78;
    }
    /* right: the text */
    int rx = 572, rw = NAT_LISTR - 572;
    y = top;
    if (d->closed || d->devs) {   /* the box is as tall as its lines: measured first (draw 0), then drawn */
        int h1 = nat_para_h(u, rw - 32, FS_SMALL, 1, d->closed1, 4, 34), h2 = d->closed2[0] ? nat_para_h(u, rw - 32, FS_SMALL, 0, d->closed2, 4, 34) + 2 : 0;
        int bh = 10 + h1 + h2 + 8;
        uint32_t col = d->closed ? C_PURPLE : C_WARN;
        ui_rrect(u, rx, y, rw, bh, 10, C_PANEL, 0);
        ui_rrect(u, rx, y, rw, bh, 10, col, 2);
        int ty = nat_para(u, rx + 16, y + 10, rw - 32, FS_SMALL, 1, col, d->closed1, 4, 34);
        if (d->closed2[0]) nat_para(u, rx + 16, ty + 2, rw - 32, FS_SMALL, 0, C_MUTED, d->closed2, 4, 34);
        y += bh + 14;
    }
    y = nat_para(u, rx, y, rw, 32, 0, C_INK, d->summary, 20, 44) + 20;
    if (d->wnk == 1 && d->wn[0]) {
        ui_text(u, rx, y, FS_MIN, 1, C_DIM, d->wn_head, (float)rw, 0);
        y = nat_para(u, rx, y + 34, rw, FS_BODY, 0, C_MUTED, d->wn, 14, 38) + 20;
    }
    if (d->ntags > 0) {
        ui_text(u, rx, y, FS_MIN, 1, C_DIM, d->tags_head, (float)rw, 0);
        y += 36;
        ui_chip_t tc[8];
        for (int i = 0; i < d->ntags && i < 8; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", d->tag[i]); tc[i].count = -1; }
        int shown = ui_chips_layout(u, tc, d->ntags, rx, y, rw, 60, 20, 12, FS_SMALL, 8);
        ui_chips_draw(u, tc, d->ntags, 20, FS_SMALL, C_PANEL, C_LINE, C_SOLID, C_INK, C_DIM);
        for (int i = 0; i < shown; i++) { char key[24]; snprintf(key, sizeof key, "d_tag%d", i + 1); nat_hit(n, tc[i].x, tc[i].y, tc[i].w, tc[i].h, key, "1", 1); if (tc[i].y + tc[i].h > y) y = tc[i].y + tc[i].h; }
    }
    ui_noclip(u);
    nat_clamp_hits(n, hit0, 0, u->W, vtop, vtop + vh);
    {
        int end = (lend > y ? lend : y) + sy - vtop + 16;   /* the content's height, from the body's top */
        n->max_y = end > vh ? end - vh : 0;
        nat_ends(u, n, vtop, vh, sy > n->max_y ? n->max_y : sy);
    }
    nat_footer(u, n, v, Hc, 0);
}

/* The whole DISCOVER screen into u (W x Hc: the part above the tab bar). Returns nothing; n->hit is rebuilt. */
/* a listed app or controller script: what it is, where it goes, and its one action (the list row's own key) */
static void native_draw_app(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    nat_sel_reset(n);
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    nat_button(u, n, 24, 12, 160, NAT_BTN, "BACK", C_LINE, C_INK, 1, "app_back", "1", 1);
    uint32_t bg, ink; int ring;
    const char *lab = nat_state_label(v->app.state, &bg, &ink, &ring);
    int rx = 1256 - 210;
    if (v->app.state == 3 || v->app.state == 2) {   /* installed, update waiting or not: it can be removed (a second tap) */
        nat_button(u, n, rx, 12, 210, NAT_BTN, "REMOVE", C_ACCENT, C_ACCTXT, 1, "app_remove", "1", 1);
        rx -= 210 + 12;
    }
    if (lab && v->app.state != 3) nat_button(u, n, rx, 12, 210, NAT_BTN, lab, bg, ink, ring, "app_act", "1", 1);
    ui_text(u, 202, 4, 42, 1, C_INK, v->app.title, 590, 0);
    ui_text(u, 202, 49, FS_SMALL, 0, C_MUTED, v->app.by, 590, 0);
    int y = 104;
    if (v->app.ver[0]) { ui_text(u, 24, y, FS_SMALL, 1, C_DIM, v->app.ver, 1200, 0); y += 40; }
    y = nat_para(u, 24, y, 1232, 32, 0, C_INK, v->app.text, 8, 44) + 20;
    if (v->app.link[0]) { ui_text(u, 24, y, FS_SMALL, 0, C_ACCTXT, v->app.link, 1232, 0); y += 38; }
    nat_para(u, 24, y, 1232, FS_SMALL, 0, C_MUTED, v->app.note, 3, 35);
    nat_footer(u, n, v, Hc, 0);
}
static void native_draw(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    nat_sel_reset(n);
    if (v->app.n) { nat_light = v->light; native_draw_app(u, n, v, Hc); return; }
    nat_light = v->light;
    if (v->det) { native_draw_detail(u, n, v, Hc); return; }
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    /* the top row: whose this is (on the home and MANAGE) or the way back home, the search, the filters, grid or list, refresh */
    int x = 24;
    if (v->home) {
        ui_rrect(u, 26, y + 25, 14, 14, 7, C_ACCENT, 0);
        ui_text(u, 52, y + 3, FS_MIN, 1, C_MUTED, "OPEN MPC", 0, 0);
        ui_text(u, 52, y + 30, FS_SMALL, 1, C_INK, "PLUGIN MANAGER", 0, 0);
        x = 52 + (int)ui_text_w(u, 1, FS_SMALL, "PLUGIN MANAGER", NULL) + 24;
    } else if (!v->manage) { nat_button(u, n, x, y, 130, NAT_BTN, "HOME", C_LINE, C_INK, 1, "home_show", "1", 1); x += 142; }
    int rx = 1256 - 160;
    nat_button(u, n, rx, y, 160, NAT_BTN, "REFRESH", C_LINE, C_INK, 1, "refresh", "1", 1);   /* read the catalog and the drive again */
    if (!v->home) {
        rx -= 12 + 200;
        /* one pill, the chosen half filled inside it: it reads as one or the other */
        ui_rrect(u, rx, y, 200, NAT_BTN, NAT_BTN / 2, C_PANEL, 0);
        ui_rrect(u, rx, y, 200, NAT_BTN, NAT_BTN / 2, C_MUTED, 2);
        ui_rrect(u, rx + (n->list_view ? 100 : 6), y + 6, 94, NAT_BTN - 12, (NAT_BTN - 12) / 2, C_SOLID, 0);
        for (int i = 0; i < 2; i++) {
            ui_text(u, rx + i * 100, y + (NAT_BTN - FS_SMALL) / 2 - 1, FS_SMALL, 1, (n->list_view != 0) == i ? C_BG : C_INK, i ? "LIST" : "GRID", 100, 1);
            nat_hit(n, rx + i * 100, y, 100, NAT_BTN, i ? "view_list" : "view_grid", "1", 1);
            n->hit[n->nhit - 1].r = NAT_BTN / 2;
        }
    }
    {
        char fl[24];
        if (v->nflt) snprintf(fl, sizeof fl, "FILTERS  %d", v->nflt); else snprintf(fl, sizeof fl, "FILTERS");
        rx -= 12 + 180;
        nat_button(u, n, rx, y, 180, NAT_BTN, fl, v->nflt ? C_SOLID : C_MUTED, v->nflt ? C_BG : C_INK, !v->nflt, "flt_open", "1", 1);
        int sw = rx - 12 - x;
        ui_rrect(u, x, y, sw, NAT_BTN, NAT_BTN / 2, C_PANEL, 0);
        ui_rrect(u, x, y, sw, NAT_BTN, NAT_BTN / 2, C_LINE, 2);
        ui_text(u, x + 26, y + 16, 30, 0, v->query[0] ? C_INK : C_MUTED, v->query[0] ? v->query : "Search plugins", (float)(sw - (v->query[0] ? 96 : 46)), 0);
        if (v->query[0]) { nat_cross(u, x + sw - 36, y + NAT_BTN / 2, 9, C_MUTED); nat_hit(n, x + sw - 72, y, 72, NAT_BTN, "q_clear", "1", 1); nat_hit(n, x, y, sw - 72, NAT_BTN, "search_btn", "1", 1); }
        else nat_hit(n, x, y, sw, NAT_BTN, "search_btn", "1", 1);
    }
    y += NAT_BTN + 12;

    if (v->home) {
        /* the kind pads and the shelves are one tall page under the top row */
        int ctop = y - 6, vh = Hc - NAT_FOOT - ctop, hit0 = n->nhit;
        int sy = n->sy < 0 ? 0 : n->sy;
        n->vp_y0 = ctop; n->vp_y1 = ctop + vh;
        y = ctop + 6 - sy;
        static const char *kn[6] = { "Instruments", "Effects", "MIDI", "Addins", "Apps", "Controllers" };
        static const int kk[6] = { 1, 2, 4, 3, 5, 6 };
        static const uint32_t kc[6] = { 0xe0342c, 0xf0a830, 0x7fd6a8, 0xc3a6ff, 0x7fb5ff, 0xff8fb8 };
        ui_clip(u, 0, ctop, u->W, vh);
        for (int i = 0; i < 6; i++) {
            int pw = (NAT_SHELFW - 5 * 12) / 6, px = 24 + i * (pw + 12), ph = 92;
            char key[24], cnt[16];
            ui_rrect(u, px, y, pw, ph, 10, C_PANEL, 0);
            ui_rrect(u, px, y, pw, ph, 10, C_EDGE, 2);
            ui_fill(u, px + 14, y + ph - 10, pw - 28, 4, kc[i]);
            ui_text(u, px + 14, y + 10, 30, 1, C_INK, kn[i], (float)(pw - 28), 0);
            snprintf(cnt, sizeof cnt, "%d", v->kind_n[kk[i]]);
            ui_text(u, px + 14, y + 44, FS_SMALL, 1, nat_light ? C_MUTED : kc[i], cnt, (float)(pw - 28), 0);
            snprintf(key, sizeof key, "hk_open%d", kk[i]);
            nat_hit(n, px, y, pw, ph, key, "1", 1);
            if (n->sel == i + 1) nat_select(u, n, px, y, pw, ph, y - (ctop - sy), -1, 0, key);
        }
        n->nsel = 6;
        if (y >= ctop) n->sel_first = 1;
        nat_clamp_hits(n, hit0, 0, u->W, ctop, ctop + vh);
        y += 92 + 22;
        /* in the catalog site's order: picks, trending, new this week, recently updated, the starter packs; a shelf with nothing is left out */
        int sec = 0;
        for (int row = 0; row < NAT_SHELVES; row++) {
            const ntile_t *t;
            const char *head;
            char fmt[16];
            int nt;
            if (row == 0) { t = v->picks; nt = v->npicks; head = "PICKS"; snprintf(fmt, sizeof fmt, "hp_t"); }
            else if (row == 2) { t = v->news; nt = v->nnews; head = v->news_head[0] ? v->news_head : "NEW THIS WEEK"; snprintf(fmt, sizeof fmt, "hn_t"); }
            else {
                int e = row == 1 ? 0 : row - 2;
                t = v->extra[e].t; nt = v->extra[e].n; head = v->extra[e].head;
                snprintf(fmt, sizeof fmt, "hx%c_t", (char)('0' + e));
            }
            if (nt <= 0) continue;
            int tw = 372, th = NAT_TILE_H, gap = 14, ntiles = nt < NV_TILES ? nt : NV_TILES;
            ui_text(u, 24, y, FS_SMALL, 1, C_MUTED, head, 900, 0);
            if (row == 2) { int b0 = n->nhit; nat_button(u, n, NAT_LISTR - 210, y - 12, 210, 48, "SEE ALL NEW", C_LINE, C_INK, 1, "hn_all", "1", 1); nat_clamp_hits(n, b0, 0, u->W, ctop, ctop + vh); }
            y += 42;
            int cy0 = y > ctop ? y : ctop, cy1 = y + th < ctop + vh ? y + th : ctop + vh, shit0 = n->nhit, sel0 = n->nsel;
            n->nsel += ntiles;
            if (!n->sel_first && y >= ctop && y + th <= ctop + vh) n->sel_first = sel0 + 1;
            if (n->sel > sel0 && n->sel <= sel0 + ntiles) {   /* told even when it is out of view: the host scrolls to it */
                char key[24];
                snprintf(key, sizeof key, "%.8s%d", fmt, n->sel - sel0);
                n->sel_top = y - (ctop - sy); n->sel_h = th; n->sel_shelf = sec; n->sel_left = (n->sel - sel0 - 1) * (tw + gap); n->sel_w = tw;
                snprintf(n->sel_key, sizeof n->sel_key, "%s", key);
            }
            if (cy1 > cy0) { n->shelf_y0[sec] = cy0; n->shelf_y1[sec] = cy1; }
            n->max_sx[sec] = ntiles * (tw + gap) - gap - NAT_SHELFW > 0 ? ntiles * (tw + gap) - gap - NAT_SHELFW : 0;
            int sx = n->sx[sec] < 0 ? 0 : n->sx[sec] > n->max_sx[sec] ? n->max_sx[sec] : n->sx[sec];
            if (cy1 > cy0) {
                ui_clip(u, 12, cy0, NAT_LISTR + 4 - 12, cy1 - cy0);
                for (int i = 0; i < ntiles; i++) {
                    int tx = 24 + i * (tw + gap) - sx;
                    char key[24];
                    if (tx + tw < 12 || tx > NAT_LISTR) continue;
                    ui_rrect(u, tx, y, tw, th, 10, C_PANEL, 0);
                    ui_rrect(u, tx, y, tw, th, 10, C_EDGE, 2);
                    nat_thumb(u, n, t[i].id, t[i].title, tx + 12, y + 12, 176, 88, 1);
                    /* beside the picture: the title and whose it is under it. Under them both: the counts in one row, then when it was added
                     * or updated with the tags. */
                    char who[100];
                    snprintf(who, sizeof who, "%s", t[i].sub);
                    char *when = strstr(who, "  \xc2\xb7  ");
                    if (when) { *when = 0; when += 6; }
                    int ty = nat_para(u, tx + 200, y + 8, 164, 30, 1, C_INK, t[i].title, 2, 31);
                    ui_text(u, tx + 200, ty, FS_MIN, 0, C_INK, who, 164, 0);
                    if (t[i].badge[0]) { int bw = (int)ui_text_w(u, 1, FS_MIN, t[i].badge, NULL) + 24; ui_rrect(u, tx + 18, y + 62, bw, 32, 16, C_ACCENT, 0); ui_text(u, tx + 18, y + 65, FS_MIN, 1, 0xffffff, t[i].badge, (float)bw, 1); }
                    nat_signals(u, tx + 14, y + 108, t[i].downloads, t[i].likes, t[i].works, 1, 1);
                    char foot[220];
                    snprintf(foot, sizeof foot, "%s%s%s", when ? when : "", when && t[i].meta[0] ? "  \xc2\xb7  " : "", t[i].meta);
                    ui_text(u, tx + 14, y + 142, FS_MIN, 0, C_MUTED, foot, 346, 0);
                    snprintf(key, sizeof key, "%.8s%d", fmt, i + 1);
                    nat_hit(n, tx, y, tw, th, key, "1", 1);
                    if (n->sel == sel0 + i + 1) nat_ring(u, tx, y, tw, th);
                }
                nat_clamp_hits(n, shit0, 12, NAT_LISTR, cy0, cy1);
                ui_clip(u, 0, ctop, u->W, vh);
            }
            if (n->max_sx[sec] > 0) {   /* where in the row: a thin bar under it */
                int tw2 = NAT_SHELFW, bar = tw2 * tw2 / (tw2 + n->max_sx[sec]);
                ui_fill(u, 24, y + th + 6, tw2, 4, C_EDGE);
                ui_fill(u, 24 + (tw2 - bar) * sx / n->max_sx[sec], y + th + 6, bar, 4, C_DIM);
            }
            y += NAT_TILE_H + 24;
            sec++;
        }
        ui_noclip(u);
        n->max_y = y + sy - (ctop + vh) > 0 ? y + sy - (ctop + vh) : 0;
        nat_ends(u, n, ctop, vh, sy);
        n->item_h = NAT_RH;
    } else {
        /* what is chosen and the rows are one tall page that scrolls by sy under the top row and above the footer; the filters themselves are in
         * their sheet (nat_filters), so the page is the plugins */
        int ctop = y, vh = Hc - NAT_FOOT - ctop, hit0 = n->nhit;
        int sy = n->sy < 0 ? 0 : n->sy;
        n->vp_y0 = ctop; n->vp_y1 = ctop + vh;
        ui_clip(u, 0, ctop, u->W, vh);
        y = ctop - sy;
        if (v->manage) {
            static const char *pn[2] = { "Installed", "Updates" };
            for (int i = 0; i < 2; i++) {
                int pw = (NAT_LISTR - 24 - 12) / 2, px = 24 + i * (pw + 12), sel = v->manage == i + 1, cnt = i ? v->updates : v->installed;
                uint32_t col = i ? C_ACCTXT : C_GREEN;
                char num[16];
                ui_rrect(u, px, y, pw, 72, 10, C_PANEL, 0);
                ui_rrect(u, px, y, pw, 72, 10, sel ? C_INK : C_EDGE, 2);
                ui_fill(u, px + 14, y + 62, pw - 28, sel ? 5 : 3, col);
                ui_text(u, px + 18, y + 14, 32, 1, sel ? C_INK : C_MUTED, pn[i], 300, 0);
                snprintf(num, sizeof num, "%d", cnt);
                ui_text(u, px + pw - 18 - 100, y + 14, 32, 1, col, num, 100, 2);
                nat_hit(n, px, y, pw, 72, i ? "m_upd" : "m_inst", "1", 1);
            }
            y += 72 + 12;
        }
        /* what is chosen, in words, with one tap to clear it */
        if (v->nflt || v->query[0]) {
            char crumb[400];
            size_t o = 0;
            static const char *kl[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
#define CRUMB(...) do { if (o < sizeof crumb) o += (size_t)snprintf(crumb + o, sizeof crumb - o, __VA_ARGS__); } while (0)
            CRUMB("%s", kl[v->kind]);
            if (v->style[0]) CRUMB("  \xe2\x80\xba  %s", v->style);
            if (v->tag[0]) CRUMB("  \xe2\x80\xba  #%s", v->tag);
            if (v->dev[0]) CRUMB("  \xe2\x80\xba  by %s", v->dev);
            if (v->srcf) CRUMB("  \xe2\x80\xba  %s source", v->srcf == 1 ? "open" : "closed");
            if (v->azf) CRUMB("  \xe2\x80\xba  %c", v->azf);
            if (v->query[0]) CRUMB("  \xe2\x80\xba  \xe2\x80\x9c%s\xe2\x80\x9d", v->query);
#undef CRUMB
            ui_text(u, 24, y + 14, FS_BODY, 0, C_MUTED, crumb, NAT_LISTR - 24 - 150 - 20, 0);
            nat_button(u, n, NAT_LISTR - 150, y, 150, 60, "CLEAR", C_LINE, C_INK, 1, "filters_clear", "1", 1);
            y += 60 + 12;
        }
        /* the plugins: after the filters, one tall page of lines (a grid of three, or one a line); the engine sent the window v->first.. */
        int cols = n->list_view ? 1 : 3, ih = n->list_view ? NAT_RH : NAT_GRID_H, rows_y = y;
        int lines = (v->total + cols - 1) / cols;
        n->item_h = ih;
        n->cols = cols;
        n->hdr_h = rows_y - (ctop - sy);
        n->fit = vh / ih < 1 ? 1 : vh / ih;
        n->max_y = n->hdr_h + lines * ih - vh > 0 ? n->hdr_h + lines * ih - vh : 0;
        if (sy > n->max_y) sy = n->max_y;
        n->pos_n = v->total;
        n->pos_a = v->total ? (sy > n->hdr_h ? (sy - n->hdr_h) / ih : 0) * cols + 1 : 0;
        { int rel = sy + vh - n->hdr_h; n->pos_b = v->total && rel > 8 ? ((rel - 8) / ih + 1) * cols : 0; if (n->pos_b > v->total) n->pos_b = v->total; }
        n->nsel = v->total;
        if (v->total) {
            int f = (sy > n->hdr_h ? (sy - n->hdr_h + ih - 1) / ih : 0) * cols;
            n->sel_first = (f < v->total ? f : v->total - 1) + 1;
        }
        if (n->sel > 0 && n->sel <= v->total) {
            n->sel_top = n->hdr_h + (n->sel - 1) / cols * ih; n->sel_h = ih;
            snprintf(n->sel_key, sizeof n->sel_key, "row%d_open", n->sel);
        }
        for (int i = 0; i < v->nrow; i++) {
            const nrow_t *r = &v->row[i];
            int at = v->first + i, ry = rows_y + (at / cols) * ih, rhit0 = n->nhit;
            char key[24], open[24], ver[60];
            if (ry + ih < ctop || ry > ctop + vh) continue;
            snprintf(open, sizeof open, "row%d_open", at + 1);
            snprintf(key, sizeof key, "row%d_act", at + 1);
            const char *actkey = key;
            uint32_t bg, ink; int ring;
            const char *lab = nat_state_label(r->state, &bg, &ink, &ring);
            char rm[24];
            snprintf(rm, sizeof rm, "row%d_remove", at + 1);
            if (v->manage && r->state == 3) { lab = "REMOVE"; bg = C_ACCENT; ink = C_ACCTXT; ring = 1; actkey = rm; }   /* MANAGE: removed from the card (queued; APPLY does it) */
            int also_rm = r->state == 2 && (v->manage || r->app);   /* one with an update offers both */
            snprintf(ver, sizeof ver, "%s%s%s", r->from[0] && r->from[0] != ' ' ? r->from : "", r->from[0] && r->from[0] != ' ' ? "  \xe2\x86\x92  " : "", r->ver);
            const char *flag = r->closed ? "CLOSED" : r->devs ? (r->devs == 2 ? "NATIVE" : "ROOT") : r->chan == 2 ? "BETA" : r->cpu ? "CPU" : NULL;
            uint32_t flagc = r->closed ? C_PURPLE : r->devs || r->chan == 2 ? C_WARN : C_RED;
            const char *meta = r->meta;   /* the CLOSED tag says it once: the line under the name need not say it again */
            if (r->closed && !strncmp(meta, "Closed source  \xc2\xb7  ", 19)) meta += 19;
            int ch = ih - 10, cw = (NAT_LISTR - 24 - 2 * 12) / 3, gx = cols == 1 ? 24 : 24 + (at % 3) * (cw + 12);
            if (cols == 1) cw = NAT_LISTR - 24;
            ui_rrect(u, gx, ry, cw, ch, 10, C_PANEL, 0);
            ui_rrect(u, gx, ry, cw, ch, 10, C_EDGE, 2);
            nat_hit(n, gx, ry, cw, ch, open, "1", 1);
            if (cols == 1) {
                nat_thumb(u, n, r->id, r->name, gx + 12, ry + 13, 160, 80, 0);
                int rx2 = gx + cw - 14;
                if (lab) { rx2 -= 176; nat_button(u, n, rx2, ry + (ch - NAT_BTN) / 2, 176, NAT_BTN, lab, bg, ink, ring, actkey, "1", 1); rx2 -= 14; }
                if (also_rm) { rx2 -= 150; nat_button(u, n, rx2, ry + (ch - NAT_BTN) / 2, 150, NAT_BTN, "REMOVE", C_MUTED, C_INK, 1, rm, "1", 1); rx2 -= 14; }
                float vw = ui_text_w(u, 1, FS_SMALL, ver, NULL);
                ui_text(u, rx2 - (int)vw, ry + 17, FS_SMALL, 1, C_INK, ver, 0, 0);
                int sw2 = nat_signals(u, 0, 0, r->downloads, r->likes, r->works, 1, 0), low = sw2;
                nat_signals(u, rx2 - sw2, ry + 60, r->downloads, r->likes, r->works, 1, 1);
                if (flag) { int fw = (int)ui_text_w(u, 1, FS_MIN, flag, NULL); low += fw + (sw2 ? 16 : 0); ui_text(u, rx2 - low, ry + 61, FS_MIN, 1, flagc, flag, 0, 0); }
                int tx = gx + 12 + 160 + 16;   /* each line runs up to what is at its own right */
                ui_text(u, tx, ry + 11, FS_NAME, 1, C_INK, r->name, (float)(rx2 - (int)vw - 20 - tx), 0);
                ui_text(u, tx, ry + 59, FS_BODY, 0, C_MUTED, meta, (float)(rx2 - low - 20 - tx), 0);
            } else {
                nat_thumb(u, n, r->id, r->name, gx + 12, ry + 10, 136, 68, 0);
                nat_para(u, gx + 160, ry + 6, cw - 160 - 10, FS_BODY, 1, C_INK, r->name, 2, 35);
                int tx = gx + 14, ty = ry + 81;   /* the flag, or the versions of an update, then whose it is */
                if (flag) tx += (int)ui_text(u, tx, ty, FS_MIN, 1, flagc, flag, 0, 0) + 10;
                if (r->from[0] && r->from[0] != ' ') tx += (int)ui_text(u, tx, ty, FS_MIN, 1, C_INK, ver, (float)(gx + cw - 12 - tx), 0) + 10;
                if (gx + cw - 12 - tx > 40) ui_text(u, tx, ty, FS_MIN, 0, C_MUTED, meta, (float)(gx + cw - 12 - tx), 0);
                int by = ry + ch - 10 - 56;
                if (also_rm) nat_button(u, n, gx + 12, by, 144, 56, "REMOVE", C_MUTED, C_INK, 1, rm, "1", 1);
                else nat_signals(u, gx + 14, by + 15, r->downloads, r->likes, r->works, 0, 1);
                if (lab) nat_button(u, n, gx + cw - 12 - 156, by, 156, 56, lab, bg, ink, ring, actkey, "1", 1);
            }
            nat_clamp_hits(n, rhit0, 0, u->W, ctop, ctop + vh);
            if (n->sel == at + 1) nat_ring(u, gx, ry, cw, ch);
        }
        ui_noclip(u);
        nat_clamp_hits(n, hit0, 0, u->W, ctop, ctop + vh);
        nat_ends(u, n, ctop, vh, sy);
        if (v->nrow == 0) ui_text(u, 24, y + 32, 32, 0, C_MUTED, v->manage && (v->query[0] || v->nflt)
                                  ? "Nothing installed matches: clear the search or filters" : v->manage == 2 ? "Everything is up to date" : v->manage && v->kind == 5 ? "No launcher apps installed" : v->manage && v->kind == 6 ? "No controller scripts installed"
                                  : v->manage ? "No catalog plugins installed yet"
                                  : v->kind == 5 ? "No MPC apps listed yet" : v->kind == 6 ? "No controller scripts listed yet" : "Nothing matches: change the filters or clear them", 1130, 0);
    }
    nat_footer(u, n, v, Hc, 1);
}
/* ---- SETTINGS, LOCATIONS, PATCHES and ABOUT ---- */

static void nat_card(ui_t *u, int y, int h) {
    ui_rrect(u, 24, y, 1232, h, 10, C_PANEL, 0);
    ui_rrect(u, 24, y, 1232, h, 10, C_EDGE, 2);
}
/* a settings row: its name and what it does, the value, one button */
static void nat_setting(ui_t *u, native_t *n, int y, const char *title, const char *desc, const char *value, const char *button, const char *key) {
    nat_card(u, y, 108);
    ui_text(u, 44, y + 12, 32, 1, C_INK, title, 420, 0);
    ui_text(u, 44, y + 59, FS_SMALL, 0, C_MUTED, desc, 1000, 0);
    if (value) ui_text(u, 760, y + 15, FS_BODY, 1, C_INK, value, 284, 2);
    nat_button(u, n, 1066, y + 22, 172, NAT_BTN, button, C_MUTED, C_INK, 1, key, "1", 1);
}
/* page arrows at the right of a sheet's heading */
static void nat_pager(ui_t *u, native_t *n, int pages, const char *page, const char *prev, const char *next) {
    if (!pages) return;
    nat_button(u, n, 1256 - 84, 10, 84, 60, ">", C_LINE, C_INK, 1, next, "1", 1);
    ui_text(u, 1256 - 84 - 110, 25, FS_BODY, 1, C_INK, page, 100, 1);
    nat_button(u, n, 1256 - 84 - 110 - 94, 10, 84, 60, "<", C_LINE, C_INK, 1, prev, "1", 1);
}

static void native_draw_sheet(ui_t *u, native_t *n, const nview_t *v, const nsheet_t *s, int Hc) {
    nat_sel_reset(n);
    nat_light = v->light;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    static const char *head[5] = { "", "Settings", "Install locations", "Patches to MPC", "About" };
    int y = 80;
    ui_text(u, 24, 16, 42, 1, C_INK, head[s->kind], 700, 0);
    if (s->kind == SHEET_SETTINGS) {
        if (s->theme_can) { nat_setting(u, n, y, "Theme", "Light or dark, on every page at once.", s->theme, "CHANGE", "theme_btn"); y += 116; }
        nat_setting(u, n, y, "Beta plugins", "Show beta releases in Discover. Plugins you have installed always show.", s->beta, "CHANGE", "set_beta_btn"); y += 116;
        nat_setting(u, n, y, "Background server", "Serve the plugin list on your network whenever MPC is on.", s->server, "CHANGE", "set_bgsrv_btn");
        if (s->url[0]) ui_text(u, 340, y + 16, FS_SMALL, 1, C_MUTED, s->url, 420, 0);
        y += 116;
        nat_setting(u, n, y, "Image cache", "MPC's skin cache fills up and then plugin screens draw black. Clearing restarts MPC.", s->cache, "CLEAR", "set_cache_btn"); y += 116;
        nat_setting(u, n, y, "About", "Version, this MPC, credits and licences.", NULL, "OPEN", "nav_about");
    } else if (s->kind == SHEET_ABOUT) {
        nat_button(u, n, 1256 - 170, 10, 170, 60, "BACK", C_LINE, C_INK, 1, "nav_settings", "1", 1);
        const char *lab[3] = { "VERSION", "INSTALLED COPY", "THIS MPC" }, *val[3] = { s->ver, s->inst, s->mpc };
        for (int i = 0; i < 3; i++, y += 114) {
            nat_card(u, y, 104);
            ui_text(u, 44, y + 12, FS_MIN, 1, C_MUTED, lab[i], 0, 0);
            ui_text(u, 44, y + 50, 32, 1, C_INK, val[i], 1190, 0);
        }
        nat_card(u, y, 136);
        ui_text(u, 44, y + 12, FS_MIN, 1, C_MUTED, "CREDITS AND LICENCES", 0, 0);
        nat_para(u, 44, y + 48, 1190, FS_SMALL, 0, C_MUTED, "Built on poloq's mpc-vst-manager (MIT). Addin support: jacob-sabella. Plugin licences are on each plugin.\ngithub.com/open-mpc/mpc-vst-plugins  -  NOTICE.md lists every licence.", 3, 38);
        if (s->net[0]) ui_text(u, 560, 26, FS_SMALL, 0, C_MUTED, s->net, 500, 2);
    } else if (s->kind == SHEET_LOCATIONS) {
        nat_pager(u, n, s->pages, s->page, "loc_prev", "loc_next");
        nat_button(u, n, s->pages ? 1256 - 84 - 110 - 94 - 190 : 1256 - 170, 10, 170, 60, "RESCAN", C_LINE, C_INK, 1, "loc_rescan", "1", 1);
        for (int i = 0; i < 4; i++) {
            const nloc_t *l = &s->loc[i];
            if (!l->vis) continue;
            char key[24];
            nat_card(u, y, 128);
            ui_text(u, 44, y + 8, 30, 1, C_INK, l->name, 810, 0);
            ui_text(u, 44, y + 48, FS_SMALL, 0, C_DIM, l->info, 810, 0);
            ui_text(u, 44, y + 86, FS_SMALL, 0, C_MUTED, l->state, 900, 0);
            int rx = 1232;
            if (l->ok) {
                const char *t = l->ok == 1 ? "OK" : l->ok == 3 ? "NEW" : "NOT USABLE";
                uint32_t c = l->ok == 1 ? C_GREEN : l->ok == 3 ? C_WARN : C_RED;
                int w = (int)ui_text_w(u, 1, FS_MIN, t, NULL);
                ui_text(u, rx - w, y + 12, FS_MIN, 1, c, t, 0, 0);
                rx -= w + 24;
            }
            if (l->def) { int w = (int)ui_text_w(u, 1, FS_MIN, "DEFAULT", NULL); ui_text(u, rx - w, y + 12, FS_MIN, 1, C_ACCTXT, "DEFAULT", 0, 0); }
            if (l->bar > 0) { ui_rrect(u, 880, y + 48, 352, 6, 3, C_TRACK, 0); int w = 352 * (l->bar > 20 ? 20 : l->bar) / 20; ui_rrect(u, 880, y + 48, w, 6, 3, C_MUTED, 0); }
            if (l->canpick) { snprintf(key, sizeof key, "loc%d_pick", i + 1); nat_button(u, n, 1002, y + 62, 238, 56, "MAKE DEFAULT", C_MUTED, C_INK, 1, key, "1", 1); }
            else if (l->canreg) { snprintf(key, sizeof key, "loc%d_reg", i + 1); nat_button(u, n, 972, y + 62, 268, 56, l->canreg == 2 ? "QUEUED - CANCEL" : "REGISTER", l->canreg == 2 ? C_ACCENT : C_MUTED, l->canreg == 2 ? C_ACCTXT : C_INK, 1, key, "1", 1); }
            y += 136;
        }
    } else if (s->kind == SHEET_PATCHES) {
        nat_pager(u, n, s->pages, s->page, "pat_prev", "pat_next");
        static const char *pill[7] = { "", "NOT CHECKED", "STOCK", "APPLIED", "NOT SUPPORTED", "OTHER DEVICE", "CHECK FAILED" };
        static const char *act[5] = { "", "APPLY", "UNDO", "CONFIRM APPLY", "CONFIRM UNDO" };
        for (int i = 0; i < 3; i++) {
            const npat_t *p = &s->pat[i];
            if (!p->vis) continue;
            char key[24];
            nat_card(u, y, 178);
            ui_text(u, 44, y + 8, 30, 1, C_INK, p->title, 930, 0);
            ui_text(u, 44, y + 46, FS_SMALL, 0, C_MUTED, p->s1, 930, 0);
            ui_text(u, 44, y + 76, FS_SMALL, 0, C_MUTED, p->s2, 930, 0);
            ui_text(u, 44, y + 110, FS_MIN, 0, C_DIM, p->meta, 930, 0);
            ui_text(u, 44, y + 140, FS_MIN, 0, C_DIM, p->forw, 930, 0);
            if (p->pill > 0 && p->pill < 7) ui_text(u, 1000, y + 11, FS_MIN, 1, p->pill == 3 ? C_GREEN : p->pill >= 4 ? C_WARN : C_DIM, pill[p->pill], 236, 2);
            if (p->canchk) { snprintf(key, sizeof key, "pat%d_chk", i + 1); nat_button(u, n, 992, y + 48, 248, 56, p->canchk == 2 ? "CHECK AGAIN" : "CHECK", C_MUTED, C_INK, 1, key, "1", 1); }
            if (p->canact > 0 && p->canact < 5) { snprintf(key, sizeof key, "pat%d_act", i + 1); nat_button(u, n, 992, y + 112, 248, 56, act[p->canact], C_ACCENT, p->canact >= 3 ? 0xffffff : C_ACCTXT, p->canact < 3, key, "1", 1); }
            y += 184;
        }
    }
    nat_footer(u, n, v, Hc, 0);
    if ((s->kind == SHEET_LOCATIONS || s->kind == SHEET_PATCHES) && s->foot[0] && Hc - NAT_FOOT - 30 >= y) ui_text(u, 24, Hc - NAT_FOOT - 32, FS_MIN, 0, C_DIM, s->foot, 1232, 0);
}
/* ---- the filter sheet: every filter on one page, each a row of pills, so a choice in one is seen to change the others ----
 * It takes the whole page: the panel is small, and a floating box would leave room for neither the options nor a finger. A long row ends in
 * "+ N more", which opens that filter's full list; a pick or BACK returns. The options act on the engine at once; the main button says how many
 * plugins that leaves, CANCEL (or another tab) puts back what was chosen before. */
#define NAT_PILL 64   /* a filter's pill */
static const char *const NAT_FLT[FLT_END] = { "", "Sort by", "Type", "Style", "Tag", "Developer", "Source", "First letter" };
static int nat_flt_count(const nview_t *v, int s) {   /* how many options a filter has */
    switch (s) {
    case FLT_SORT: return 4;
    case FLT_TYPE: return 7;
    case FLT_STYLE: return v->nstyles;
    case FLT_TAG: return v->ntags;
    case FLT_DEV: return v->ndevs ? v->ndevs + 1 : 0;
    case FLT_SOURCE: return 3;
    default: return 28;
    }
}
static void nat_flt_get(const nview_t *v, int s, int i, char lab[52], int *num, int *sel, char key[24]) {   /* option i of filter s */
    static const char *const sn[4] = { "Updated", "Newest", "Popular", "Name" }, *const on[3] = { "All", "Open", "Closed" };   /* the engine's numbers */
    static const char *const kn[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
    static const int ko[7] = { 0, 1, 2, 4, 3, 5, 6 };   /* the order shown; ko is the engine's kind number */
    *num = -1; *sel = 0;
    switch (s) {
    case FLT_SORT: snprintf(lab, 52, "%s", sn[i]); *sel = v->sort == i; snprintf(key, 24, "sort_set%d", i); break;
    case FLT_TYPE: snprintf(lab, 52, "%s", kn[ko[i]]); *num = v->kind_n[ko[i]]; *sel = v->kind == ko[i]; snprintf(key, 24, "nv_kind%d", ko[i]); break;
    case FLT_STYLE: snprintf(lab, 52, "%s", v->styles[i].label); *num = v->styles[i].count; *sel = v->styles[i].on; snprintf(key, 24, "style_set%d", i + 1); break;
    case FLT_TAG: snprintf(lab, 52, "#%s", v->tags[i].label); *num = v->tags[i].count; *sel = v->tags[i].on; snprintf(key, 24, "tag_set%d", i + 1); break;
    case FLT_DEV:
        snprintf(lab, 52, "%s", i ? v->devs[i - 1].label : "Everyone");
        *num = i ? v->devs[i - 1].count : v->devs_all; *sel = i ? v->devs[i - 1].on : !v->dev[0];
        snprintf(key, 24, "dev_set%d", i);
        break;
    case FLT_SOURCE: snprintf(lab, 52, "%s", on[i]); *sel = v->srcf == i; snprintf(key, 24, "src_set%d", i); break;
    default: {   /* All, '#', A to Z; the engine's 27, 0, 1..26 */
        int k = i ? i - 1 : 27;
        if (k == 27) snprintf(lab, 52, "All"); else snprintf(lab, 52, "%c", k ? 'A' + k - 1 : '#');
        *sel = k == 27 ? !v->azf : v->azf == (k ? 'A' + k - 1 : '#');
        snprintf(key, 24, "az_set%d", k);
    } }
}
/* an option, i counting from 1 (the wheel's order); round: a pill of the page with every filter, else a box of a full list */
static void nat_flt_opt(ui_t *u, native_t *n, int i, int x, int y, int w, int h, const char *label, int count, int on, const char *key, int ctop, int sy, int round) {
    if (n->sel == i) { n->sel_top = y - (ctop - sy); n->sel_h = h; snprintf(n->sel_key, sizeof n->sel_key, "%s", key); }
    if (y + h <= n->vp_y0 || y >= n->vp_y1) return;
    if (!n->sel_first && y >= n->vp_y0) n->sel_first = i;
    int r = round ? h / 2 : 14, pad = 20;
    ui_rrect(u, x, y, w, h, r, on ? C_SOLID : C_PANEL, 0);
    if (!on) ui_rrect(u, x, y, w, h, r, C_LINE, 2);
    char b[16] = "";
    if (count >= 0) snprintf(b, sizeof b, "%d", count);
    int cw = b[0] ? (int)ui_text_w(u, 0, FS_MIN, b, NULL) + 1 : 0;
    if (round) {   /* the name and its count, centred together */
        int tw = (int)ui_text_w(u, 1, FS_BODY, label, NULL) + 1, gap = cw ? 10 : 0;
        if (tw > w - cw - gap - 16) tw = w - cw - gap - 16;
        int tx = x + (w - tw - gap - cw) / 2;
        ui_text(u, tx, y + (h - FS_BODY) / 2 - 1, FS_BODY, 1, on ? C_BG : C_INK, label, (float)tw, 0);
        if (cw) ui_text(u, tx + tw + gap, y + (h - FS_MIN) / 2 - 1, FS_MIN, 0, on ? C_BG : C_MUTED, b, 0, 0);
    } else if (!cw) ui_text(u, x + 8, y + (h - 32) / 2 - 1, 32, 1, on ? C_BG : C_INK, label, (float)(w - 16), 1);
    else {
        ui_text(u, x + pad, y + (h - 30) / 2 - 1, 30, 1, on ? C_BG : C_INK, label, (float)(w - 2 * pad - cw - 12), 0);
        ui_text(u, x + w - pad - cw, y + (h - FS_MIN) / 2 - 1, FS_MIN, 0, on ? C_BG : C_MUTED, b, 0, 0);
    }
    if (n->sel == i) ui_rrect(u, x - 3, y - 3, w + 6, h + 6, r + 3, C_INK, 4);
    nat_hit(n, x, y, w, h, key, "1", 1);
}
static int nat_flt_width(ui_t *u, const char *lab, int num, int pad) {
    char b[16];
    int w = (int)ui_text_w(u, 1, FS_BODY, lab, NULL) + 1 + 2 * pad;
    if (num >= 0) { snprintf(b, sizeof b, "%d", num); w += 10 + (int)ui_text_w(u, 0, FS_MIN, b, NULL) + 1; }
    return w < 68 ? 68 : w > 340 ? 340 : w;
}
/* every filter, a row of pills each. A row too long for the page shows what fits (always the chosen one) and "+ N more", which opens its list */
static void nat_flt_rows(ui_t *u, native_t *n, const nview_t *v, int foot, int *nopt) {
    int rh = (foot - 6) / (FLT_END - 1), h = NAT_PILL, x0 = 196, x1 = 1256, gap = 8;
    char key[24], lab[52], more[24];
    int num, sel;
    n->vp_y0 = 0; n->vp_y1 = foot;
    for (int s = 1; s < FLT_END; s++) {
        int y = 6 + (s - 1) * rh + (rh - h) / 2, cnt = nat_flt_count(v, s), set = 0;
        set = s == FLT_TYPE ? v->kind != 0 : s == FLT_STYLE ? v->style[0] != 0 : s == FLT_TAG ? v->tag[0] != 0 : s == FLT_DEV ? v->dev[0] != 0 :
              s == FLT_SOURCE ? v->srcf != 0 : s == FLT_LETTER ? v->azf != 0 : 0;
        ui_text(u, 24, y + (h - FS_SMALL) / 2 - 1, FS_SMALL, 1, set ? C_INK : C_MUTED, NAT_FLT[s], 150, 0);
        if (set) ui_rrect(u, 176, y + h / 2 - 6, 12, 12, 6, C_ACCENT, 0);   /* this one narrows the list */
        if (s > 1) ui_fill(u, 24, 6 + (s - 1) * rh, 1232, 1, C_EDGE);
        if (!cnt) {
            const char *none = v->kind > 4 ? "Not for apps and controllers" : s == FLT_STYLE && v->kind == 0 ? "Choose a type first" : "None with these filters";
            ui_text(u, x0, y + (h - FS_SMALL) / 2 - 1, FS_SMALL, 0, C_DIM, none, (float)(x1 - x0), 0);
            continue;
        }
        int pad = 28, total = 0;
        for (;; pad -= 8) {   /* a short row closes up before it is cut */
            total = -gap;
            for (int i = 0; i < cnt; i++) { nat_flt_get(v, s, i, lab, &num, &sel, key); total += nat_flt_width(u, lab, num, pad) + gap; }
            if (total <= x1 - x0 || pad <= 12) break;
        }
        static char in[NV_DEVS + 8];
        int shown = cnt;
        if (total <= x1 - x0) memset(in, 1, (size_t)cnt);
        else {
            pad = 24;
            snprintf(more, sizeof more, "+ %d more", cnt);
            int left = x1 - x0 - nat_flt_width(u, more, -1, pad);
            memset(in, 0, (size_t)cnt);
            shown = 0;
            for (int pass = 0; pass < 2; pass++)   /* the "any" pill and the chosen ones first, then the rest in order while there is room */
                for (int i = 0; i < cnt; i++) {
                    if (in[i]) continue;
                    nat_flt_get(v, s, i, lab, &num, &sel, key);
                    if (!pass && !sel && !(i == 0 && s != FLT_TAG)) continue;
                    int w = nat_flt_width(u, lab, num, pad) + gap;
                    if (w > left) { if (pass) break; continue; }
                    left -= w; in[i] = 1; shown++;
                }
        }
        int x = x0;
        for (int i = 0; i < cnt; i++) {
            if (!in[i]) continue;
            nat_flt_get(v, s, i, lab, &num, &sel, key);
            int w = nat_flt_width(u, lab, num, pad);
            nat_flt_opt(u, n, ++*nopt, x, y, w, h, lab, num, sel, key, 0, 0, 1);
            x += w + gap;
        }
        if (shown < cnt) {
            snprintf(more, sizeof more, "+ %d more", cnt - shown);
            snprintf(key, sizeof key, "flt_sec%d", s);
            int w = nat_flt_width(u, more, -1, pad), i = ++*nopt;
            ui_rrect(u, x, y, w, h, h / 2, C_MUTED, 2);
            ui_text(u, x + pad, y + (h - FS_BODY) / 2 - 1, FS_BODY, 1, C_INK, more, 0, 0);
            if (n->sel == i) { ui_rrect(u, x - 3, y - 3, w + 6, h + 6, h / 2 + 3, C_INK, 4); n->sel_top = y; n->sel_h = h; snprintf(n->sel_key, sizeof n->sel_key, "%s", key); }
            nat_hit(n, x, y, w, h, key, "1", 1);
        }
    }
}
/* one filter's full list */
static void nat_flt_list(ui_t *u, native_t *n, const nview_t *v, int foot, int *nopt) {
    int px = 24, pw = 1232, top = 64, vh = foot - 12 - top, sy = n->sy < 0 ? 0 : n->sy, hit0 = n->nhit;
    int cols = v->flt == FLT_LETTER ? 7 : 3, gap = 12, w = (pw - (cols - 1) * gap) / cols, h = v->flt == FLT_LETTER ? 104 : 72;
    int cnt = nat_flt_count(v, v->flt), lines = (cnt + cols - 1) / cols, tall = lines * (h + gap) - gap;
    ui_text(u, px, 14, 34, 1, C_INK, NAT_FLT[v->flt], 600, 0);
    n->max_y = tall > vh ? tall - vh : 0;
    if (sy > n->max_y) sy = n->max_y;
    n->vp_y0 = top; n->vp_y1 = top + vh;
    ui_clip(u, 0, top - 4, u->W, foot - top - 4);
    if (!cnt) nat_para(u, px + 8, top + 16, pw - 40, 32, 0, C_MUTED, "Nothing to choose with these filters.", 2, 44);
    for (int i = 0; i < cnt; i++) {
        char lab[52], key[24];
        int num, sel;
        nat_flt_get(v, v->flt, i, lab, &num, &sel, key);
        nat_flt_opt(u, n, ++*nopt, px + i % cols * (w + gap), top - sy + i / cols * (h + gap), w, h, lab, num, sel, key, top, sy, 0);
    }
    ui_noclip(u);
    nat_clamp_hits(n, hit0, 0, u->W, top, top + vh);
    if (n->max_y > 0) nat_bar(u, n, 1264, top, vh, sy);
}
static void nat_filters(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    int foot = Hc - 88, nopt = 0, list = v->flt > 0 && v->flt < FLT_END, px = 364;
    if (list) nat_flt_list(u, n, v, foot, &nopt);
    else { n->max_y = 0; nat_flt_rows(u, n, v, foot, &nopt); }
    /* take it back, or show what is left */
    char go[48];
    snprintf(go, sizeof go, "SHOW %d RESULT%s", v->total, v->total == 1 ? "" : "S");
    ui_fill(u, 0, foot, u->W, 1, C_EDGE);
    if (v->nflt) nat_button(u, n, 24, foot + 8, 316, 72, "CLEAR FILTERS", C_LINE, C_INK, 1, "flt_clear", "1", 1);
    nat_button(u, n, px, foot + 8, 316, 72, list ? "BACK" : "CANCEL", C_MUTED, C_INK, 1, list ? "flt_back" : "flt_cancel", "1", 1);
    if (list) {   /* the wheel reaches BACK: after the options, before SHOW */
        if (n->sel == ++nopt) { ui_rrect(u, px - 4, foot + 4, 324, 80, 40, C_INK, 4); snprintf(n->sel_key, sizeof n->sel_key, "flt_back"); }
    }
    if (v->total) nat_button(u, n, px + 328, foot + 8, 1256 - px - 328, 72, go, C_ACCENT, 0xffffff, 0, "flt_apply", "1", 1);
    else nat_button(u, n, px + 328, foot + 8, 1256 - px - 328, 72, "NOTHING MATCHES", C_LINE, C_DIM, 1, "", "1", 1);
    n->nsel = nopt + (v->total > 0);
    if (!n->sel_first) n->sel_first = 1;
    if (v->total && n->sel == n->nsel) { ui_rrect(u, px + 328 - 4, foot + 4, 1256 - px - 328 + 8, 80, 40, C_INK, 4); snprintf(n->sel_key, sizeof n->sel_key, "flt_apply"); }
}

/* ---- what covers a page: the keyboard, the two questions, the download ---- */
static void native_draw_modal(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    nat_sel_reset(n);
    nat_light = v->light;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    if (v->modal == MODAL_KB) {
        static const char *const rows[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
        ui_rrect(u, 24, 24, 1232, 72, 36, C_PANEL, 0);
        ui_rrect(u, 24, 24, 1232, 72, 36, C_LINE, 2);
        char t[40];
        snprintf(t, sizeof t, "%s|", v->typed);
        ui_text(u, 56, 42, 32, 1, C_INK, t, 1160, 0);
        ui_text(u, 40, 110, FS_BODY, 0, C_MUTED, v->found, 1200, 0);
        int y = 162;
        for (int r = 0; r < 4; r++, y += 92) {
            int len = (int)strlen(rows[r]), x = (1280 - (len * 120 - 8)) / 2;
            for (int i = 0; i < len; i++, x += 120) {
                char key[8] = { 'k', '_', rows[r][i], 0 }, lab[2] = { rows[r][i], 0 };
                nat_button(u, n, x, y, 112, 80, lab, C_LINE, C_INK, 0, key, "1", 1);
            }
        }
        nat_button(u, n, 64, y, 220, 80, "CLEAR", C_LINE, C_INK, 1, "k_clear", "1", 1);
        nat_button(u, n, 300, y, 500, 80, "SPACE", C_LINE, C_INK, 0, "k_space", "1", 1);
        nat_button(u, n, 816, y, 190, 80, "DELETE", C_LINE, C_INK, 1, "k_back", "1", 1);
        nat_button(u, n, 1022, y, 194, 80, "DONE", C_ACCENT, 0xffffff, 0, "k_done", "1", 1);
        return;
    }
    if (v->modal == MODAL_FILTER) { nat_filters(u, n, v, Hc); return; }
    if (v->modal == MODAL_LOADING) {
        ui_text(u, 40, Hc / 2 - 90, 36, 1, C_INK, "Plugin catalog", 1200, 1);
        ui_text(u, 40, Hc / 2 - 30, FS_BODY, 0, C_MUTED, v->status[0] ? v->status : "Loading...", 1200, 1);
        nat_button(u, n, 540, Hc / 2 + 40, 200, 64, "REFRESH", C_MUTED, C_INK, 1, "refresh", "1", 1);
        return;
    }
    int cx = 140, cw = 1000, cy = 84, ch = 570;
    ui_rrect(u, cx, cy, cw, ch, 16, C_PANEL, 0);
    ui_rrect(u, cx, cy, cw, ch, 16, C_EDGE, 2);
    int x = cx + 40, w = cw - 80;
    if (v->modal == MODAL_CONFIRM) {
        ui_text(u, x, cy + 30, 42, 1, C_INK, "Restart MPC?", (float)w, 0);
        ui_text(u, x, cy + 94, FS_BODY, 0, C_MUTED, "MPC closes and opens again to apply:", (float)w, 0);
        ui_text(u, x, cy + 142, FS_BODY, 1, C_INK, v->ask1, (float)w, 0);
        ui_text(u, x, cy + 184, FS_BODY, 1, C_INK, v->ask2, (float)w, 0);
        ui_text(u, x, cy + 256, FS_BODY, 1, C_WARN, "Anything not saved in your project will be lost.", (float)w, 0);
        if (v->dest[0] && strcmp(v->dest, " ")) ui_text(u, x, cy + 340, FS_SMALL, 0, C_MUTED, v->dest, (float)(v->pick ? w - 190 : w), 0);
        if (v->pick) nat_button(u, n, cx + cw - 40 - 170, cy + 322, 170, 60, "CHANGE", C_MUTED, C_INK, 1, "target_next", "1", 1);
        nat_button(u, n, x, cy + ch - 104, 440, 72, "CANCEL", C_MUTED, C_INK, 1, "confirm_cancel", "1", 1);
        nat_button(u, n, cx + cw - 40 - 440, cy + ch - 104, 440, 72, "RESTART MPC", C_ACCENT, 0xffffff, 0, "confirm_go", "1", 1);
    } else if (v->modal == MODAL_CWARN && v->cw_name[0]) {
        char what[600], need[200];
        snprintf(what, sizeof what, "%s %s, so it can read and change anything on this MPC, your projects included.%s%s%s", v->cw_name,
                 v->cw_lib ? "loads a native library into MPC, which runs as root" : "runs a program as root",
                 v->cw_flags[0] ? " It asks the system for: " : "", v->cw_flags, v->cw_flags[0] ? "." : "");
        snprintf(need, sizeof need, "Tested on: %s%s", v->cw_os[0] ? "MPC OS " : "not reported", v->cw_os);
        ui_text(u, x, cy + 30, 42, 1, C_INK, v->cw_lib ? "This script includes a native library" : "This script runs a program as root", (float)w, 0);
        int py = nat_para(u, x, cy + 100, w, FS_BODY, 0, C_MUTED, what, 5, 40);
        py = nat_para(u, x, py + 20, w, FS_BODY, 0, C_INK, "MPC loads it while UNVERIFIED CONTROLLER SCRIPTS is on (Preferences > Enhancements). Only install scripts from developers you trust.", 4, 40);
        nat_para(u, x, py + 20, w, FS_SMALL, 0, C_MUTED, need, 1, 34);
        nat_button(u, n, x, cy + ch - 104, 440, 72, "CANCEL", C_MUTED, C_INK, 1, "cwarn_cancel", "1", 1);
        nat_button(u, n, cx + cw - 40 - 440, cy + ch - 104, 440, 72, "I UNDERSTAND", C_ACCENT, 0xffffff, 0, "cwarn_go", "1", 1);
    } else if (v->modal == MODAL_CWARN) {
        ui_text(u, x, cy + 30, 42, 1, C_INK, "Closed-source plugins", (float)w, 0);
        int py = nat_para(u, x, cy + 100, w, FS_BODY, 0, C_MUTED, "The code of these plugins is private: nobody outside the developer can read or rebuild it. OpenMPC checks the file's checksum and the plugin's branding, and lists the risky system calls it finds, but has not reviewed what the plugin does.", 6, 40);
        nat_para(u, x, py + 24, w, FS_BODY, 0, C_INK, "A plugin runs inside MPC with full access to the device and your projects. Only install plugins from developers you trust.", 4, 40);
        nat_button(u, n, x, cy + ch - 104, 440, 72, "CANCEL", C_MUTED, C_INK, 1, "cwarn_cancel", "1", 1);
        nat_button(u, n, cx + cw - 40 - 440, cy + ch - 104, 440, 72, "I UNDERSTAND", C_ACCENT, 0xffffff, 0, "cwarn_go", "1", 1);
    } else {
        ui_text(u, x, cy + 150, 42, 1, C_INK, "Getting your changes ready", (float)w, 1);
        ui_rrect(u, x, cy + 240, w, 16, 8, C_TRACK, 0);
        int bw = w * (v->busy < 0 ? 0 : v->busy > 20 ? 20 : v->busy) / 20;
        if (bw >= 16) ui_rrect(u, x, cy + 240, bw, 16, 8, C_ACCENT, 0);
        ui_text(u, x, cy + 290, FS_SMALL, 0, C_MUTED, v->status, (float)w, 1);
    }
}
#endif
