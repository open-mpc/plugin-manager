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
    int fit;   /* rows the list had room for at the last draw (the engine pages by this many) */
} native_t;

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

static void nat_button(ui_t *u, native_t *n, int x, int y, int w, int h, const char *label, uint32_t bg, uint32_t ink, int ring, const char *key, const char *val, int mom) {
    if (ring) { ui_rrect(u, x, y, w, h, h / 2, C_PANEL, 0); ui_rrect(u, x, y, w, h, h / 2, bg, 2); }
    else ui_rrect(u, x, y, w, h, h / 2, bg, 0);
    ui_text(u, x, y + (h - 18) / 2, 18, 1, ink, label, (float)w, 1);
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

static void nat_chip_rows(ui_t *u, native_t *n, const char *keyfmt, int first, ui_chip_t *c, int nc, int *y, int h, float fs, int maxrows) {
    int shown = ui_chips_layout(u, c, nc, 24, *y, 1232, h, 14, 8, fs, maxrows);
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

/* The whole DISCOVER screen into u (W x Hc: the part above the tab bar). Returns nothing; n->hit is rebuilt. */
static void native_draw(ui_t *u, native_t *n, const nview_t *v, int Hc) {
    n->nhit = 0;
    ui_fill(u, 0, 0, u->W, Hc, C_BG);
    int y = 12;
    /* the top row: back to the shelves (a list), the search, the sort */
    int x = 24;
    if (!v->home) { nat_button(u, n, x, y, 150, 44, "SHELVES", C_LINE, C_INK, 1, "home_show", "1", 1); x += 162; }
    {
        int sw = v->home ? 680 : 440;
        ui_rrect(u, x, y, sw, 44, 22, C_PANEL, 0);
        ui_rrect(u, x, y, sw, 44, 22, C_LINE, 2);
        ui_text(u, x + 20, y + 11, 22, 0, v->query[0] ? C_INK : C_DIM, v->query[0] ? v->query : "Search plugins", (float)(sw - 70), 0);
        if (v->query[0]) { ui_text(u, x + sw - 40, y + 9, 26, 1, C_DIM, "x", 20, 1); nat_hit(n, x + sw - 50, y, 50, 44, "q_clear", "1", 1); nat_hit(n, x, y, sw - 50, 44, "search_btn", "1", 1); }
        else nat_hit(n, x, y, sw, 44, "search_btn", "1", 1);
        x += sw + 12;
    }
    if (!v->home) {
        static const char *sn[4] = { "Name", "Newest", "Popular", "Updated" };
        static const int sv[4] = { 0, 1, 2, 3 };
        for (int i = 0; i < 4; i++) {
            char val[4];
            snprintf(val, sizeof val, "%d", sv[i]);
            int w = (int)ui_text_w(u, 1, 18, sn[i], NULL) + 30;
            if (x + w > 1256) break;
            nat_button(u, n, x, y, w, 44, sn[i], v->sort == sv[i] ? C_AMBER : C_LINE, v->sort == sv[i] ? 0x1a1205 : C_INK, v->sort != sv[i], "sort", val, 0);
            if (v->sort == sv[i]) n->hit[n->nhit - 1].momentary = 0;
            x += w + 6;
        }
    }
    y += 44 + 14;

    if (v->home) {
        /* kind pads */
        static const char *kn[6] = { "Instruments", "Effects", "MIDI", "Addins", "Apps", "Controllers" };
        static const int kk[6] = { 1, 2, 4, 3, 5, 6 };
        static const uint32_t kc[6] = { 0xe0342c, 0xf0a830, 0x7fd6a8, 0xc3a6ff, 0x7fb5ff, 0xff8fb8 };
        ui_text(u, 24, y, 15, 1, C_DIM, "BROWSE BY KIND", 0, 0);
        y += 24;
        for (int i = 0; i < 6; i++) {
            int px = 24 + i * (195 + 12);
            char key[24], cnt[16];
            ui_rrect(u, px, y, 195, 54, 10, C_PANEL, 0);
            ui_rrect(u, px, y, 195, 54, 10, 0x222326, 2);
            ui_fill(u, px + 12, y + 48, 171, 4, kc[i]);
            ui_text(u, px + 14, y + 14, 19, 1, C_INK, kn[i], 120, 0);
            snprintf(cnt, sizeof cnt, "%d", v->kind_n[kk[i]]);
            ui_text(u, px + 195 - 12 - 40, y + 14, 19, 1, kc[i], cnt, 40, 2);
            snprintf(key, sizeof key, "hk_open%d", kk[i]);
            nat_hit(n, px, y, 195, 54, key, "1", 1);
        }
        y += 54 + 24;
        for (int sec = 0; sec < 2; sec++) {
            const ntile_t *t = sec ? v->picks : v->news;
            int nt = sec ? v->npicks : v->nnews;
            ui_text(u, 24, y, 15, 1, C_DIM, sec ? "PICKS" : (v->news_head[0] ? v->news_head : "NEW THIS WEEK"), 0, 0);
            if (!sec) nat_button(u, n, 1256 - 140, y - 6, 140, 30, "SEE ALL NEW", C_LINE, C_INK, 1, "hn_all", "1", 1);
            y += 28;
            for (int i = 0; i < nt && i < NV_TILES; i++) {
                int tx = 24 + i * (400 + 16);
                char key[24];
                ui_rrect(u, tx, y, 400, 124, 10, C_PANEL, 0);
                ui_rrect(u, tx, y, 400, 124, 10, 0x222326, 2);
                nat_thumb(u, n, t[i].id, t[i].title, tx + 12, y + 14, 136, 68, 0);
                if (t[i].badge[0]) { ui_rrect(u, tx + 12, y + 92, 136, 22, 11, C_AMBER, 0); ui_text(u, tx + 12, y + 94, 16, 1, 0x1a1205, t[i].badge, 136, 1); }
                ui_text(u, tx + 164, y + 14, 26, 1, C_INK, t[i].title, 222, 0);
                ui_text(u, tx + 164, y + 48, 20, 0, C_MUTED, t[i].sub, 222, 0);
                snprintf(key, sizeof key, sec ? "hp_open%d" : "hn_open%d", i + 1);
                nat_hit(n, tx, y, 400, 124, key, "1", 1);
            }
            y += 124 + 22;
        }
    } else {
        /* kind chips, then the styles and tags of what is listed */
        static const char *kn[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
        static const int ko[7] = { 0, 1, 2, 4, 3, 5, 6 };   /* the order shown; ko is the engine's kind number */
        ui_chip_t kc[7];
        for (int i = 0; i < 7; i++) { memset(&kc[i], 0, sizeof kc[i]); snprintf(kc[i].label, sizeof kc[i].label, "%s", kn[i]); kc[i].count = v->kind_n[ko[i]]; kc[i].on = v->kind == ko[i]; }
        int ky = y;
        int sh = ui_chips_layout(u, kc, 7, 24, ky, 1232, 38, 16, 8, 20, 1);
        ui_chips_draw(u, kc, 7, 16, 20, C_PANEL, C_LINE, C_AMBER, C_INK, C_DIM);
        for (int i = 0; i < sh; i++) { char key[24]; snprintf(key, sizeof key, "nv_kind%d", ko[i]); nat_hit(n, kc[i].x, kc[i].y, kc[i].w, kc[i].h, key, "1", 1); }
        y += 38 + 8;
        if (v->nstyles > 0) {
            ui_chip_t sc[NV_CHIPS];
            for (int i = 0; i < v->nstyles; i++) { memset(&sc[i], 0, sizeof sc[i]); snprintf(sc[i].label, sizeof sc[i].label, "%s", v->styles[i].label); sc[i].count = v->styles[i].count; sc[i].on = v->styles[i].on; }
            nat_chip_rows(u, n, "style_set%d", 1, sc, v->nstyles, &y, 34, 18, 2);
        }
        if (v->ntags > 0) {
            ui_chip_t tc[NV_CHIPS];
            for (int i = 0; i < v->ntags; i++) { memset(&tc[i], 0, sizeof tc[i]); snprintf(tc[i].label, sizeof tc[i].label, "#%s", v->tags[i].label); tc[i].count = v->tags[i].count; tc[i].on = v->tags[i].on; }
            nat_chip_rows(u, n, "tag_set%d", 1, tc, v->ntags, &y, 30, 16, 1);
        }
        /* the breadcrumb of what is chosen, with one tap to clear it */
        if (v->kind || v->style[0] || v->tag[0] || v->query[0]) {
            char crumb[400] = "";
            static const char *kl[7] = { "All", "Instruments", "Effects", "Addins", "MIDI", "Apps", "Controllers" };
            snprintf(crumb, sizeof crumb, "%s%s%s%s%s%s%s", kl[v->kind], v->style[0] ? "  \xe2\x80\xba  " : "", v->style, v->tag[0] ? "  \xe2\x80\xba  #" : "", v->tag,
                     v->query[0] ? "  \xe2\x80\xba  \xe2\x80\x9c" : "", v->query[0] ? v->query : "");
            if (v->query[0]) strncat(crumb, "\xe2\x80\x9d", sizeof crumb - strlen(crumb) - 1);
            float cw = ui_text(u, 24, y + 2, 18, 0, C_MUTED, crumb, 900, 0);
            ui_text(u, 24 + (int)cw + 14, y, 22, 1, C_DIM, "x", 20, 0);
            nat_hit(n, 24 + (int)cw + 4, y - 4, 40, 30, "filters_clear", "1", 1);
            y += 26;
        }
        y += 4;
        /* the rows */
        int foot = Hc - 60, rh = 84;
        n->fit = (foot + 6 - y) / rh;
        if (n->fit < 1) n->fit = 1;
        if (n->fit > NV_ROWS) n->fit = NV_ROWS;
        for (int i = 0; i < v->nrow && y + rh <= foot + 6; i++, y += rh) {
            const nrow_t *r = &v->row[i];
            char key[24];
            ui_rrect(u, 24, y, 1232, 78, 10, C_PANEL, 0);
            ui_rrect(u, 24, y, 1232, 78, 10, 0x222326, 2);
            nat_thumb(u, n, r->id, r->name, 34, y + 5, 136, 68, 0);
            snprintf(key, sizeof key, "r%d_open", i + 1);
            nat_hit(n, 24, y, 800, 78, key, "1", 1);
            int rx = 1256 - 14;
            uint32_t bg, ink; int ring;
            const char *lab = nat_state_label(r->state, &bg, &ink, &ring);
            if (lab) { rx -= 150; nat_button(u, n, rx, y + 17, 150, 44, lab, bg, ink, ring, (snprintf(key, sizeof key, "r%d_act", i + 1), key), "1", 1); rx -= 14; }
            char ver[60];
            snprintf(ver, sizeof ver, "%s%s%s", r->from[0] && r->from[0] != ' ' ? r->from : "", r->from[0] && r->from[0] != ' ' ? "  \xe2\x86\x92  " : "", r->ver);
            float vw = ui_text_w(u, 1, 20, ver, NULL);
            ui_text(u, rx - (int)vw, y + 10, 20, 1, C_INK, ver, 0, 0);
            int by = y + 44;   /* badges under the version, right to left */
            if (r->closed) { rx -= 0; ui_text(u, rx - 90, by, 16, 1, C_PURPLE, "CLOSED", 0, 0); }
            else if (r->chan == 2) ui_text(u, rx - 50, by, 16, 1, C_AMBER, "BETA", 0, 0);
            else if (r->cpu) ui_text(u, rx - 40, by, 16, 1, C_RED, "CPU", 0, 0);
            int tx = 184, tw = rx - 150 - tx;
            ui_text(u, tx, y + 10, 26, 1, C_INK, r->name, (float)tw, 0);
            ui_text(u, tx, y + 44, 19, 0, C_MUTED, r->meta, (float)tw, 0);
        }
        if (v->nrow == 0) ui_text(u, 24, y + 40, 24, 0, C_DIM, v->kind == 5 ? "No MPC apps listed yet" : "Nothing here: try another style or clear the filter", 1000, 0);
    }
    /* the footer: status on the left; paging, UPDATE ALL and APPLY on the right */
    int fy = Hc - 52;
    ui_fill(u, 0, fy - 6, u->W, 1, 0x222326);
    ui_text(u, 24, fy + 12, 19, 0, v->status_kind == 2 ? C_RED : C_MUTED, v->status, 620, 0);
    int fx = 1256;
    if (v->apply) {
        static const char *al[5] = { "", "APPLY", "PREPARING...", "RESTART MPC", "RETRY" };
        fx -= 190;
        nat_button(u, n, fx, fy + 2, 190, 40, al[v->apply], C_AMBER, 0x1a1205, 0, v->apply == 2 ? "" : "apply", "1", 1);
        fx -= 10;
    }
    if (v->updates > 0 && !v->home) { fx -= 170; nat_button(u, n, fx, fy + 2, 170, 40, "UPDATE ALL", C_AMBER, C_AMBER, 1, "update_all", "1", 1); fx -= 10; }
    if (!v->home && v->pages > 1) {
        char pg[40];
        snprintf(pg, sizeof pg, "%d / %d", v->page + 1, v->pages);
        fx -= 150;
        ui_text(u, fx + 40, fy + 10, 22, 1, C_INK, pg, 70, 1);
        nat_button(u, n, fx, fy + 2, 40, 40, "<", v->page > 0 ? C_LINE : 0x222326, v->page > 0 ? C_INK : C_DIM, 1, v->page > 0 ? "page_prev" : "", "1", 1);
        nat_button(u, n, fx + 110, fy + 2, 40, 40, ">", v->page + 1 < v->pages ? C_LINE : 0x222326, v->page + 1 < v->pages ? C_INK : C_DIM, 1, v->page + 1 < v->pages ? "page_next" : "", "1", 1);
    }
}
#endif
