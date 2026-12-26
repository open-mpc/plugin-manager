#define _GNU_SOURCE   /* must precede every include: manager.c needs dladdr/accept4 */
/* OpenMPC Plugin Manager — standalone background daemon (Gen2 / MPC OS 3.10.1 only).
 *
 * Runs the manager's worker + LAN web server (web.c, port 8790) as a long-lived
 * process, so the browser UI (http://<mpc>:8790) is available whenever the device
 * is on, not only while the Plugin Manager VST is loaded on a track.
 *
 * It reuses the plugin's own code verbatim: manager.c is self-contained (its engine
 * never renders; mpc_engine_t is defined inline, so no VST wrapper is needed), and
 * mgr_create() already starts both threads. We add only main() + signal handling.
 * web.c's bind-retry means the daemon and a loaded plugin instance never fight over
 * the port — whichever binds :8790 first serves, the other waits.
 *
 * SCOPE: aarch64 / MPC OS 3.10.1. On 3.10.1 a newly installed plugin folder is
 * picked up on the next MPC restart with no MPC.settings edit, so the daemon does
 * not need the settings-rewrite path that older firmware required. Not built or
 * supported for Gen1 / 3.9.x here.
 *
 * Build: vst/build_daemon.sh  (cross-compiles in the same aarch64 container as the .so)
 */
#include <signal.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

/* Pull in the whole plugin (web.c is #included at the foot of manager.c). Everything
 * is static; the only exported symbol, mpc_engine(), is harmless/unused in an exe. */
#include "manager.c"

/* The mode-slot page (src/page.c): drawn for the display swap shim (shim/src/dispswap.c) and the full-screen mode (src/screen.c). */
#include <glob.h>
#include <libgen.h>
#include "page.c"

static int pg_get(void *inst, const char *key, char *buf, int n) { return mgr_get_param(inst, key, buf, n); }
static void pg_set(void *inst, const char *key, const char *val) { mgr_set_param(inst, key, val); }

/* Find the Manager's installed skin, the page table (<skin>/openmpc_page.txt, made by vst/gen_page.py at build time) and
 * the fonts (PM_PAGE_SKIN, PM_PAGE_TABLE, PM_PAGE_FONTS override them), then start the page thread. Nothing happens without
 * a page table. */
static void native_start(void *inst, const char *fonts);
static void page_start(void *inst) {
    const char *off = getenv("PM_PAGE");
    if (off && !strcmp(off, "0")) return;
    char exe[512] = "", skin[512] = "", table[600] = "", fonts[512] = "";
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) exe[n] = 0;
    char *exedir = dirname(exe);
    const char *e;
    if ((e = getenv("PM_PAGE_SKIN")) && *e) snprintf(skin, sizeof skin, "%s", e);
    else {
        static const char *pats[] = {"/nvme/VST2 Plugins/OpenMPC - VST - Plugin Manager*/Plugin Skins",
                                     "/media/*/VST2 Plugins/OpenMPC - VST - Plugin Manager*/Plugin Skins",
                                     "/data/UserData/VST2 Plugins/OpenMPC - VST - Plugin Manager*/Plugin Skins"};
        for (size_t i = 0; i < sizeof pats / sizeof *pats && !skin[0]; i++) {
            glob_t g;
            if (glob(pats[i], 0, NULL, &g) == 0 && g.gl_pathc) snprintf(skin, sizeof skin, "%s", g.gl_pathv[0]);
            globfree(&g);
        }
    }
    if ((e = getenv("PM_PAGE_TABLE")) && *e) snprintf(table, sizeof table, "%s", e);
    else {
        snprintf(table, sizeof table, "%s/openmpc_page.txt", skin);
        if (access(table, R_OK)) snprintf(table, sizeof table, "%s/openmpc_page.txt", exedir);
    }
    /* the fonts: next to the daemon, else in the plugin folder's bgserver/ (the release ships them there) */
    if ((e = getenv("PM_PAGE_FONTS")) && *e) snprintf(fonts, sizeof fonts, "%s", e);
    else {
        char probe[700];
        snprintf(fonts, sizeof fonts, "%s", exedir);
        snprintf(probe, sizeof probe, "%s/TitilliumWeb-SemiBold.ttf", fonts);
        if (access(probe, R_OK) && skin[0]) snprintf(fonts, sizeof fonts, "%s/../bgserver", skin);
    }
    if (skin[0]) shots_load(skin);   /* the thumbnail ids of the skin this page draws (the app's copy in /run, or the plugin's) */
    page_engine_t eng = {inst, pg_get, pg_set};
    if (!skin[0] || access(table, R_OK) || page_load(table, skin, fonts, eng)) {
        fprintf(stderr, "openmpc-pm-daemon: no mode-slot page (skin \"%s\", table %s, fonts %s)\n", skin, table, fonts);
        return;
    }
    native_start(inst, fonts);
    pthread_t t;
    if (pthread_create(&t, NULL, page_thread, NULL) == 0) {
        pthread_detach(t);
        fprintf(stderr, "openmpc-pm-daemon: mode-slot page from %s\n", skin);
    }
}

