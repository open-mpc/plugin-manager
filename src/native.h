/* The native DISCOVER screen (DESIGN.md "The native screen for 3.0"): draws an nview_t with ui.h and records what a tap on each part does.
 * A tap becomes "set this key to this value" on the engine, the same keys the skin page used (momentary ones are pressed and released);
 * the chips use keys of their own (nv_kind<N>, sort, style_set<N>, tag_set<N>, filters_clear). No engine access here: a snapshot in, a picture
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
#define C_DIM    NAT_C(0x8f9198, 0x6b6e76)
#define C_MUTED  NAT_C(0xa3a5ab, 0x5d6068)
#define C_EDGE   NAT_C(0x2c2e33, 0xd8d5ce)   /* a panel's outline, a rule */
#define C_HOLD   NAT_C(0x2a2b2f, 0xdedbd4)   /* where a picture will be */
#define C_TRACK  NAT_C(0x1d1e21, 0xd8d5ce)   /* a scroll bar's track */
#define C_ACCENT 0xd63a30u                   /* the one main action, with white on it */
#define C_ACCTXT NAT_C(0xff7a72, 0xb8281f)   /* the accent as ink */
#define C_SOLID  C_INK                       /* what is chosen (a filter, a view): the page turned inside out, with C_BG on it */
#define C_RED    NAT_C(0xff7a72, 0xb8281f)
#define C_AMBER  0xe0a100u                   /* warnings only */
#define C_WARN   NAT_C(0xe0a100, 0x8a6200)
#define C_GREEN  NAT_C(0x5cc58a, 0x1f7a4a)
#define C_PURPLE NAT_C(0xc3a6ff, 0x6a3bd0)
#define C_BLUE   NAT_C(0x7fb5ff, 0x1d62c4)

#define NAT_TILE_H 192   /* a home tile */
#define NAT_SHELVES 7   /* the home's rows of tiles */
typedef struct { int x, y, w, h; char key[24], val[8]; int momentary; } nhit_t;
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
    int az_open;                   /* the host's: the letters are out */
    int item_h, cols;              /* the last draw's: a line's height and how many plugins it holds */
    int sel;                       /* the host's: the card the data wheel is on, 1 the first; 0 none */
    int nsel, sel_first;           /* the draw's: how many cards the wheel can go to (0: it scrolls instead), and the first one wholly in view */
    int sel_top, sel_h;            /* where the highlighted card is, from the top of the scrolled page */
    int sel_shelf, sel_left, sel_w;/* on a home shelf (else -1): which, and where in its row */
    char sel_key[24];              /* the hit key that opens it */
} native_t;
#define NAT_RH 96                   /* a list row, with its gap */
#define NAT_GRID_H 152              /* a line of the grid, with its gap */

