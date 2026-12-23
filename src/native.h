/* The native DISCOVER screen (DESIGN.md "The native screen for 3.0"): draws an nview_t with ui.h and records what a tap on each part does.
 * A tap becomes "set this key to this value" on the engine, the same keys the skin page used (momentary ones are pressed and released);
 * the chips use keys of their own (nv_kind<N>, sort, style_set<N>, tag_set<N>, filters_clear). No engine access here: a snapshot in, a picture
 * and a list of hit areas out, so the host test can draw it and tap it. */
#ifndef PM_NATIVE_H
#define PM_NATIVE_H
#include "ui.h"
#include "nview.h"

#define C_BG 0x0c0c0d
#define C_PANEL 0x151517
#define C_LINE 0x3a3c41
#define C_INK 0xececed
#define C_DIM 0x9da1a7
#define C_MUTED 0xb4b7bc
#define C_RED 0xe0342c
#define C_AMBER 0xf0a830
#define C_GREEN 0x7fd6a8
#define C_PURPLE 0xc3a6ff
#define C_BLUE 0x7fb5ff

typedef struct { int x, y, w, h; char key[24], val[8]; int momentary; } nhit_t;
typedef struct {
    nhit_t hit[200]; int nhit;
    /* a thumbnail for a plugin id: RGB bytes with its size, or NULL (the screen then shows initials) */
    const uint8_t *(*tile)(void *ud, const char *id, int large, int *w, int *h);
    void *tile_ud;
    int fit;   /* rows the list had room for at the last draw */
    /* scrolling: the host sets sy / sx before native_draw (pixels, clamped by it to max_y / max_sx from the last draw) */
    int sy, sx[2];
    int max_y, max_sx[2];          /* how far the list (or the details) and each shelf can scroll */
    int vp_y0, vp_y1;              /* the area sy scrolls (0, 0: nothing scrolls vertically) */
    int shelf_y0[2], shelf_y1[2];  /* the rows of tiles on the home that swipe sideways (0: none) */
    int pos_a, pos_b, pos_n;       /* the list's visible rows a..b of n, for the footer */
    int hdr_h;                     /* the list: the height of the chips above its first row (they scroll away with it) */
} native_t;
#define NAT_RH 96                   /* a list row, with its gap */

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
        ui_rrect(u, x, y, w, h, 6, 0x24262a, 0);
        ui_text(u, x, y + (h - 34) / 2, 34, 1, C_INK, ini, (float)w, 1);
    }
}

static const char *nat_state_label(int s, uint32_t *bg, uint32_t *ink, int *ring) {
    *ring = 0; *ink = 0x1a1205; *bg = C_AMBER;
    switch (s) {
    case 1: return "INSTALL";
    case 2: return "UPDATE";
    case 3: *ring = 1; *ink = C_INK; *bg = C_LINE; return "INSTALLED";
    case 4: case 5: *ring = 1; *ink = C_AMBER; *bg = C_AMBER; return "QUEUED";
    case 6: *ring = 1; *ink = C_RED; *bg = C_RED; return "REMOVING";
    case 7: *ring = 1; *ink = C_DIM; *bg = C_LINE; return "DISABLED";
    case 9: return "REGISTER";
    case 10: *ring = 1; *ink = C_AMBER; *bg = C_AMBER; return "QUEUED";
    default: return NULL;
    }
}

#define NAT_RIGHT 1184   /* where a scrolling page ends: the scroll buttons stand right of it */
static void nat_chip_rows(ui_t *u, native_t *n, const char *keyfmt, int first, ui_chip_t *c, int nc, int *y, int h, float fs, int maxrows) {
    int shown = ui_chips_layout(u, c, nc, 24, *y, NAT_RIGHT - 24, h, 14, 8, fs, maxrows);
    ui_chips_draw(u, c, nc, 14, fs, C_PANEL, C_LINE, C_AMBER, C_INK, C_DIM);
    for (int i = 0; i < nc; i++) {
        if (!c[i].shown) continue;
        char key[24];
        snprintf(key, sizeof key, keyfmt, first + i);
        nat_hit(n, c[i].x, c[i].y, c[i].w, c[i].h, key, "1", 1);
    }
    int rows = 0;
    for (int i = 0; i < nc; i++) if (c[i].shown && c[i].y > *y + rows * (h + 8) - 1) rows = (c[i].y - *y) / (h + 8) + 1;
    (void)shown;
    *y += rows * (h + 8);
}