/* ---- the native DISCOVER screen (src/native.h) on the page thread ----
 * PM_NATIVE=1 turns it on (off by default until it has been seen on a device). It draws the DISCOVER tab when the engine is in a plain
 * browsing state (no keyboard, menu, details, prompt or apply running); every other state, and every other tab, is still the skin page. */
#include "native.h"
static ui_t N_ui;
static native_t N_nat;
static nview_t N_v;
static nsheet_t N_s;
static mgr_t *N_m;
static int N_H, N_Hc;
static int N_sy, N_sx[NAT_SHELVES];        /* the scroll offsets, in pixels */
static int N_cols = 3, N_item = 0;         /* the last draw's line: how many plugins, how high */
static int N_reg, N_moved, N_x0, N_y0, N_lx, N_ly;   /* a touch: what it started on (1 list or details, 2 and 3 the shelves), whether it became a scroll */
static unsigned long long N_sig;           /* what the list or page shows: when it changes the scroll starts again at the top */
static int N_follow;                       /* the wheel moved the highlight: scroll it into view */
static int N_flt, N_fsy, N_fsel;           /* the filter sheet's page at the last draw (0: not up), and the list under it as it was left */
static struct { int on, shown, x, y, w, h, r; uint8_t *under; } N_press;   /* what the finger is on: tinted at once, before anything it does is worked out or drawn */
static int N_first = -1;                   /* the first row last asked of the engine */
static int N_inner;                        /* a plugin's or an app's page is up, opened from a list */
static struct { unsigned long long sig; int sy, sel, sx[NAT_SHELVES]; } N_back;   /* that list as it was left: BACK returns to it */

