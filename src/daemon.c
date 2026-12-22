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
static mgr_t *N_m;
static int N_H, N_Hc;

static const uint8_t *n_tile(void *ud, const char *id, int large, int *w, int *h) {
    const tcache_ent_t *t = tile_get((mgr_t *)ud, id, large);
    if (!t) return NULL;
    *w = t->w; *h = t->h;
    return t->rgb;
}
static int n_render(uint8_t *fb, int W, int H) {
    if (!P.ok || P.tab < 0 || P.tab >= P.ntabs || strcmp(P.tabname[P.tab], "DISCOVER") && strcmp(P.tabname[P.tab], "PLUGINS")) return 0;   /* PLUGINS: the name the skins of 2.x give the same tab */
    nview_fill(N_m, &N_v);
    if (!N_v.plain && !N_v.det) return 0;
    N_ui.fb = fb; N_ui.W = W; N_ui.H = H;
    N_H = H;
    N_Hc = content_h(H);
    memset(fb, 0, (size_t)W * H * 3);
    native_draw(&N_ui, &N_nat, &N_v, N_Hc);
    if (P.tabbar) draw_tabbar(fb, W, H, N_Hc);
    if (!N_v.home && N_nat.fit != N_v.rows) {   /* the engine pages by what fits under the chips: it redraws by itself when it has been told */
        char r[8];
        snprintf(r, sizeof r, "%d", N_nat.fit);
        mgr_set_param(N_m, "rows", r);
    }
    return 1;
}
static int n_tap(int x, int y) {
    if (P.tabbar && y >= N_Hc) {   /* the tab bar is the page's */
        int t = x / TAB_W;
        if (t < 0 || t >= P.ntabs || t >= 6 || t == P.tab) return 0;
        P.tab = t;
        announce_tab();
        return 1;
    }
    const nhit_t *h = nat_at(&N_nat, x, y);
    if (!h || !h->key[0]) return 0;
    if (h->momentary) { mgr_set_param(N_m, h->key, "1"); mgr_set_param(N_m, h->key, "0"); }
    else mgr_set_param(N_m, h->key, h->val);
    return 1;
}
static uint64_t n_state(void) {
    char b[24];
    return mgr_get_param(N_m, "display_rev", b, sizeof b) >= 0 ? (uint64_t)strtoull(b, NULL, 10) : 0;
}
static const page_native_t N_hook = {n_render, n_tap, n_state};
static void native_start(void *inst, const char *fonts) {
    const char *on = getenv("PM_NATIVE");
    if (!on || strcmp(on, "1")) return;
    char a[600], b[600];
    snprintf(a, sizeof a, "%s/TitilliumWeb-SemiBold.ttf", fonts);
    snprintf(b, sizeof b, "%s/TitilliumWeb-Bold.ttf", fonts);
    if (ui_font_load(&N_ui, a, b)) { fprintf(stderr, "openmpc-pm-daemon: native screen: no fonts in %s\n", fonts); return; }
    N_m = inst;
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