/* the footer: status on the left; paging, UPDATE ALL and APPLY on the right (paging 0: the details view has neither) */
static void nat_footer(ui_t *u, native_t *n, const nview_t *v, int Hc, int paging) {
    int fy = Hc - 60;
    ui_fill(u, 0, fy - 6, u->W, 1, 0x222326);
    ui_text(u, 24, fy + 13, 23, 0, v->status_kind == 2 ? C_RED : C_MUTED, v->status, 600, 0);
    int fx = 1256;
    if (v->apply) {
        static const char *al[5] = { "", "APPLY", "PREPARING...", "RESTART MPC", "RETRY" };
        fx -= 220;
        nat_button(u, n, fx, fy + 2, 220, 48, al[v->apply], C_AMBER, 0x1a1205, 0, v->apply == 2 ? "" : "apply", "1", 1);
        fx -= 10;
    }
    if (paging && v->updates > 0 && !v->home) { fx -= 200; nat_button(u, n, fx, fy + 2, 200, 48, "UPDATE ALL", C_AMBER, C_AMBER, 1, "update_all", "1", 1); fx -= 10; }
    if (paging && !v->home && n->pos_n > 0) {   /* where in the list; TOP when scrolled down */
        char pg[48];
        snprintf(pg, sizeof pg, "%d\xe2\x80\x93%d of %d", n->pos_a, n->pos_b, n->pos_n);
        fx -= 220;
        ui_text(u, fx, fy + 12, 25, 1, C_INK, pg, 210, 2);
    }
}