static const uint8_t *n_tile(void *ud, const char *id, int large, int *w, int *h) {
    const tcache_ent_t *t = tile_get((mgr_t *)ud, id, large);
    if (!t) return NULL;
    *w = t->w; *h = t->h;
    return t->rgb;
}
static unsigned long long n_signature(const nview_t *v) {
    unsigned long long h = 1469598103934665603ull;
    const char *parts[5] = { v->d.id, v->style, v->tag, v->query, v->dev };
    for (int i = 0; i < 5; i++) for (const char *c = parts[i]; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull;
    int ints[9] = { v->det, v->home, v->kind, v->sort, v->plain, v->manage, v->srcf, v->azf, N_nat.list_view };
    for (int i = 0; i < 9; i++) h = (h ^ (unsigned)ints[i]) * 1099511628211ull;
    h = (h ^ (unsigned)v->app.n) * 1099511628211ull;
    return h;
}
static int n_clamp(int v, int max) { return v < 0 ? 0 : v > max ? max : v; }
/* Scroll (the page, and the shelf it is on) so that the highlighted card is wholly in view: 1 if anything moved. */
static int n_follow(void) {
    if (!N_nat.sel || !N_nat.sel_h) return 0;
    int sy = N_sy, vh = N_nat.vp_y1 - N_nat.vp_y0, moved = 0;
    if (N_nat.sel <= (N_v.home ? 6 : N_nat.cols)) sy = 0;   /* the first line: with what is above it */
    else if (N_nat.sel_top < sy) sy = N_nat.sel_top - 6;
    else if (N_nat.sel_top + N_nat.sel_h + 6 > sy + vh) sy = N_nat.sel_top + N_nat.sel_h + 6 - vh;
    sy = n_clamp(sy, N_nat.max_y);
    if (sy != N_sy) { N_sy = sy; moved = 1; }
    int k = N_nat.sel_shelf;
    if (k >= 0) {
        int sx = N_sx[k];
        if (N_nat.sel_left < sx) sx = N_nat.sel_left;
        else if (N_nat.sel_left + N_nat.sel_w > sx + NAT_SHELFW) sx = N_nat.sel_left + N_nat.sel_w - NAT_SHELFW;
        sx = n_clamp(sx, N_nat.max_sx[k]);
        if (sx != N_sx[k]) { N_sx[k] = sx; moved = 1; }
    }
    return moved;
}
static void n_ask(int first) {   /* the rows from here on */
    char fr[16];
    if (first == N_first) return;
    snprintf(fr, sizeof fr, "%d", N_first = first);
    mgr_set_param(N_m, "nfirst", fr);
    nview_fill(N_m, &N_v);
}
static int n_render(uint8_t *fb, int W, int H) {
    N_press.shown = 0;   /* drawn over */
    if (!P.ok || P.tab < 0 || P.tab >= P.ntabs) return 0;
    nview_fill(N_m, &N_v);
    if (N_v.modal) {   /* the keyboard, a question or the download: over any tab */
        N_ui.fb = fb; N_ui.W = W; N_ui.H = H;
        N_H = H;
        N_Hc = content_h(H);
        if (N_v.modal == MODAL_FILTER && N_flt != N_v.flt) {   /* it opens, or shows another section: from its top */
            if (!N_flt) { N_fsy = N_sy; N_fsel = N_nat.sel; }
            N_nat.sel = 0;
            N_flt = N_v.flt; N_sy = 0;
        }
        for (int pass = 0; pass < 3; pass++) {
            N_nat.sy = N_sy;
            native_draw_modal(&N_ui, &N_nat, &N_v, N_Hc);
            if (N_v.modal != MODAL_FILTER) break;
            N_sy = n_clamp(N_sy, N_nat.max_y);
            if (!N_follow || !n_follow()) break;
        }
        N_follow = 0;
        if (P.tabbar) draw_tabbar(fb, W, H, N_Hc);
        return 1;
    }
    if (N_flt) { N_flt = 0; N_sy = N_fsy; N_nat.sel = N_fsel; N_nat.max_y = 0; }   /* the sheet closed: the list where it was (another list starts at its top, below) */
    static const char *const sheets[] = { "SETTINGS", "LOCATIONS", "PATCHES", "ABOUT" };   /* SHEET_SETTINGS... in order */
    for (int i = 0; i < 4; i++) {
        if (strcmp(P.tabname[P.tab], sheets[i])) continue;
        if (!N_v.clear) return 0;   /* a question or the keyboard: the skin page draws it */
        nsheet_fill(N_m, &N_s, i + 1);
        N_ui.fb = fb; N_ui.W = W; N_ui.H = H;
        N_H = H;
        N_Hc = content_h(H);
        N_sig = 0; N_sy = 0;
        native_draw_sheet(&N_ui, &N_nat, &N_v, &N_s, N_Hc);
        if (P.tabbar) draw_tabbar(fb, W, H, N_Hc);
        return 1;
    }
    if ((strcmp(P.tabname[P.tab], "DISCOVER") && strcmp(P.tabname[P.tab], "MANAGE") && strcmp(P.tabname[P.tab], "PLUGINS"))) return 0;   /* PLUGINS: the name the skins of 2.x give the same tab */
    int first = N_item > 0 && N_sy > N_nat.hdr_h ? (N_sy - N_nat.hdr_h) / N_item * N_cols : 0;
    n_ask(first);   /* the engine sends the plugins from here */
    if (!N_v.plain && !N_v.det) {   /* between two states: never the old skin page */
        N_v.modal = MODAL_LOADING;
        N_ui.fb = fb; N_ui.W = W; N_ui.H = H;
        N_H = H;
        N_Hc = content_h(H);
        native_draw_modal(&N_ui, &N_nat, &N_v, N_Hc);
        if (P.tabbar) draw_tabbar(fb, W, H, N_Hc);
        return 1;
    }
    unsigned long long sig = n_signature(&N_v);
    if (sig != N_sig) {   /* another list or page: back to the top, or to where the list was left */
        int inner = N_v.det || N_v.app.n;
        if (inner && !N_inner) { N_back.sig = N_sig; N_back.sy = N_sy; N_back.sel = N_nat.sel; memcpy(N_back.sx, N_sx, sizeof N_sx); }
        int back = N_inner && !inner && sig == N_back.sig;
        N_inner = inner;
        N_sig = sig; N_sy = back ? N_back.sy : 0; N_nat.sel = back ? N_back.sel : 0; N_follow = 0;
        if (back) memcpy(N_sx, N_back.sx, sizeof N_sx); else memset(N_sx, 0, sizeof N_sx);
        N_nat.max_y = 0;   /* the page left does not limit this one: BACK from a long details page used to land higher up the list */
        n_ask(first = 0);
    }
    N_ui.fb = fb; N_ui.W = W; N_ui.H = H;
    N_H = H;
    N_Hc = content_h(H);
    for (int pass = 0; pass < 4; pass++) {
        N_nat.sy = N_sy = n_clamp(N_sy, N_nat.max_y > 0 || pass ? N_nat.max_y : N_sy); memcpy(N_nat.sx, N_sx, sizeof N_sx);
        native_draw(&N_ui, &N_nat, &N_v, N_Hc);
        N_sy = n_clamp(N_sy, N_nat.max_y); for (int k = 0; k < NAT_SHELVES; k++) N_sx[k] = n_clamp(N_sx[k], N_nat.max_sx[k]);
        int again = N_follow && n_follow();   /* scrolled to the highlighted card: draw it there */
        if (N_v.det || N_v.home) { N_item = NAT_RH; N_cols = 1; if (!again) break; continue; }
        N_item = N_nat.item_h; N_cols = N_nat.cols;
        int need = N_item > 0 && N_sy > N_nat.hdr_h ? (N_sy - N_nat.hdr_h) / N_item * N_cols : 0;
        if (need == first && !again) break;   /* the filters took another height than the last draw's: ask for the right plugins and draw again */
        if (need == first) continue;
        n_ask(first = need);
    }
    N_follow = 0;
    if (P.tabbar) draw_tabbar(fb, W, H, N_Hc);
    return 1;
}
/* a finger down or dragging (ev 0, 1), or the data wheel turned (ev 2, y the clicks, clockwise positive: a row each): a drag that starts in the list (or the details) scrolls it up and down, one that starts on a shelf of tiles swipes that shelf sideways */
static int n_touch(int ev, int x, int y) {
    static int shelf = -1;   /* the shelf the finger went down on */
    if (ev == 3) {   /* the wheel pressed: open the highlighted card */
        if (!N_nat.sel || N_nat.sel > N_nat.nsel || !N_nat.sel_key[0]) return 0;
        mgr_set_param(N_m, N_nat.sel_key, "1");
        return 1;
    }
    if (ev == 2 && N_nat.nsel > 0) {   /* from card to card; the first click highlights the first one in view */
        int was = N_nat.sel;
        N_nat.sel = !N_nat.sel ? (N_nat.sel_first ? N_nat.sel_first : 1) : n_clamp(N_nat.sel - 1 + y, N_nat.nsel - 1) + 1;
        N_follow = 1;
        return N_nat.sel != was;
    }
    if (ev == 2) {
        int was = N_sy;
        N_sy = n_clamp(N_sy + y * (N_item > 0 ? N_item : NAT_RH), N_nat.max_y);   /* a click: a line */
        return N_sy != was;
    }
    if (ev == 0) {
        const nhit_t *h = nat_at(&N_nat, x, y);
        int slot = P.tabbar && y >= N_Hc ? x / TAB_W : -1;
        N_press.on = slot >= 0 ? tab_of_slot(slot) >= 0 : h && h->key[0];
        if (slot >= 0) { N_press.x = slot * TAB_W + 6; N_press.y = N_Hc + 1; N_press.w = TAB_W - 12; N_press.h = TABBAR_H - 7; N_press.r = 6; }
        else if (h) { N_press.x = h->x; N_press.y = h->y; N_press.w = h->w; N_press.h = h->h; N_press.r = h->r; }
        int had = N_nat.sel != 0;
        N_nat.sel = 0;   /* a finger: the highlight goes */
        N_x0 = N_lx = x; N_y0 = N_ly = y; N_moved = 0; N_reg = 0; shelf = -1;
        if (N_nat.vp_y1 > 0 && y >= N_nat.vp_y0 && y < N_nat.vp_y1) N_reg = 1;
        for (int k = 0; k < NAT_SHELVES; k++) if (N_nat.shelf_y1[k] > 0 && y >= N_nat.shelf_y0[k] && y < N_nat.shelf_y1[k]) shelf = k;
        return had;
    }
    if (!N_reg && shelf < 0) return 0;
    if (!N_moved) {
        int ax = abs(x - N_x0), ay = abs(y - N_y0);
        if (ax < 16 && ay < 16) return 0;   /* below that it is still a tap */
        N_reg = shelf >= 0 && ax > ay ? 2 : N_reg ? 1 : 0;   /* sideways on a shelf swipes it; else the page scrolls */
        if (!N_reg) return 0;
        N_moved = 1; N_lx = N_x0; N_ly = N_y0;
        N_press.on = 0;   /* it scrolls: no press */
    }
    int dx = x - N_lx, dy = y - N_ly;
    N_lx = x; N_ly = y;
    if (N_reg == 1) N_sy = n_clamp(N_sy - dy, N_nat.max_y);
    else N_sx[shelf] = n_clamp(N_sx[shelf] - dx, N_nat.max_sx[shelf]);
    return 1;
}
static int n_tap(int x, int y) {
    N_press.on = 0;
    if (N_moved) { N_moved = 0; N_reg = 0; return 1; }   /* the finger scrolled: that was no tap, on the tab bar either */
    if (P.tabbar && y >= N_Hc) {   /* the tab bar is the page's */
        int t = tab_of_slot(x / TAB_W);
        if (t < 0 || t == P.tab) return 0;
        if (N_flt) { mgr_set_param(N_m, "flt_cancel", "1"); mgr_set_param(N_m, "flt_cancel", "0"); }   /* leaving the filter sheet without its button */
        P.tab = t;
        announce_tab();
        return 1;
    }
    const nhit_t *h = nat_at(&N_nat, x, y);
    if (!h || !h->key[0]) return 0;
    if (!strncmp(h->key, "scroll_", 7)) {   /* the buttons at the right edge: a page is the view less one row, so one row carries over */
        int row = N_item > 0 ? N_item : NAT_RH, page = N_nat.vp_y1 - N_nat.vp_y0 - row;
        if (!strcmp(h->key, "scroll_top")) N_sy = 0;
        else if (!strcmp(h->key, "scroll_end")) N_sy = N_nat.max_y;
        else N_sy = n_clamp(N_sy + (!strcmp(h->key, "scroll_up") ? -row : !strcmp(h->key, "scroll_down") ? row : !strcmp(h->key, "scroll_pgup") ? -page : page), N_nat.max_y);
        return 1;
    }
    if (!strcmp(h->key, "nav_about") || !strcmp(h->key, "nav_settings")) {   /* ABOUT and back: the page's own */
        int t = tab_named(!strcmp(h->key, "nav_about") ? "ABOUT" : "SETTINGS");
        if (t < 0) return 0;
        P.tab = t;
        return 1;
    }
    if (!strncmp(h->key, "view_", 5)) { N_nat.list_view = h->key[5] == 'l'; return 1; }   /* the screen's own: grid or list */
    mgr_set_param(N_m, h->key, h->momentary ? "1" : h->val);   /* no release after it: nothing listens for one, and each call works the list out again */
    return 1;
}
static uint64_t n_state(void) {
    static uint64_t text;
    static long long at;
    char b[200];
    uint64_t rev = mgr_get_param(N_m, "display_rev", b, sizeof b) >= 0 ? (uint64_t)strtoull(b, NULL, 10) : 0;
    if (mono_ms() - at >= 500) {   /* the few texts that change by themselves (how old the catalog is, the web page's address) */
        static const char *const k[] = { "status", "status_kind", "apply_state", "progress" };
        at = mono_ms();
        text = 1469598103934665603ull;
        for (int i = 0; i < 4; i++) if (mgr_get_param(N_m, k[i], b, sizeof b) >= 0) for (const char *c = b; *c; c++) text = (text ^ (unsigned char)*c) * 1099511628211ull;
    }
    return rev * 1099511628211ull ^ text;
}
/* The finger is on a button or a card: it is tinted on the frame that is up, and the frame shown again. So a touch that arrived is seen at once, whatever
 * the engine or the drawing still has to do; one that hit nothing shows nothing. Lifted without a result, or scrolling: as it was. */
static int n_press(uint8_t *fb, int W, int H) {
    if (N_press.on == N_press.shown) return 0;
    if (N_press.on) {
        if (N_press.x < 0) { N_press.w += N_press.x; N_press.x = 0; }
        if (N_press.y < 0) { N_press.h += N_press.y; N_press.y = 0; }
        if (N_press.x + N_press.w > W) N_press.w = W - N_press.x;
        if (N_press.y + N_press.h > H) N_press.h = H - N_press.y;
        if (N_press.w < 4 || N_press.h < 4 || (!N_press.under && !(N_press.under = malloc((size_t)1280 * 800 * 3)))) { N_press.on = 0; return 0; }
    }
    int w = N_press.w, h = N_press.h, r = N_press.r * 2 > h ? h / 2 : N_press.r;
    if (r > UI_CORNER_R) r = UI_CORNER_R;
    const uint8_t *top = fb + ((size_t)(N_press.y + 3) * W + N_press.x + w / 2) * 3, *a = ui_corner(r, 0);
    int ink = top[0] * 3 + top[1] * 6 + top[2] > 1280 ? 0 : 255;   /* darker on a light one, lighter on a dark one */
    for (int j = 0; j < h; j++) {
        uint8_t *d = fb + ((size_t)(N_press.y + j) * W + N_press.x) * 3, *u = N_press.under + (size_t)j * w * 3;
        if (!N_press.on) { memcpy(d, u, (size_t)w * 3); continue; }
        memcpy(u, d, (size_t)w * 3);
        int cj = j < r ? j : j >= h - r ? h - 1 - j : -1;
        for (int i = 0; i < w; i++, d += 3) {
            int ci = i < r ? i : i >= w - r ? w - 1 - i : -1, t = cj >= 0 && ci >= 0 ? 56 * a[cj * r + ci] / 255 : 56;
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)(d[k] + (ink - d[k]) * t / 256);
        }
    }
    N_press.shown = N_press.on;
    return 1;
}
static const page_native_t N_hook = {n_render, n_tap, n_state, n_touch, n_press};
static void native_start(void *inst, const char *fonts) {
    const char *on = getenv("PM_NATIVE");
    if (!on || strcmp(on, "1")) return;
    char a[600], b[600];
    snprintf(a, sizeof a, "%s/TitilliumWeb-SemiBold.ttf", fonts);
    snprintf(b, sizeof b, "%s/TitilliumWeb-Bold.ttf", fonts);
    if (ui_font_load(&N_ui, a, b)) { fprintf(stderr, "openmpc-pm-daemon: native screen: no fonts in %s\n", fonts); return; }
    N_m = inst;
    tap_window = 60;   /* a bounce of the finger; the 250 ms are for MPC, which sends a tap twice, and lost the second letter of "ll" */
    N_nat.tile = n_tile;
    N_nat.tile_ud = inst;
    tiles_start(N_m);
    page_native = &N_hook;
    fprintf(stderr, "openmpc-pm-daemon: native DISCOVER screen on\n");
}