static void nat_hit(native_t *n, int x, int y, int w, int h, const char *key, const char *val, int momentary) {
    if (n->nhit >= (int)(sizeof n->hit / sizeof *n->hit)) return;
    nhit_t *t = &n->hit[n->nhit++];
    t->x = x; t->y = y; t->w = w; t->h = h; t->momentary = momentary;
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
    ui_text(u, x, y + (h - 22) / 2, 22, 1, ink, label, (float)w, 1);
    if (key && key[0]) nat_hit(n, x, y, w, h, key, val ? val : "1", mom);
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

static int nat_right = 1256;   /* where a list ends (the details stop their text at 1184, clear of TOP and BOTTOM) */
#define NAT_RIGHT nat_right
/* one chip row under its name (TYPE, STYLE, TAG ...): the name at the left, the chips right of it, so a row costs no height of its own */
#define NAT_CHIPX 112
static void nat_row_label(ui_t *u, int y, int h, const char *label) { ui_text(u, 24, y + (h - 24) / 2, 19, 1, C_DIM, label, 80, 0); }
/* the data wheel's highlight: a ring round the card */
static void nat_ring(ui_t *u, int x, int y, int w, int h) { ui_rrect(u, x - 2, y - 2, w + 4, h + 4, 12, C_INK, 4); }
static void nat_select(ui_t *u, native_t *n, int x, int y, int w, int h, int top, int shelf, int left, const char *key) {
    nat_ring(u, x, y, w, h);
    n->sel_top = top; n->sel_h = h; n->sel_shelf = shelf; n->sel_left = left; n->sel_w = w;
    snprintf(n->sel_key, sizeof n->sel_key, "%s", key);
}
static void nat_sel_reset(native_t *n) { n->nsel = n->sel_first = n->sel_top = n->sel_h = n->sel_left = n->sel_w = 0; n->sel_shelf = -1; n->sel_key[0] = 0; }
static void nat_chip_rows(ui_t *u, native_t *n, const char *label, const char *keyfmt, int first, ui_chip_t *c, int nc, int *y, int h, float fs, int maxrows) {
    nat_row_label(u, *y, h, label);
    ui_chips_layout(u, c, nc, NAT_CHIPX, *y, (NAT_RIGHT > 1184 ? 1172 : NAT_RIGHT) - NAT_CHIPX, h, 14, 8, fs, maxrows);   /* full width: clear of TOP and BOTTOM */
    ui_chips_draw(u, c, nc, 14, fs, C_PANEL, C_LINE, C_SOLID, C_INK, C_DIM);
    for (int i = 0; i < nc; i++) {
        if (!c[i].shown) continue;
        char key[24];
        snprintf(key, sizeof key, keyfmt, first + i);
        nat_hit(n, c[i].x, c[i].y, c[i].w, c[i].h, key, "1", 1);
    }
    int rows = 0;
    for (int i = 0; i < nc; i++) if (c[i].shown && c[i].y > *y + rows * (h + 8) - 1) rows = (c[i].y - *y) / (h + 8) + 1;
    *y += rows * (h + 8);
}

/* downloads, likes and "works for me": a small picture and the number each, what is 0 left out. Returns the width; draw 0 only measures. */
static void nat_count(int v, char *b, size_t n) {
    if (v >= 10000) snprintf(b, n, "%dk", v / 1000);
    else if (v >= 1000) snprintf(b, n, "%d.%dk", v / 1000, v % 1000 / 100);
    else snprintf(b, n, "%d", v);
}
static int nat_signals(ui_t *u, int x, int y, int downloads, int likes, int works, int draw) {
    static const char *const pic[3][9] = {
        { "...##....", "...##....", "...##....", "#..##..#.", ".#.##.#..", "..####...", "...##....", ".........", "#########" },   /* downloads */
        { ".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "...###...", "....#....", "........." },   /* likes */
        { ".........", "........#", ".......##", "......##.", "#....##..", "##..##...", ".####....", "..##.....", "........." } };  /* works */
    int v[3] = { downloads, likes, works }, at = x;
    uint32_t col[3] = { C_DIM, C_RED, C_GREEN };
    for (int k = 0; k < 3; k++) {
        if (v[k] <= 0) continue;
        char b[16];
        nat_count(v[k], b, sizeof b);
        if (draw)
            for (int r = 0; r < 9; r++)
                for (int c = 0; c < 9; c++)
                    if (pic[k][r][c] == '#') ui_fill(u, at + c * 2, y + 4 + r * 2, 2, 2, col[k]);
        at += 23;
        float w = draw ? ui_text(u, at, y, 20, 1, C_MUTED, b, 0, 0) : ui_text_w(u, 1, 20, b, NULL);
        at += (int)w + 18;
    }
    return at > x ? at - x - 18 : 0;
}

static int nat_para(ui_t *u, int x, int y, int w, float fs, int bold, uint32_t col, const char *text, int maxlines, int lh);
static void nat_footer(ui_t *u, native_t *n, const nview_t *v, int Hc, int paging) {
    int fy = Hc - 60;
    ui_fill(u, 0, fy - 6, u->W, 1, C_EDGE);
    int fx = 1256;
    if (v->apply) {
        static const char *al[5] = { "", "APPLY", "PREPARING...", "RESTART MPC", "RETRY" };
        fx -= 220;
        nat_button(u, n, fx, fy + 2, 220, 48, al[v->apply], C_ACCENT, 0xffffff, 0, v->apply == 2 ? "" : "apply", "1", 1);
        fx -= 10;
    }
    if (paging && v->updates > 0 && !v->home) { fx -= 200; nat_button(u, n, fx, fy + 2, 200, 48, "UPDATE ALL", C_ACCENT, C_ACCTXT, 1, "update_all", "1", 1); fx -= 10; }
    if (paging && !v->home && n->pos_n > 0) {   /* where in the list; TOP when scrolled down */
        char pg[48];
        snprintf(pg, sizeof pg, "%d\xe2\x80\x93%d of %d", n->pos_a, n->pos_b, n->pos_n);
        fx -= 220;
        ui_text(u, fx, fy + 12, 25, 1, C_INK, pg, 210, 2);
    }
    /* the status, in what the buttons leave: one line, or two smaller ones (a warning must be read to its end) */
    int sw = fx - 24 - 20;
    uint32_t sc = v->status_kind == 2 ? C_RED : C_MUTED;
    if (ui_text_w(u, 0, 23, v->status, NULL) <= (float)sw) ui_text(u, 24, fy + 13, 23, 0, sc, v->status, (float)sw, 0);
    else nat_para(u, 24, fy + 3, sw, 19, 0, sc, v->status, 2, 24);
}

/* a scroll button: an arrow (up or down), with a bar for "to the end"; dimmed when there is nowhere to go */
static void nat_arrow(ui_t *u, native_t *n, int x, int y, int up, int end, int live, const char *key) {
    uint32_t ink = live ? C_INK : C_DIM;
    int bw = 72, bh = 72;
    ui_rrect(u, x, y, bw, bh, 14, C_LINE, 0);
    int cx = x + bw / 2, ty = y + bh / 2 - 10 + (end ? (up ? 4 : -4) : 0);
    for (int r = 0; r < 20; r++) ui_fill(u, cx - r, up ? ty + r : ty + 19 - r, 2 * r + 1, 1, ink);
    if (end) ui_fill(u, cx - 19, up ? ty - 9 : ty + 24, 39, 5, ink);
    nat_hit(n, x, y, bw, bh, key, "1", 1);
}
static void nat_bar(ui_t *u, const native_t *n, int x, int top, int h, int sy) {   /* where in the page */
    int th = h * h / (h + n->max_y);
    if (th < 40) th = 40;
    ui_fill(u, x, top, 4, h, C_TRACK);
    ui_fill(u, x, top + (h - th) * (sy > n->max_y ? n->max_y : sy) / n->max_y, 4, th, C_DIM);
}
/* every page that scrolls: TOP and BOTTOM, floating under REFRESH over the page's right edge (the wheel and a drag do the rest) */
static void nat_ends(ui_t *u, native_t *n, int top, int h, int sy) {
    if (n->max_y <= 0) return;
    nat_bar(u, n, 1268, top, h, sy);
    nat_arrow(u, n, 1184, 76, 1, 1, sy > 0, "scroll_top");
    nat_arrow(u, n, 1184, 76 + 72 + 12, 0, 1, sy < n->max_y, "scroll_end");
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
    nat_right = 1184;
    const ndet_t *d = &v->d;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    nat_button(u, n, 24, y, 160, 52, "BACK", C_LINE, C_INK, 1, "d_back", "1", 1);
    /* the actions, right to left */
    {
        int rx = 1256;
        uint32_t bg, ink; int ring;
        if (d->state == 8) {   /* its menu is open */
            rx -= 130; nat_button(u, n, rx, y, 130, 52, "CLOSE", C_LINE, C_INK, 1, "d_more", "1", 1); rx -= 12;
            rx -= 160; nat_button(u, n, rx, y, 160, 52, "REMOVE", C_RED, C_RED, 1, "d_remove", "1", 1); rx -= 12;
            rx -= 190; nat_button(u, n, rx, y, 190, 52, "REINSTALL", C_ACCENT, 0xffffff, 0, "d_reinstall", "1", 1);
        } else {
            const char *lab = nat_state_label(d->state, &bg, &ink, &ring);
            if (d->installed) { rx -= 130; nat_button(u, n, rx, y, 130, 52, "MORE", C_LINE, C_INK, 1, "d_more", "1", 1); rx -= 12; }
            if (d->state == 1 || d->state == 2) { bg = C_ACCENT; ink = 0xffffff; ring = 0; }   /* the details' one action: filled */
            if (lab) { rx -= 190; nat_button(u, n, rx, y, 190, 52, lab, bg, ink, ring, d->state == 3 ? "" : "d_act", "1", 1); }
        }
    }
    ui_text(u, 200, y - 8, 42, 1, C_INK, d->name, 560, 0);
    ui_text(u, 200, y + 38, 24, 0, C_MUTED, d->by, 760, 0);
    y += 52 + 26;
    /* the body scrolls (sy) under the header and above the footer */
    int vtop = y, vh = Hc - 66 - vtop, hit0 = n->nhit;
    n->vp_y0 = vtop; n->vp_y1 = vtop + vh;
    int sy = n->sy < 0 ? 0 : n->sy;
    y = vtop - sy;
    ui_clip(u, 0, vtop, u->W, vh);
    /* left: the picture and the facts */
    int lx = 24, lw = 520, top = y;
    nat_thumb(u, n, d->id, d->name, lx, y, lw, 250, 1);
    y += 250 + 16;
    int lend = y + 4 * 68;
    {
        struct { const char *l; const char *val; uint32_t col; } f[9] = {
            { "VERSION", d->ver, C_INK }, { "CHANNEL", d->chan, !strcmp(d->chan, "Beta") ? C_WARN : C_INK },
            { "SIZE", d->size, C_INK }, { "RELEASED", d->released, C_INK },
            { "DOWNLOADS", d->downloads, C_INK }, { "CPU", d->cpu, d->cpuk == 3 ? C_RED : d->cpuk == 2 ? C_WARN : d->cpuk == 1 ? C_GREEN : C_DIM },
            { "TESTED ON", d->tested, d->tested_ok ? C_GREEN : C_DIM }, { d->social[0] ? "COMMUNITY" : NULL, d->social, C_INK }, { NULL, NULL, 0 } };
        for (int i = 0; f[i].l; i++) {
            int fx = lx + (i % 2) * 262, fy = y + (i / 2) * 68;
            ui_text(u, fx, fy, 19, 1, C_DIM, f[i].l, 0, 0);
            ui_text(u, fx, fy + 22, i == 7 ? 22 : 26, 1, f[i].col, f[i].val, i == 7 ? 262 : 250, 0);
        }
    }
    /* right: the text */
    int rx = 572, rw = NAT_RIGHT - 572;
    y = top;
    if (d->closed) {   /* the box is as tall as its lines: measured first (draw 0), then drawn */
        int h1 = nat_para_h(u, rw - 32, 20, 1, d->closed1, 2, 27), h2 = d->closed2[0] ? nat_para_h(u, rw - 32, 20, 0, d->closed2, 2, 27) + 2 : 0;
        int bh = 10 + h1 + h2 + 8;
        ui_rrect(u, rx, y, rw, bh, 10, C_PANEL, 0);
        ui_rrect(u, rx, y, rw, bh, 10, C_PURPLE, 2);
        int ty = nat_para(u, rx + 16, y + 10, rw - 32, 20, 1, C_PURPLE, d->closed1, 2, 27);
        if (d->closed2[0]) nat_para(u, rx + 16, ty + 2, rw - 32, 20, 0, C_MUTED, d->closed2, 2, 27);
        y += bh + 14;
    }
    y = nat_para(u, rx, y, rw, 31, 0, C_INK, d->summary, d->closed ? 6 : 14, 43) + 20;
    if (d->wnk == 1 && d->wn[0]) {
        ui_text(u, rx, y, 20, 1, C_DIM, d->wn_head, 0, 0);
        y = nat_para(u, rx, y + 30, rw, 27, 0, C_MUTED, d->wn, 12, 37) + 18;
    }
    if (d->ntags > 0) {
        ui_text(u, rx, y, 20, 1, C_DIM, d->tags_head, 0, 0);
        y += 28;
        ui_chip_t tc[8];
        for (int i = 0; i < d->ntags && i < 8; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", d->tag[i]); tc[i].count = -1; }
        int shown = ui_chips_layout(u, tc, d->ntags, rx, y, rw, 44, 16, 10, 22, 2);
        ui_chips_draw(u, tc, d->ntags, 16, 22, C_PANEL, C_LINE, C_SOLID, C_INK, C_DIM);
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
    nat_button(u, n, 24, 12, 160, 52, "BACK", C_LINE, C_INK, 1, "app_back", "1", 1);
    uint32_t bg, ink; int ring;
    const char *lab = nat_state_label(v->app.state, &bg, &ink, &ring);
    int rx = 1256 - 210;
    if (v->app.state == 3 || v->app.state == 2) {   /* installed, update waiting or not: it can be removed (a second tap) */
        nat_button(u, n, rx, 12, 210, 52, "REMOVE", C_ACCENT, C_ACCTXT, 1, "app_remove", "1", 1);
        rx -= 210 + 12;
    }
    if (lab && v->app.state != 3) nat_button(u, n, rx, 12, 210, 52, lab, bg, ink, ring, "app_act", "1", 1);
    ui_text(u, 200, 6, 42, 1, C_INK, v->app.title, 590, 0);
    ui_text(u, 200, 52, 24, 0, C_MUTED, v->app.by, 590, 0);
    int y = 110;
    if (v->app.ver[0]) { ui_text(u, 24, y, 22, 1, C_DIM, v->app.ver, 1200, 0); y += 40; }
    y = nat_para(u, 24, y, 1232, 26, 0, C_INK, v->app.text, 9, 38) + 20;
    if (v->app.link[0]) { ui_text(u, 24, y, 22, 0, C_ACCTXT, v->app.link, 1232, 0); y += 38; }
    nat_para(u, 24, y, 1232, 22, 0, C_MUTED, v->app.note, 3, 32);
    nat_footer(u, n, v, Hc, 0);
}
static void native_draw(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    nat_sel_reset(n);
    if (v->app.n) { nat_light = v->light; native_draw_app(u, n, v, Hc); return; }
    nat_light = v->light;
    if (v->det) { native_draw_detail(u, n, v, Hc); return; }
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    nat_right = 1256;
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    /* the top row: whose this is, the shelves button, the search, grid or list, refresh */
    ui_rrect(u, 26, y + 20, 12, 12, 6, C_ACCENT, 0);
    ui_text(u, 48, y + 3, 20, 1, C_MUTED, "OPEN MPC", 0, 0);
    ui_text(u, 48, y + 25, 23, 1, C_INK, "PLUGIN MANAGER", 0, 0);
    int x = 258;
    if (v->manage) {   /* its switch: the two pads under this row */
    } else if (!v->home) { nat_button(u, n, x, y, 140, 52, "HOME", C_LINE, C_INK, 1, "home_show", "1", 1); x += 152; }
    int rx = 1256 - 170;
    nat_button(u, n, rx, y, 170, 52, "REFRESH", C_LINE, C_INK, 1, "refresh", "1", 1);   /* read the catalog and the drive again */
    if (!v->home) {
        rx -= 12 + 180;
        nat_button(u, n, rx, y, 90, 52, "GRID", !n->list_view ? C_SOLID : C_LINE, !n->list_view ? C_BG : C_INK, n->list_view, "view_grid", "1", 1);
        nat_button(u, n, rx + 90, y, 90, 52, "LIST", n->list_view ? C_SOLID : C_LINE, n->list_view ? C_BG : C_INK, !n->list_view, "view_list", "1", 1);
    }
    {
        int sw = rx - 12 - x;
        ui_rrect(u, x, y, sw, 52, 26, C_PANEL, 0);
        ui_rrect(u, x, y, sw, 52, 26, C_LINE, 2);
        ui_text(u, x + 22, y + 12, 27, 0, v->query[0] ? C_INK : C_DIM, v->query[0] ? v->query : "Search plugins", (float)(sw - 70), 0);
        if (v->query[0]) { ui_text(u, x + sw - 42, y + 9, 32, 1, C_DIM, "x", 24, 1); nat_hit(n, x + sw - 56, y, 56, 52, "q_clear", "1", 1); nat_hit(n, x, y, sw - 56, 52, "search_btn", "1", 1); }
        else nat_hit(n, x, y, sw, 52, "search_btn", "1", 1);
    }
    y += 52 + 14;

    if (v->home) {
        /* the kind pads and the shelves are one tall page under the top row */
        int ctop = y - 6, foot = Hc - 70, vh = foot + 6 - ctop, hit0 = n->nhit;
        int sy = n->sy < 0 ? 0 : n->sy;
        n->vp_y0 = ctop; n->vp_y1 = ctop + vh;
        y = ctop + 6 - sy;
        static const char *kn[6] = { "Instruments", "Effects", "MIDI", "Addins", "Apps", "Controllers" };
        static const int kk[6] = { 1, 2, 4, 3, 5, 6 };
        static const uint32_t kc[6] = { 0xe0342c, 0xf0a830, 0x7fd6a8, 0xc3a6ff, 0x7fb5ff, 0xff8fb8 };
        ui_clip(u, 0, ctop, u->W, vh);
        ui_text(u, 24, y, 20, 1, C_DIM, "BROWSE BY KIND", 0, 0);
        y += 28;
        for (int i = 0; i < 6; i++) {
            int px = 24 + i * (181 + 12);
            char key[24], cnt[16];
            ui_rrect(u, px, y, 181, 68, 10, C_PANEL, 0);
            ui_rrect(u, px, y, 181, 68, 10, C_EDGE, 2);
            ui_fill(u, px + 12, y + 61, 157, 4, kc[i]);
            ui_text(u, px + 12, y + 17, 23, 1, C_INK, kn[i], 122, 0);
            snprintf(cnt, sizeof cnt, "%d", v->kind_n[kk[i]]);
            ui_text(u, px + 181 - 8 - 38, y + 17, 23, 1, kc[i], cnt, 38, 2);
            snprintf(key, sizeof key, "hk_open%d", kk[i]);
            nat_hit(n, px, y, 181, 54, key, "1", 1);
            if (n->sel == i + 1) nat_select(u, n, px, y, 181, 68, y - (ctop - sy), -1, 0, key);
        }
        n->nsel = 6;
        if (y >= ctop) n->sel_first = 1;
        nat_clamp_hits(n, hit0, 0, u->W, ctop, ctop + vh);
        y += 68 + 22;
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
            int tw = 400, th = NAT_TILE_H, gap = 16, ntiles = nt < NV_TILES ? nt : NV_TILES;
            ui_text(u, 24, y, 20, 1, C_DIM, head, 0, 0);
            if (row == 2) { int b0 = n->nhit; nat_button(u, n, 1256 - 210, y - 10, 210, 40, "SEE ALL NEW", C_LINE, C_INK, 1, "hn_all", "1", 1); nat_clamp_hits(n, b0, 0, u->W, ctop, ctop + vh); }
            y += 34;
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
            n->max_sx[sec] = ntiles * (tw + gap) - gap - 1232 > 0 ? ntiles * (tw + gap) - gap - 1232 : 0;
            int sx = n->sx[sec] < 0 ? 0 : n->sx[sec] > n->max_sx[sec] ? n->max_sx[sec] : n->sx[sec];
            if (cy1 > cy0) {
                ui_clip(u, 12, cy0, 1256, cy1 - cy0);
                for (int i = 0; i < ntiles; i++) {
                    int tx = 24 + i * (tw + gap) - sx;
                    char key[24];
                    if (tx + tw < 12 || tx > 1268) continue;
                    ui_rrect(u, tx, y, tw, th, 10, C_PANEL, 0);
                    ui_rrect(u, tx, y, tw, th, 10, C_EDGE, 2);
                    nat_thumb(u, n, t[i].id, t[i].title, tx + 12, y + 12, 200, 100, 1);
                    if (t[i].badge[0]) { ui_rrect(u, tx + 224, y + 84, 110, 28, 14, C_ACCENT, 0); ui_text(u, tx + 224, y + 87, 18, 1, 0xffffff, t[i].badge, 110, 1); }
                    ui_text(u, tx + 224, y + 14, 27, 1, C_INK, t[i].title, 166, 0);
                    ui_text(u, tx + 224, y + 50, 19, 0, C_MUTED, t[i].sub, 166, 0);
                    ui_text(u, tx + 14, y + 124, 20, 0, C_DIM, t[i].meta, 374, 0);
                    nat_signals(u, tx + 14, y + 156, t[i].downloads, t[i].likes, t[i].works, 1);
                    snprintf(key, sizeof key, "%.8s%d", fmt, i + 1);
                    nat_hit(n, tx, y, tw, th, key, "1", 1);
                    if (n->sel == sel0 + i + 1) nat_ring(u, tx, y, tw, th);
                }
                nat_clamp_hits(n, shit0, 12, 1268, cy0, cy1);
                ui_clip(u, 0, ctop, u->W, vh);
            }
            if (n->max_sx[sec] > 0) {   /* where in the row: a thin bar under it */
                int tw2 = 1232, bar = tw2 * 1232 / (1232 + n->max_sx[sec]);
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
        /* the chips and the rows are one tall page that scrolls by sy under the top row and above the footer */
        int ctop = y, foot = Hc - 70, vh = foot + 6 - ctop, hit0 = n->nhit;
        int sy = n->sy < 0 ? 0 : n->sy;
        n->vp_y0 = ctop; n->vp_y1 = ctop + vh;
        ui_clip(u, 0, ctop, u->W, vh);
        y = ctop - sy;
        /* the filters, each row under its name: type, style, tag, then sort, source and the letters */
        static const char *kn[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
        static const int ko[7] = { 0, 1, 2, 4, 3, 5, 6 };   /* the order shown; ko is the engine's kind number */
        ui_chip_t kc[7];
        if (v->manage) {
            static const char *pn[2] = { "Installed", "Updates" };
            for (int i = 0; i < 2; i++) {
                int px = 24 + i * (300 + 12), sel = v->manage == i + 1, cnt = i ? v->updates : v->installed;
                uint32_t col = i ? C_ACCTXT : C_GREEN;
                char num[16];
                ui_rrect(u, px, y, 300, 68, 10, C_PANEL, 0);
                ui_rrect(u, px, y, 300, 68, 10, sel ? C_INK : C_EDGE, 2);
                ui_fill(u, px + 12, y + 59, 276, sel ? 5 : 3, col);
                ui_text(u, px + 16, y + 17, 25, 1, sel ? C_INK : C_MUTED, pn[i], 200, 0);
                snprintf(num, sizeof num, "%d", cnt);
                ui_text(u, px + 300 - 16 - 70, y + 17, 25, 1, col, num, 70, 2);
                nat_hit(n, px, y, 300, 68, i ? "m_upd" : "m_inst", "1", 1);
            }
            y += 68 + 14;
        }
        int nk = 7;
        for (int i = 0; i < nk; i++) { memset(&kc[i], 0, sizeof kc[i]); snprintf(kc[i].label, sizeof kc[i].label, "%s", kn[i]); kc[i].count = v->kind_n[ko[i]]; kc[i].on = v->kind == ko[i]; }
        nat_row_label(u, y, 44, "TYPE");
        int sh = ui_chips_layout(u, kc, nk, NAT_CHIPX, y, NAT_RIGHT - NAT_CHIPX, 44, 16, 8, 22, 1);
        ui_chips_draw(u, kc, nk, 16, 22, C_PANEL, C_LINE, C_SOLID, C_INK, C_DIM);
        for (int i = 0; i < sh; i++) { char key[24]; snprintf(key, sizeof key, "nv_kind%d", ko[i]); nat_hit(n, kc[i].x, kc[i].y, kc[i].w, kc[i].h, key, "1", 1); }
        y += 44 + 8;
        if (v->nstyles > 0) {
            ui_chip_t sc[NV_CHIPS];
            for (int i = 0; i < v->nstyles; i++) { memset(&sc[i], 0, sizeof sc[i]); snprintf(sc[i].label, sizeof sc[i].label, "%s", v->styles[i].label); sc[i].count = v->styles[i].count; sc[i].on = v->styles[i].on; }
            nat_chip_rows(u, n, "STYLE", "style_set%d", 1, sc, v->nstyles, &y, 42, 21, 1);
        }
        if (v->ntags > 0) {
            ui_chip_t tc[NV_CHIPS];
            for (int i = 0; i < v->ntags; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", v->tags[i].label); tc[i].count = v->tags[i].count; tc[i].on = v->tags[i].on; }
            nat_chip_rows(u, n, "TAG", "tag_set%d", 1, tc, v->ntags, &y, 42, 21, 1);
        }
        {
            static const char *sn[4] = { "Updated", "Newest", "Popular", "Name" };   /* the engine's sort numbers, 0..3 */
            static const char *on[3] = { "All", "Open", "Closed" };
            int cx = NAT_CHIPX;
            nat_row_label(u, y, 44, "SORT");
            for (int i = 0; i < 4; i++) {
                char val[12];
                snprintf(val, sizeof val, "%d", i);
                int w = (int)ui_text_w(u, 1, 22, sn[i], NULL) + 30;
                nat_button(u, n, cx, y, w, 44, sn[i], v->sort == i ? C_SOLID : C_LINE, v->sort == i ? C_BG : C_INK, v->sort != i, "sort", val, 0);
                cx += w + 6;
            }
            cx += 24;
            ui_text(u, cx, y + 10, 19, 1, C_DIM, "SOURCE", 0, 0);
            cx += (int)ui_text_w(u, 1, 19, "SOURCE", NULL) + 14;
            for (int i = 0; i < 3; i++) {
                char key[24];
                snprintf(key, sizeof key, "src_set%d", i);
                int w = (int)ui_text_w(u, 1, 22, on[i], NULL) + 30;
                nat_button(u, n, cx, y, w, 44, on[i], v->srcf == i ? C_SOLID : C_LINE, v->srcf == i ? C_BG : C_INK, v->srcf != i, key, "1", 1);
                cx += w + 6;
            }
            cx += 24;
            char az[16];
            if (v->azf) snprintf(az, sizeof az, "A-Z: %c", v->azf); else snprintf(az, sizeof az, "A-Z");
            nat_button(u, n, cx, y, 130, 44, az, v->azf || n->az_open ? C_SOLID : C_LINE, v->azf || n->az_open ? C_BG : C_INK, !(v->azf || n->az_open), "az_toggle", "1", 1);
            y += 44 + 8;
        }
        if (n->az_open) {   /* '#', A to Z and ALL, two rows of fourteen */
            int w = (NAT_RIGHT - 24 - 13 * 8) / 14;
            for (int k = 0; k <= 27; k++) {
                char key[24], lab[4];
                snprintf(key, sizeof key, "az_set%d", k);
                if (k == 27) snprintf(lab, sizeof lab, "All"); else snprintf(lab, sizeof lab, "%c", k ? 'A' + k - 1 : '#');
                int sel = k == 27 ? !v->azf : v->azf == (k ? 'A' + k - 1 : '#');
                nat_button(u, n, 24 + (k % 14) * (w + 8), y + (k / 14) * 56, w, 48, lab, sel ? C_SOLID : C_LINE, sel ? C_BG : C_INK, !sel, key, "1", 1);
            }
            y += 2 * 56;
        }
        /* the breadcrumb of what is chosen, with one tap to clear it */
        if (v->kind || v->style[0] || v->tag[0] || v->query[0] || v->azf || v->srcf) {
            char crumb[400] = "";
            static const char *kl[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
            snprintf(crumb, sizeof crumb, "%s%s%s%s%s", kl[v->kind], v->style[0] ? "  \xe2\x80\xba  " : "", v->style, v->tag[0] ? "  \xe2\x80\xba  #" : "", v->tag);
            size_t o = strlen(crumb);
            if (v->srcf) o += (size_t)snprintf(crumb + o, sizeof crumb - o, "  \xe2\x80\xba  %s source", v->srcf == 1 ? "open" : "closed");
            if (v->azf && o < sizeof crumb) o += (size_t)snprintf(crumb + o, sizeof crumb - o, "  \xe2\x80\xba  %c", v->azf);
            if (v->query[0] && o < sizeof crumb) snprintf(crumb + o, sizeof crumb - o, "  \xe2\x80\xba  \xe2\x80\x9c%s\xe2\x80\x9d", v->query);
            float cw = ui_text(u, 24, y + 2, 22, 0, C_MUTED, crumb, 900, 0);
            ui_text(u, 24 + (int)cw + 16, y - 1, 28, 1, C_DIM, "x", 24, 0);
            nat_hit(n, 24 + (int)cw + 4, y - 6, 52, 38, "filters_clear", "1", 1);
            y += 34;
        }
        y += 4;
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
            const char *flag = r->closed ? "CLOSED" : r->chan == 2 ? "BETA" : r->cpu ? "CPU" : NULL;
            uint32_t flagc = r->closed ? C_PURPLE : r->chan == 2 ? C_WARN : C_RED;
            if (cols == 1) {
                ui_rrect(u, 24, ry, NAT_RIGHT - 24, 90, 10, C_PANEL, 0);
                ui_rrect(u, 24, ry, NAT_RIGHT - 24, 90, 10, C_EDGE, 2);
                nat_thumb(u, n, r->id, r->name, 34, ry + 11, 136, 68, 0);
                nat_hit(n, 24, ry, 740, 90, open, "1", 1);
                int rx2 = NAT_RIGHT - 14 - 12;
                if (lab) { rx2 -= 170; nat_button(u, n, rx2, ry + 17, 170, 56, lab, bg, ink, ring, actkey, "1", 1); rx2 -= 14; }
                if (also_rm) { rx2 -= 150; nat_button(u, n, rx2, ry + 17, 150, 56, "REMOVE", C_MUTED, C_INK, 1, rm, "1", 1); rx2 -= 14; }
                float vw = ui_text_w(u, 1, 25, ver, NULL);
                ui_text(u, rx2 - (int)vw, ry + 10, 25, 1, C_INK, ver, 0, 0);
                int sw2 = nat_signals(u, 0, 0, r->downloads, r->likes, r->works, 0);
                nat_signals(u, rx2 - sw2, ry + 50, r->downloads, r->likes, r->works, 1);
                int right = rx2 - (sw2 > (int)vw ? sw2 : (int)vw) - 20;
                if (flag) { int fw = (int)ui_text_w(u, 1, 20, flag, NULL); ui_text(u, rx2 - sw2 - fw - (sw2 ? 18 : 0), ry + 50, 20, 1, flagc, flag, 0, 0); if (right > rx2 - sw2 - fw - 36) right = rx2 - sw2 - fw - 36; }
                int tx = 184, tw = right - tx;
                ui_text(u, tx, ry + 10, 31, 1, C_INK, r->name, (float)tw, 0);
                ui_text(u, tx, ry + 52, 23, 0, C_MUTED, r->meta, (float)tw, 0);
            } else {
                int cw = (NAT_RIGHT - 24 - 2 * 12) / 3, gx = 24 + (at % 3) * (cw + 12), gh = NAT_GRID_H - 10;
                ui_rrect(u, gx, ry, cw, gh, 10, C_PANEL, 0);
                ui_rrect(u, gx, ry, cw, gh, 10, C_EDGE, 2);
                nat_hit(n, gx, ry, cw, gh, open, "1", 1);
                nat_thumb(u, n, r->id, r->name, gx + 10, ry + 10, 112, 68, 0);
                int tx = gx + 132, tw = cw - 132 - 10;
                ui_text(u, tx, ry + 8, 24, 1, C_INK, r->name, (float)tw, 0);
                ui_text(u, tx, ry + 38, 18, 0, C_MUTED, r->meta, (float)tw, 0);
                float vw = ui_text(u, tx, ry + 62, 18, 1, C_DIM, ver, (float)tw, 0);
                if (flag) ui_text(u, tx + (int)vw + 12, ry + 62, 18, 1, flagc, flag, 0, 0);
                if (also_rm) nat_button(u, n, gx + 10, ry + gh - 52, 126, 44, "REMOVE", C_MUTED, C_INK, 1, rm, "1", 1);
                else nat_signals(u, gx + 12, ry + gh - 36, r->downloads, r->likes, r->works, 1);
                if (lab) nat_button(u, n, gx + cw - 10 - 126, ry + gh - 52, 126, 44, lab, bg, ink, ring, actkey, "1", 1);
            }
            nat_clamp_hits(n, rhit0, 0, u->W, ctop, ctop + vh);
            if (n->sel == at + 1) {
                int cw = (NAT_RIGHT - 24 - 2 * 12) / 3;
                if (cols == 1) nat_ring(u, 24, ry, NAT_RIGHT - 24, 90);
                else nat_ring(u, 24 + (at % 3) * (cw + 12), ry, cw, NAT_GRID_H - 10);
            }
        }
        ui_noclip(u);
        nat_clamp_hits(n, hit0, 0, u->W, ctop, ctop + vh);
        nat_ends(u, n, ctop, vh, sy);
        if (v->nrow == 0) ui_text(u, 24, y + 40, 28, 0, C_DIM, v->manage && (v->query[0] || v->kind || v->srcf || v->azf || v->style[0] || v->tag[0])
                                  ? "Nothing installed matches: clear the search or filters" : v->manage == 2 ? "Everything is up to date" : v->manage && v->kind == 5 ? "No launcher apps installed" : v->manage && v->kind == 6 ? "No controller scripts installed"
                                  : v->manage ? "No catalog plugins installed yet"
                                  : v->kind == 5 ? "No MPC apps listed yet" : v->kind == 6 ? "No controller scripts listed yet" : "Nothing here: try another style or clear the filter", 1000, 0);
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
    nat_card(u, y, 88);
    ui_text(u, 48, y + 14, 28, 1, C_INK, title, 420, 0);
    ui_text(u, 48, y + 52, 21, 0, C_MUTED, desc, 820, 0);
    if (value) ui_text(u, 700, y + 30, 23, 1, C_INK, value, 340, 2);
    nat_button(u, n, 1070, y + 18, 170, 52, button, C_MUTED, C_INK, 1, key, "1", 1);
}
/* page arrows at the right of a sheet's heading */
static void nat_pager(ui_t *u, native_t *n, int pages, const char *page, const char *prev, const char *next) {
    if (!pages) return;
    nat_button(u, n, 1256 - 84, 12, 84, 52, ">", C_LINE, C_INK, 1, next, "1", 1);
    ui_text(u, 1256 - 84 - 110, 26, 23, 1, C_INK, page, 100, 1);
    nat_button(u, n, 1256 - 84 - 110 - 94, 12, 84, 52, "<", C_LINE, C_INK, 1, prev, "1", 1);
}

static void native_draw_sheet(ui_t *u, native_t *n, const nview_t *v, const nsheet_t *s, int Hc) {
    nat_sel_reset(n);
    nat_light = v->light;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; memset(n->shelf_y0, 0, sizeof n->shelf_y0); memset(n->shelf_y1, 0, sizeof n->shelf_y1);
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    static const char *head[5] = { "", "Settings", "Install locations", "Patches to MPC", "About" };
    int y = 82;
    ui_text(u, 24, 20, 34, 1, C_INK, head[s->kind], 700, 0);
    if (s->kind == SHEET_SETTINGS) {
        if (s->theme_can) { nat_setting(u, n, y, "Theme", "Light or dark, on every page at once.", s->theme, "CHANGE", "theme_btn"); y += 96; }
        nat_setting(u, n, y, "Beta plugins", "Show beta releases in Discover. Plugins you have installed always show.", s->beta, "CHANGE", "set_beta_btn"); y += 96;
        nat_setting(u, n, y, "Background server", "Serve the plugin list on your network whenever MPC is on.", s->server, "CHANGE", "set_bgsrv_btn");
        if (s->url[0]) ui_text(u, 370, y + 19, 23, 1, C_MUTED, s->url, 420, 0);
        y += 96;
        nat_setting(u, n, y, "Image cache", "MPC's skin cache fills up and then plugin screens draw black. Clearing restarts MPC.", s->cache, "CLEAR", "set_cache_btn"); y += 96;
        nat_setting(u, n, y, "About", "Version, this MPC, credits and licences.", NULL, "OPEN", "nav_about");
    } else if (s->kind == SHEET_ABOUT) {
        nat_button(u, n, 1256 - 170, 12, 170, 52, "BACK", C_LINE, C_INK, 1, "nav_settings", "1", 1);
        const char *lab[3] = { "VERSION", "INSTALLED COPY", "THIS MPC" }, *val[3] = { s->ver, s->inst, s->mpc };
        for (int i = 0; i < 3; i++, y += 104) {
            nat_card(u, y, 96);
            ui_text(u, 48, y + 14, 20, 1, C_DIM, lab[i], 0, 0);
            ui_text(u, 48, y + 46, 28, 1, C_INK, val[i], 1180, 0);
        }
        nat_card(u, y, 128);
        ui_text(u, 48, y + 14, 20, 1, C_DIM, "CREDITS AND LICENCES", 0, 0);
        ui_text(u, 48, y + 46, 22, 0, C_MUTED, "Built on poloq's mpc-vst-manager (MIT). Addin support: jacob-sabella. Plugin licences are on each plugin.", 1180, 0);
        ui_text(u, 48, y + 82, 22, 0, C_MUTED, "github.com/open-mpc/mpc-vst-plugins  -  NOTICE.md lists every licence.", 1180, 0);
        if (s->net[0]) ui_text(u, 656, 26, 22, 0, C_MUTED, s->net, 400, 2);
    } else if (s->kind == SHEET_LOCATIONS) {
        nat_pager(u, n, s->pages, s->page, "loc_prev", "loc_next");
        nat_button(u, n, s->pages ? 1256 - 84 - 110 - 94 - 190 : 1256 - 170, 12, 170, 52, "RESCAN", C_LINE, C_INK, 1, "loc_rescan", "1", 1);
        for (int i = 0; i < 4; i++) {
            const nloc_t *l = &s->loc[i];
            if (!l->vis) continue;
            char key[24];
            nat_card(u, y, 116);
            ui_text(u, 48, y + 12, 27, 1, C_INK, l->name, 800, 0);
            ui_text(u, 48, y + 48, 21, 0, C_DIM, l->info, 800, 0);
            ui_text(u, 48, y + 80, 21, 0, C_MUTED, l->state, 800, 0);
            int rx = 1232;
            if (l->ok) {
                const char *t = l->ok == 1 ? "OK" : l->ok == 3 ? "NEW" : "NOT USABLE";
                uint32_t c = l->ok == 1 ? C_GREEN : l->ok == 3 ? C_WARN : C_RED;
                int w = (int)ui_text_w(u, 1, 20, t, NULL);
                ui_text(u, rx - w, y + 16, 20, 1, c, t, 0, 0);
                rx -= w + 24;
            }
            if (l->def) { int w = (int)ui_text_w(u, 1, 20, "DEFAULT", NULL); ui_text(u, rx - w, y + 16, 20, 1, C_ACCTXT, "DEFAULT", 0, 0); }
            if (l->bar > 0) { ui_rrect(u, 880, y + 48, 352, 6, 3, C_TRACK, 0); int w = 352 * (l->bar > 20 ? 20 : l->bar) / 20; ui_rrect(u, 880, y + 48, w, 6, 3, C_MUTED, 0); }
            if (l->canpick) { snprintf(key, sizeof key, "loc%d_pick", i + 1); nat_button(u, n, 1052, y + 64, 180, 44, "MAKE DEFAULT", C_MUTED, C_INK, 1, key, "1", 1); }
            else if (l->canreg) { snprintf(key, sizeof key, "loc%d_reg", i + 1); nat_button(u, n, 1052, y + 64, 180, 44, l->canreg == 2 ? "QUEUED - CANCEL" : "REGISTER", l->canreg == 2 ? C_ACCENT : C_MUTED, l->canreg == 2 ? C_ACCTXT : C_INK, 1, key, "1", 1); }
            y += 124;
        }
    } else if (s->kind == SHEET_PATCHES) {
        nat_pager(u, n, s->pages, s->page, "pat_prev", "pat_next");
        static const char *pill[7] = { "", "NOT CHECKED", "STOCK", "APPLIED", "NOT SUPPORTED", "OTHER DEVICE", "CHECK FAILED" };
        static const char *act[5] = { "", "APPLY", "UNDO", "CONFIRM APPLY", "CONFIRM UNDO" };
        for (int i = 0; i < 3; i++) {
            const npat_t *p = &s->pat[i];
            if (!p->vis) continue;
            char key[24];
            nat_card(u, y, 160);
            ui_text(u, 48, y + 12, 27, 1, C_INK, p->title, 940, 0);
            ui_text(u, 48, y + 46, 21, 0, C_MUTED, p->s1, 940, 0);
            ui_text(u, 48, y + 72, 21, 0, C_MUTED, p->s2, 940, 0);
            ui_text(u, 48, y + 102, 19, 0, C_DIM, p->meta, 940, 0);
            ui_text(u, 48, y + 128, 19, 0, C_DIM, p->forw, 940, 0);
            if (p->pill > 0 && p->pill < 7) ui_text(u, 1016, y + 16, 20, 1, p->pill == 3 ? C_GREEN : p->pill >= 4 ? C_WARN : C_DIM, pill[p->pill], 216, 2);
            if (p->canchk) { snprintf(key, sizeof key, "pat%d_chk", i + 1); nat_button(u, n, 1012, y + 54, 220, 44, p->canchk == 2 ? "CHECK AGAIN" : "CHECK", C_MUTED, C_INK, 1, key, "1", 1); }
            if (p->canact > 0 && p->canact < 5) { snprintf(key, sizeof key, "pat%d_act", i + 1); nat_button(u, n, 1012, y + 106, 220, 44, act[p->canact], C_ACCENT, p->canact >= 3 ? 0xffffff : C_ACCTXT, p->canact < 3, key, "1", 1); }
            y += 168;
        }
    }
    nat_footer(u, n, v, Hc, 0);
    if ((s->kind == SHEET_LOCATIONS || s->kind == SHEET_PATCHES) && s->foot[0] && Hc - 92 > y) ui_text(u, 24, Hc - 94, 19, 0, C_DIM, s->foot, 1232, 0);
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
        ui_text(u, 40, 112, 23, 0, C_MUTED, v->found, 1200, 0);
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
    if (v->modal == MODAL_LOADING) {
        ui_text(u, 40, Hc / 2 - 90, 36, 1, C_INK, "Plugin catalog", 1200, 1);
        ui_text(u, 40, Hc / 2 - 30, 24, 0, C_MUTED, v->status[0] ? v->status : "Loading...", 1200, 1);
        nat_button(u, n, 540, Hc / 2 + 40, 200, 64, "REFRESH", C_MUTED, C_INK, 1, "refresh", "1", 1);
        return;
    }
    int cx = 240, cw = 800, cy = 110, ch = 500;
    ui_rrect(u, cx, cy, cw, ch, 16, C_PANEL, 0);
    ui_rrect(u, cx, cy, cw, ch, 16, C_EDGE, 2);
    int x = cx + 40, w = cw - 80;
    if (v->modal == MODAL_CONFIRM) {
        ui_text(u, x, cy + 30, 36, 1, C_INK, "Restart MPC?", (float)w, 0);
        ui_text(u, x, cy + 90, 24, 0, C_MUTED, "MPC closes and opens again to apply:", (float)w, 0);
        ui_text(u, x, cy + 132, 24, 1, C_INK, v->ask1, (float)w, 0);
        ui_text(u, x, cy + 166, 24, 1, C_INK, v->ask2, (float)w, 0);
        ui_text(u, x, cy + 232, 24, 1, C_WARN, "Anything not saved in your project will be lost.", (float)w, 0);
        if (v->dest[0] && strcmp(v->dest, " ")) ui_text(u, x, cy + 302, 22, 0, C_MUTED, v->dest, (float)(v->pick ? w - 190 : w), 0);
        if (v->pick) nat_button(u, n, cx + cw - 40 - 170, cy + 290, 170, 52, "CHANGE", C_MUTED, C_INK, 1, "target_next", "1", 1);
        nat_button(u, n, x, cy + ch - 96, 340, 64, "CANCEL", C_MUTED, C_INK, 1, "confirm_cancel", "1", 1);
        nat_button(u, n, cx + cw - 40 - 340, cy + ch - 96, 340, 64, "RESTART MPC", C_ACCENT, 0xffffff, 0, "confirm_go", "1", 1);
    } else if (v->modal == MODAL_CWARN) {
        static const char *const l[7] = { "The code of this plugin is private: nobody outside the developer can read",
            "or rebuild it. OpenMPC checks the file's checksum, what it asks the system",
            "for and its branding, but not what it does.", "",
            "A plugin runs inside MPC with full access to the device and your projects.",
            "Install it only if you trust its developer.", "" };
        ui_text(u, x, cy + 30, 36, 1, C_INK, "Closed-source plugin", (float)w, 0);
        for (int i = 0; i < 7; i++) ui_text(u, x, cy + 100 + i * 34, 23, 0, C_MUTED, l[i], (float)w, 0);
        nat_button(u, n, x, cy + ch - 96, 340, 64, "CANCEL", C_MUTED, C_INK, 1, "cwarn_cancel", "1", 1);
        nat_button(u, n, cx + cw - 40 - 340, cy + ch - 96, 340, 64, "I UNDERSTAND", C_ACCENT, 0xffffff, 0, "cwarn_go", "1", 1);
    } else {
        ui_text(u, x, cy + 150, 36, 1, C_INK, "Getting your changes ready", (float)w, 1);
        ui_rrect(u, x, cy + 240, w, 16, 8, C_TRACK, 0);
        int bw = w * (v->busy < 0 ? 0 : v->busy > 20 ? 20 : v->busy) / 20;
        if (bw >= 16) ui_rrect(u, x, cy + 240, bw, 16, 8, C_ACCENT, 0);
        ui_text(u, x, cy + 290, 22, 0, C_MUTED, v->status, (float)w, 1);
    }
}
#endif