/* the scroll buttons at the right edge, beside a page that scrolls: to the top, a page up, a page down, to the bottom; a thin bar shows where it is */
static void nat_nav(ui_t *u, native_t *n, int top, int h, int sy) {
    if (n->max_y <= 0) return;
    static const char *keys[4] = { "scroll_top", "scroll_up", "scroll_down", "scroll_end" };
    int bw = 72, bh = 72, gap = 12, x = 1200, y = top + (h - (4 * bh + 3 * gap)) / 2;
    int th = h * h / (h + n->max_y);
    if (th < 40) th = 40;
    ui_fill(u, 1190, top, 4, h, 0x16171a);
    ui_fill(u, 1190, top + (h - th) * sy / n->max_y, 4, th, C_DIM);
    for (int i = 0; i < 4; i++, y += bh + gap) {
        int up = i < 2, end = i == 0 || i == 3, live = up ? sy > 0 : sy < n->max_y;
        uint32_t ink = live ? C_INK : C_DIM;
        ui_rrect(u, x, y, bw, bh, 14, C_LINE, 0);
        int cx = x + bw / 2, ty = y + bh / 2 - 10 + (end ? (up ? 4 : -4) : 0);
        for (int r = 0; r < 20; r++) ui_fill(u, cx - r, up ? ty + r : ty + 19 - r, 2 * r + 1, 1, ink);
        if (end) ui_fill(u, cx - 19, up ? ty - 9 : ty + 24, 39, 5, ink);
        nat_hit(n, x, y, bw, bh, keys[i], "1", 1);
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
    const ndet_t *d = &v->d;
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; n->shelf_y0[0] = n->shelf_y0[1] = 0;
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
            rx -= 190; nat_button(u, n, rx, y, 190, 52, "REINSTALL", C_AMBER, 0x1a1205, 0, "d_reinstall", "1", 1);
        } else {
            const char *lab = nat_state_label(d->state, &bg, &ink, &ring);
            if (d->installed) { rx -= 130; nat_button(u, n, rx, y, 130, 52, "MORE", C_LINE, C_INK, 1, "d_more", "1", 1); rx -= 12; }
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
        struct { const char *l; const char *val; uint32_t col; } f[8] = {
            { "VERSION", d->ver, C_INK }, { "CHANNEL", d->chan, !strcmp(d->chan, "Beta") ? C_AMBER : C_INK },
            { "SIZE", d->size, C_INK }, { "RELEASED", d->released, C_INK },
            { "DOWNLOADS", d->downloads, C_INK }, { "CPU", d->cpu, d->cpuk == 3 ? C_RED : d->cpuk == 2 ? C_AMBER : d->cpuk == 1 ? C_GREEN : C_DIM },
            { "TESTED ON", d->tested, d->tested_ok ? C_GREEN : C_DIM }, { NULL, NULL, 0 } };
        for (int i = 0; f[i].l; i++) {
            int fx = lx + (i % 2) * 262, fy = y + (i / 2) * 68;
            ui_text(u, fx, fy, 19, 1, C_DIM, f[i].l, 0, 0);
            ui_text(u, fx, fy + 22, 26, 1, f[i].col, f[i].val, 250, 0);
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
    y = nat_para(u, rx, y, rw, 26, 0, C_INK, d->summary, d->closed ? 4 : 12, 36) + 18;
    if (d->wnk == 1 && d->wn[0]) {
        ui_text(u, rx, y, 20, 1, C_DIM, d->wn_head, 0, 0);
        y = nat_para(u, rx, y + 28, rw, 23, 0, C_MUTED, d->wn, 10, 31) + 16;
    }
    if (d->ntags > 0) {
        ui_text(u, rx, y, 20, 1, C_DIM, d->tags_head, 0, 0);
        y += 28;
        ui_chip_t tc[8];
        for (int i = 0; i < d->ntags && i < 8; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", d->tag[i]); tc[i].count = -1; }
        int shown = ui_chips_layout(u, tc, d->ntags, rx, y, rw, 44, 16, 10, 22, 2);
        ui_chips_draw(u, tc, d->ntags, 16, 22, C_PANEL, C_LINE, C_AMBER, C_INK, C_DIM);
        for (int i = 0; i < shown; i++) { char key[24]; snprintf(key, sizeof key, "d_tag%d", i + 1); nat_hit(n, tc[i].x, tc[i].y, tc[i].w, tc[i].h, key, "1", 1); if (tc[i].y + tc[i].h > y) y = tc[i].y + tc[i].h; }
    }
    ui_noclip(u);
    nat_clamp_hits(n, hit0, 0, u->W, vtop, vtop + vh);
    {
        int end = (lend > y ? lend : y) + sy - vtop + 16;   /* the content's height, from the body's top */
        n->max_y = end > vh ? end - vh : 0;
        nat_nav(u, n, vtop, vh, sy > n->max_y ? n->max_y : sy);
    }
    nat_footer(u, n, v, Hc, 0);
}

/* The whole DISCOVER screen into u (W x Hc: the part above the tab bar). Returns nothing; n->hit is rebuilt. */
static void native_draw(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    if (v->det) { native_draw_detail(u, n, v, Hc); return; }
    n->nhit = 0; n->vp_y0 = n->vp_y1 = n->max_y = n->pos_n = 0; n->shelf_y0[0] = n->shelf_y0[1] = 0;
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    /* the top row: back to the shelves (a list), the search, the sort */
    int x = 24;
    if (!v->home) { nat_button(u, n, x, y, 170, 52, "SHELVES", C_LINE, C_INK, 1, "home_show", "1", 1); x += 182; }
    {
        int sw = v->home ? 680 : 400;
        ui_rrect(u, x, y, sw, 52, 26, C_PANEL, 0);
        ui_rrect(u, x, y, sw, 52, 26, C_LINE, 2);
        ui_text(u, x + 22, y + 12, 27, 0, v->query[0] ? C_INK : C_DIM, v->query[0] ? v->query : "Search plugins", (float)(sw - 70), 0);
        if (v->query[0]) { ui_text(u, x + sw - 42, y + 9, 32, 1, C_DIM, "x", 24, 1); nat_hit(n, x + sw - 56, y, 56, 52, "q_clear", "1", 1); nat_hit(n, x, y, sw - 56, 52, "search_btn", "1", 1); }
        else nat_hit(n, x, y, sw, 52, "search_btn", "1", 1);
        x += sw + 12;
    }
    nat_button(u, n, 1256 - 170, y, 170, 52, "REFRESH", C_LINE, C_INK, 1, "refresh", "1", 1);   /* read the catalog and the drive again */
    if (!v->home) {
        static const char *sn[4] = { "Name", "Newest", "Popular", "Updated" };
        static const int sv[4] = { 0, 1, 2, 3 };
        for (int i = 0; i < 4; i++) {
            char val[4];
            snprintf(val, sizeof val, "%d", sv[i]);
            int w = (int)ui_text_w(u, 1, 22, sn[i], NULL) + 34;
            if (x + w > 1256) break;
            nat_button(u, n, x, y, w, 52, sn[i], v->sort == sv[i] ? C_AMBER : C_LINE, v->sort == sv[i] ? 0x1a1205 : C_INK, v->sort != sv[i], "sort", val, 0);
            if (v->sort == sv[i]) n->hit[n->nhit - 1].momentary = 0;
            x += w + 6;
        }
    }
    y += 52 + 14;

    if (v->home) {
        /* kind pads */
        static const char *kn[6] = { "Instruments", "Effects", "MIDI", "Addins", "Apps", "Controllers" };
        static const int kk[6] = { 1, 2, 4, 3, 5, 6 };
        static const uint32_t kc[6] = { 0xe0342c, 0xf0a830, 0x7fd6a8, 0xc3a6ff, 0x7fb5ff, 0xff8fb8 };
        ui_text(u, 24, y, 20, 1, C_DIM, "BROWSE BY KIND", 0, 0);
        y += 28;
        for (int i = 0; i < 6; i++) {
            int px = 24 + i * (195 + 12);
            char key[24], cnt[16];
            ui_rrect(u, px, y, 195, 68, 10, C_PANEL, 0);
            ui_rrect(u, px, y, 195, 68, 10, 0x222326, 2);
            ui_fill(u, px + 12, y + 61, 171, 4, kc[i]);
            ui_text(u, px + 12, y + 17, 24, 1, C_INK, kn[i], 130, 0);
            snprintf(cnt, sizeof cnt, "%d", v->kind_n[kk[i]]);
            ui_text(u, px + 195 - 10 - 38, y + 17, 24, 1, kc[i], cnt, 38, 2);
            snprintf(key, sizeof key, "hk_open%d", kk[i]);
            nat_hit(n, px, y, 195, 54, key, "1", 1);
        }
        y += 68 + 22;
        for (int sec = 0; sec < 2; sec++) {
            const ntile_t *t = sec ? v->picks : v->news;
            int nt = sec ? v->npicks : v->nnews;
            ui_text(u, 24, y, 20, 1, C_DIM, sec ? "PICKS" : (v->news_head[0] ? v->news_head : "NEW THIS WEEK"), 0, 0);
            if (!sec) nat_button(u, n, 1256 - 190, y - 10, 190, 40, "SEE ALL NEW", C_LINE, C_INK, 1, "hn_all", "1", 1);
            y += 34;
            {   /* a row of tiles that swipes sideways: the tiles are drawn shifted by sx and clipped to the row */
                int hit0 = n->nhit, tw = 400, gap = 16, ntiles = nt < NV_TILES ? nt : NV_TILES;
                n->shelf_y0[sec] = y; n->shelf_y1[sec] = y + 136;
                n->max_sx[sec] = ntiles * (tw + gap) - gap - 1232 > 0 ? ntiles * (tw + gap) - gap - 1232 : 0;
                int sx = n->sx[sec] < 0 ? 0 : n->sx[sec] > n->max_sx[sec] ? n->max_sx[sec] : n->sx[sec];
                ui_clip(u, 12, y, 1256, 136);
                for (int i = 0; i < ntiles; i++) {
                    int tx = 24 + i * (tw + gap) - sx;
                    char key[24];
                    if (tx + tw < 12 || tx > 1268) continue;
                    ui_rrect(u, tx, y, tw, 136, 10, C_PANEL, 0);
                    ui_rrect(u, tx, y, tw, 136, 10, 0x222326, 2);
                    nat_thumb(u, n, t[i].id, t[i].title, tx + 12, y + 14, 136, 68, 0);
                    if (t[i].badge[0]) { ui_rrect(u, tx + 12, y + 96, 136, 28, 14, C_AMBER, 0); ui_text(u, tx + 12, y + 99, 19, 1, 0x1a1205, t[i].badge, 136, 1); }
                    ui_text(u, tx + 164, y + 14, 30, 1, C_INK, t[i].title, 226, 0);
                    ui_text(u, tx + 164, y + 56, 23, 0, C_MUTED, t[i].sub, 226, 0);
                    snprintf(key, sizeof key, sec ? "hp_t%d" : "hn_t%d", i + 1);
                    nat_hit(n, tx, y, tw, 136, key, "1", 1);
                }
                ui_noclip(u);
                nat_clamp_hits(n, hit0, 12, 1268, y, y + 136);
                if (n->max_sx[sec] > 0) {   /* where in the row: a thin bar under it */
                    int tw2 = 1232, th = tw2 * 1232 / (1232 + n->max_sx[sec]);
                    ui_fill(u, 24, y + 142, tw2, 4, 0x222326);
                    ui_fill(u, 24 + (tw2 - th) * sx / n->max_sx[sec], y + 142, th, 4, C_DIM);
                }
            }
            y += 136 + 24;
        }
    } else {
        /* the chips and the rows are one tall page that scrolls by sy under the top row and above the footer */
        int ctop = y, foot = Hc - 70, vh = foot + 6 - ctop, hit0 = n->nhit;
        int sy = n->sy < 0 ? 0 : n->sy;
        n->vp_y0 = ctop; n->vp_y1 = ctop + vh;
        ui_clip(u, 0, ctop, u->W, vh);
        y = ctop - sy;
        /* kind chips, then the styles and tags of what is listed */
        static const char *kn[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
        static const int ko[7] = { 0, 1, 2, 4, 3, 5, 6 };   /* the order shown; ko is the engine's kind number */
        ui_chip_t kc[7];
        for (int i = 0; i < 7; i++) { memset(&kc[i], 0, sizeof kc[i]); snprintf(kc[i].label, sizeof kc[i].label, "%s", kn[i]); kc[i].count = v->kind_n[ko[i]]; kc[i].on = v->kind == ko[i]; }
        int ky = y;
        int sh = ui_chips_layout(u, kc, 7, 24, ky, NAT_RIGHT - 24, 46, 16, 8, 22, 1);
        ui_chips_draw(u, kc, 7, 16, 22, C_PANEL, C_LINE, C_AMBER, C_INK, C_DIM);
        for (int i = 0; i < sh; i++) { char key[24]; snprintf(key, sizeof key, "nv_kind%d", ko[i]); nat_hit(n, kc[i].x, kc[i].y, kc[i].w, kc[i].h, key, "1", 1); }
        y += 46 + 8;
        if (v->nstyles > 0) {
            ui_chip_t sc[NV_CHIPS];
            for (int i = 0; i < v->nstyles; i++) { memset(&sc[i], 0, sizeof sc[i]); snprintf(sc[i].label, sizeof sc[i].label, "%s", v->styles[i].label); sc[i].count = v->styles[i].count; sc[i].on = v->styles[i].on; }
            nat_chip_rows(u, n, "style_set%d", 1, sc, v->nstyles, &y, 42, 22, 1);
        }
        if (v->ntags > 0) {
            ui_chip_t tc[NV_CHIPS];
            for (int i = 0; i < v->ntags; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", v->tags[i].label); tc[i].count = v->tags[i].count; tc[i].on = v->tags[i].on; }
            nat_chip_rows(u, n, "tag_set%d", 1, tc, v->ntags, &y, 40, 21, 1);
        }
        /* the breadcrumb of what is chosen, with one tap to clear it */
        if (v->kind || v->style[0] || v->tag[0] || v->query[0]) {
            char crumb[400] = "";
            static const char *kl[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
            snprintf(crumb, sizeof crumb, "%s%s%s%s%s%s%s", kl[v->kind], v->style[0] ? "  \xe2\x80\xba  " : "", v->style, v->tag[0] ? "  \xe2\x80\xba  #" : "", v->tag,
                     v->query[0] ? "  \xe2\x80\xba  \xe2\x80\x9c" : "", v->query[0] ? v->query : "");
            if (v->query[0]) strncat(crumb, "\xe2\x80\x9d", sizeof crumb - strlen(crumb) - 1);
            float cw = ui_text(u, 24, y + 2, 22, 0, C_MUTED, crumb, 900, 0);
            ui_text(u, 24 + (int)cw + 16, y - 1, 28, 1, C_DIM, "x", 24, 0);
            nat_hit(n, 24 + (int)cw + 4, y - 6, 52, 38, "filters_clear", "1", 1);
            y += 34;
        }
        y += 4;
        /* the rows: after the chips, one tall list; the engine sent the window v->first.. that shows */
        int rh = NAT_RH, rows_y = y;
        n->hdr_h = rows_y - (ctop - sy);
        n->fit = vh / rh < 1 ? 1 : vh / rh;
        n->max_y = n->hdr_h + v->total * rh - vh > 0 ? n->hdr_h + v->total * rh - vh : 0;
        if (sy > n->max_y) sy = n->max_y;
        n->pos_n = v->total;
        n->pos_a = v->total ? (sy > n->hdr_h ? (sy - n->hdr_h) / rh : 0) + 1 : 0;
        { int rel = sy + vh - n->hdr_h; n->pos_b = v->total && rel > 8 ? (rel - 8) / rh + 1 : 0; if (n->pos_b > v->total) n->pos_b = v->total; }
        for (int i = 0; i < v->nrow; i++) {
            const nrow_t *r = &v->row[i];
            int ry = rows_y + (v->first + i) * rh, rhit0 = n->nhit;
            char key[24];
            if (ry + 90 < ctop || ry > ctop + vh) continue;
            ui_rrect(u, 24, ry, NAT_RIGHT - 24, 90, 10, C_PANEL, 0);
            ui_rrect(u, 24, ry, NAT_RIGHT - 24, 90, 10, 0x222326, 2);
            nat_thumb(u, n, r->id, r->name, 34, ry + 11, 136, 68, 0);
            snprintf(key, sizeof key, "row%d_open", v->first + i + 1);
            nat_hit(n, 24, ry, 740, 90, key, "1", 1);
            int rx = NAT_RIGHT - 14 - 12;
            uint32_t bg, ink; int ring;
            const char *lab = nat_state_label(r->state, &bg, &ink, &ring);
            if (lab) { rx -= 170; nat_button(u, n, rx, ry + 17, 170, 56, lab, bg, ink, ring, (snprintf(key, sizeof key, "row%d_act", v->first + i + 1), key), "1", 1); rx -= 14; }
            char ver[60];
            snprintf(ver, sizeof ver, "%s%s%s", r->from[0] && r->from[0] != ' ' ? r->from : "", r->from[0] && r->from[0] != ' ' ? "  \xe2\x86\x92  " : "", r->ver);
            float vw = ui_text_w(u, 1, 25, ver, NULL);
            ui_text(u, rx - (int)vw, ry + 10, 25, 1, C_INK, ver, 0, 0);
            int by = ry + 50;   /* badges under the version, right to left */
            if (r->closed) { rx -= 0; ui_text(u, rx - 110, by, 20, 1, C_PURPLE, "CLOSED", 0, 0); }
            else if (r->chan == 2) ui_text(u, rx - 62, by, 20, 1, C_AMBER, "BETA", 0, 0);
            else if (r->cpu) ui_text(u, rx - 52, by, 20, 1, C_RED, "CPU", 0, 0);
            int tx = 184, tw = rx - 150 - tx;
            ui_text(u, tx, ry + 10, 31, 1, C_INK, r->name, (float)tw, 0);
            ui_text(u, tx, ry + 52, 23, 0, C_MUTED, r->meta, (float)tw, 0);
            nat_clamp_hits(n, rhit0, 0, u->W, ctop, ctop + vh);
        }
        ui_noclip(u);
        nat_clamp_hits(n, hit0, 0, u->W, ctop, ctop + vh);
        nat_nav(u, n, ctop, vh, sy);
        if (v->nrow == 0) ui_text(u, 24, y + 40, 28, 0, C_DIM, v->kind == 5 ? "No MPC apps listed yet" : "Nothing here: try another style or clear the filter", 1000, 0);
    }
    nat_footer(u, n, v, Hc, 1);
}
#endif