static void *g_inst;

static void on_signal(int sig) {
    (void)sig;
    void *inst = g_inst;   /* mgr_destroy sets quit, joins both threads, frees. Once. */
    g_inst = NULL;
    if (inst) mgr_destroy(inst);
    _exit(0);
}

int main(void) {
    /* The daemon IS the server: always serve, regardless of the saved "web" setting
     * or PM_NO_WEB (that env is for the VST/tests). */
    unsetenv("PM_NO_WEB");
    setenv("PM_APP_SERVER", "1", 1);   /* this is the app: its web page switch, the community counts, no thumbnail pack */

    signal(SIGTERM, on_signal);
    signal(SIGINT,  on_signal);
    signal(SIGPIPE, SIG_IGN);

    g_inst = mgr_create(NULL);   /* starts worker + web_thread */
    if (!g_inst) { fprintf(stderr, "openmpc-pm-daemon: mgr_create failed\n"); return 1; }
    page_start(g_inst);

    /* The threads do all the work; stay alive until signalled, or until this binary is gone: the Plugin Manager app's uninstaller
     * (or an update) removes or replaces the file while the daemon runs from it, and nothing else would stop it. */
    for (;;) {
        sleep(15);
        char exe[512];
        ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        if (n > 0) {
            exe[n] = 0;
            if (strstr(exe, " (deleted)")) { fprintf(stderr, "openmpc-pm-daemon: %s is gone: exiting\n", exe); on_signal(SIGTERM); }
        }
    }
}
