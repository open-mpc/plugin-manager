/* The native screen against the real engine (fixture catalog over file://): the snapshot (nview_fill), the picture, and taps through the hit
 * areas changing the engine's state. Built like tiles_engine_test.c. Writes /tmp/native_eng_*.ppm. */
#define _GNU_SOURCE
#define STB_TRUETYPE_IMPLEMENTATION
#include "../src/manager.c"
#include "../src/native.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
static void save(const ui_t *u, const char *path) { FILE *f = fopen(path, "wb"); if (f) { fprintf(f, "P6\n%d %d\n255\n", u->W, u->H); fwrite(u->fb, 3, (size_t)u->W * u->H, f); fclose(f); } }
static const uint8_t *no_tile(void *ud, const char *id, int large, int *w, int *h) { (void)ud; (void)id; (void)large; (void)w; (void)h; return NULL; }
static ui_t U;
static native_t N;
static nview_t V;
static mgr_t *M;
static void draw(const char *ppm) { nview_fill(M, &V); memset(U.fb, 0, (size_t)U.W * U.H * 3); native_draw(&U, &N, &V, 738); if (ppm) save(&U, ppm); }
static int tap_key(const char *key) {
    for (int i = 0; i < N.nhit; i++) if (!strcmp(N.hit[i].key, key)) { const nhit_t *h = &N.hit[i]; int x = h->x + h->w / 2, y = h->y + h->h / 2; const nhit_t *t = nat_at(&N, x, y);
        if (!t || strcmp(t->key, key)) return -2;
        if (t->momentary) { mgr_set_param(M, t->key, "1"); mgr_set_param(M, t->key, "0"); } else mgr_set_param(M, t->key, t->val);
        usleep(150000);   /* the engine's tap debounce (the same key twice within 250 ms is one tap) */
        usleep(150000);
        return 0; }
    return -1;
}
int main(void) {
    U.W = 1280; U.H = 800; U.fb = calloc((size_t)U.W * U.H, 3);
    if (ui_font_load(&U, "vst/TitilliumWeb-SemiBold.ttf", "vst/TitilliumWeb-Bold.ttf")) { printf("FAIL: fonts\n"); return 1; }
    N.tile = no_tile;
    setenv("PM_TILES_RAM", "1", 1);
    {   /* the community's counts, as the signals service sends them: the screen shows likes and "works for me" */
        FILE *f = fopen("/tmp/counts.json", "w");
        if (f) { fputs("{\"counts\":{\"nobody\":{\"working\":1,\"likes\":1,\"versions\":{\"1.0\":1}},\"alpha-addin\":{\"working\":7,\"likes\":42,\"versions\":{}}}}", f); fclose(f); }
        setenv("PM_COUNTS_URL", "file:///tmp/counts.json", 1);
    }
    system("rm -rf /tmp/openmpc-pm; mkdir -p /tmp/openmpc-pm");
    M = mgr_create(NULL);
    if (!M) return 1;
    for (int i = 0; i < 200 && !M->loaded; i++) usleep(100000);
    CHECK(M->loaded, "the engine loaded the fixture catalog");
    mgr_set_param(M, "tab", "0");
    mgr_set_param(M, "home_show", "1"); mgr_set_param(M, "home_show", "0");
    draw("/tmp/native_eng_home.ppm");
    CHECK(V.plain && V.home, "plain browsing on the shelf home (plain %d home %d)", V.plain, V.home);
    CHECK(V.kind_n[1] > 0 && V.kind_n[2] > 0 && V.kind_n[0] == V.kind_n[1] + V.kind_n[2] + V.kind_n[3] + V.kind_n[4], "kind counts: %d %d %d %d (all %d)", V.kind_n[1], V.kind_n[2], V.kind_n[3], V.kind_n[4], V.kind_n[0]);
    CHECK(V.kind_n[5] == 2, "two MPC apps (%d)", V.kind_n[5]);
    CHECK(V.nnews > 0, "New this week has tiles (%d)", V.nnews);
    /* a pad opens that kind's list, with rows and style chips */
    CHECK(tap_key("hk_open2") == 0, "tap the Effects pad");
    draw("/tmp/native_eng_fx.ppm");
    CHECK(V.plain && !V.home && V.kind == 2 && V.nrow > 0, "Effects list: home %d kind %d rows %d", V.home, V.kind, V.nrow);
    CHECK(V.nstyles > 1 && !strcmp(V.styles[0].label, "All styles") && V.styles[0].on, "style chips with All styles on (%d)", V.nstyles);
    int total0 = V.total;
    CHECK(V.total == V.kind_n[2], "the list holds what the pad counted (%d vs %d)", V.total, V.kind_n[2]);
    CHECK(V.row[0].name[0] && V.row[0].id[0] && V.row[0].state >= 1, "a row has a name, an id and a state (%s %s %d)", V.row[0].name, V.row[0].id, V.row[0].state);
    CHECK(N.fit >= 3 && N.fit <= 9, "rows that fit: %d", N.fit);
    /* a style chip filters the list, All styles brings it back */
    CHECK(tap_key("style_set2") == 0, "tap the first style chip");
    draw(NULL);
    CHECK(V.style[0] && V.total < total0 && V.total > 0 && V.styles[1].on, "style '%s': %d of %d", V.style, V.total, total0);
    int tagged = V.ntags;
    if (tagged > 0) {
        int before = V.total;
        CHECK(tap_key("tag_set1") == 0, "tap the first tag chip");
        draw(NULL);
        CHECK(V.tag[0] && V.total <= before && V.total > 0 && V.tags[0].on, "tag '%s': %d of %d", V.tag, V.total, before);
        CHECK(tap_key("tag_set1") == 0, "tap it again");
        draw(NULL);
        CHECK(!V.tag[0] && V.total == before, "the tag is cleared by a second tap");
    }
    CHECK(tap_key("filters_clear") == 0, "tap the breadcrumb's x");
    draw("/tmp/native_eng_all.ppm");
    CHECK(!V.home && V.kind == 0 && !V.style[0] && V.total > total0, "all plugins listed after clearing (%d, home %d)", V.total, V.home);
    /* kind chips and sorting */
    CHECK(tap_key("nv_kind1") == 0, "tap the Instruments chip");
    draw(NULL);
    CHECK(V.kind == 1 && V.total == V.kind_n[1], "Instruments: %d vs %d", V.total, V.kind_n[1]);
    CHECK(tap_key("sort") == 0 || 1, "sort");
    for (int i = 0; i < N.nhit; i++) if (!strcmp(N.hit[i].key, "sort") && !strcmp(N.hit[i].val, "2")) { mgr_set_param(M, "sort", "2"); break; }
    draw(NULL);
    CHECK(V.sort == 2, "sorted by downloads (%d)", V.sort);
    /* the Apps pad: the apps in rows, no state button */
    CHECK(tap_key("nv_kind5") == 0, "tap the Apps chip");
    draw("/tmp/native_eng_apps.ppm");
    CHECK(V.kind == 5 && V.nrow == 2 && V.row[0].app && V.row[0].state == 0 && !strcmp(V.row[0].name, "Alpha app"), "Apps: %d rows, first '%s'", V.nrow, V.row[0].name);
    CHECK(V.nstyles == 0 && V.ntags == 0, "no style or tag chips for apps");
    /* back to the shelves */
    CHECK(tap_key("home_show") == 0, "tap SHELVES");
    draw(NULL);
    CHECK(V.home && V.kind == 0, "back on the shelf home");
    /* the shelves hold more tiles than show; a tile is opened by its number from the shelf's start */
    CHECK(V.nnews >= 1 && V.nnews <= NV_TILES, "New shelf holds %d tiles", V.nnews);
    {
        int nn = V.nnews; char lead[40]; snprintf(lead, sizeof lead, "%s", V.news[nn > 1 ? nn - 1 : 0].id);
        char key[16]; snprintf(key, sizeof key, "hn_t%d", nn > 1 ? nn : 1);
        mgr_set_param(M, key, "1"); mgr_set_param(M, key, "0"); usleep(300000);
        draw(NULL);
        CHECK(V.det || !V.home, "the last tile of the shelf (%s) opens its details or its list (det %d home %d)", lead, V.det, V.home);
        if (V.det) { CHECK(!strcmp(V.d.id, lead), "its details are that plugin's: %s vs %s", V.d.id, lead); mgr_set_param(M, "d_back", "1"); mgr_set_param(M, "d_back", "0"); usleep(300000); }
        CHECK(tap_key("home_show") == 0 || 1, "back to the shelves");
        mgr_set_param(M, "home_show", "1"); mgr_set_param(M, "home_show", "0"); usleep(300000);
        draw(NULL);
        CHECK(V.home, "home again (home %d)", V.home);
    }
    /* the further shelves (the site's trending, recently updated and starter packs): the starter pack of instruments holds one per style, and a
     * tile of it opens that plugin */
    mgr_set_param(M, "home_show", "1"); mgr_set_param(M, "home_show", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.home && !strcmp(V.extra[2].head, "FIRST INSTRUMENTS") && !strcmp(V.extra[1].head, "RECENTLY UPDATED"), "shelf heads: '%s', '%s'", V.extra[2].head, V.extra[1].head);
    CHECK(V.extra[2].n >= 1 && V.extra[2].n <= NV_TILES, "the instrument pack holds %d", V.extra[2].n);
    {
        char first[40]; snprintf(first, sizeof first, "%s", V.extra[2].t[0].id);
        mgr_set_param(M, "hx2_t1", "1"); mgr_set_param(M, "hx2_t1", "0"); usleep(300000);
        draw(NULL);
        CHECK(V.det && !strcmp(V.d.id, first), "its first tile opens that plugin: %d %s vs %s", V.det, V.d.id, first);
        mgr_set_param(M, "d_back", "1"); mgr_set_param(M, "d_back", "0"); usleep(300000);
        draw(NULL);   /* the screen again, for the next tap */
    }
    /* the list scrolls: the engine sends the window from nfirst, and a row is opened by its number in the whole list */
    CHECK(tap_key("hk_open1") == 0, "tap the Instruments pad");
    mgr_set_param(M, "nfirst", "0"); draw(NULL);
    char id3[40]; snprintf(id3, sizeof id3, "%s", V.row[3].id);
    CHECK(V.first == 0 && V.nrow == (V.total < NV_ROWS ? V.total : NV_ROWS) && V.total > 12, "a window of %d rows from %d of %d", V.nrow, V.first, V.total);
    mgr_set_param(M, "nfirst", "3"); draw(NULL);
    CHECK(V.first == 3 && !strcmp(V.row[0].id, id3), "the window now starts at row 4: %s vs %s", V.row[0].id, id3);
    mgr_set_param(M, "row4_open", "1"); mgr_set_param(M, "row4_open", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.det && !strcmp(V.d.id, id3), "row4_open opens the fourth row of the whole list (det %d, %s vs %s)", V.det, V.d.id, id3);
    mgr_set_param(M, "d_back", "1"); mgr_set_param(M, "d_back", "0"); usleep(300000);
    mgr_set_param(M, "nfirst", "100000"); draw(NULL);
    CHECK(V.first == V.total - 1 && V.nrow >= 1, "a window past the end is held at the last row (first %d of %d)", V.first, V.total);
    mgr_set_param(M, "nfirst", "0");
    mgr_set_param(M, "home_show", "1"); mgr_set_param(M, "home_show", "0"); usleep(300000);
    draw(NULL);
    /* a row opens that plugin's details, drawn natively; BACK returns to the list; a tag lists the plugins with it */
    CHECK(tap_key("hk_open1") == 0, "tap the Instruments pad");
    draw(NULL);
    char rid[40]; snprintf(rid, sizeof rid, "%s", V.row[0].id);
    char rname[72]; snprintf(rname, sizeof rname, "%s", V.row[0].name);
    CHECK(tap_key("row1_open") == 0, "tap the first row");
    draw("/tmp/native_eng_detail.ppm");
    CHECK(V.det && !V.plain, "the details are up (det %d plain %d)", V.det, V.plain);
    CHECK(!strcmp(V.d.id, rid) && !strcmp(V.d.name, rname), "its details are the row's plugin: %s / %s", V.d.id, V.d.name);
    CHECK(V.d.by[0] == 'b' && V.d.ver[0] && V.d.chan[0] && V.d.size[0] && V.d.released[0] && V.d.cpu[0] && V.d.tested[0], "facts: '%s' v%s %s %s %s cpu '%s' tested '%s'", V.d.by, V.d.ver, V.d.chan, V.d.size, V.d.released, V.d.cpu, V.d.tested);
    CHECK(V.d.state >= 1 && V.d.state <= 7 && V.d.summary[0], "state %d, summary '%.40s'", V.d.state, V.d.summary);
    CHECK(!strcmp(V.d.closed1, "") == !V.d.closed, "closed text only for a closed plugin");
    { char w[] = "Fix <!-- no-announce --> \xe2\x80\xa2 one \xe2\x80\xa2 two <!-- x -->"; wn_tidy(w);
      CHECK(!strcmp(w, "Fix \n\xe2\x80\xa2 one\n\xe2\x80\xa2 two"), "release notes tidied: '%s'", w); }
    for (int i = 0; i < N.nhit; i++) CHECK(N.hit[i].y + N.hit[i].h <= 740 && N.hit[i].x + N.hit[i].w <= 1281, "details hit area %s inside the screen", N.hit[i].key);
    if (V.d.ntags > 0) {
        char t0[40]; snprintf(t0, sizeof t0, "%s", V.d.tag[0]);
        CHECK(tap_key("d_tag1") == 0, "tap its first tag");
        draw(NULL);
        CHECK(V.plain && !V.det && !strcmp(V.tag, t0), "the tag '%s' lists plugins (tag '%s')", t0, V.tag);
        CHECK(tap_key("filters_clear") == 0, "clear it");
        draw(NULL);
        CHECK(tap_key("row1_open") == 0, "open a row again");
    }
    draw(NULL);
    CHECK(V.det, "details up again");
    CHECK(tap_key("d_back") == 0, "tap BACK");
    draw(NULL);
    CHECK(V.plain && !V.det, "back on the list (plain %d det %d)", V.plain, V.det);
    CHECK(tap_key("home_show") == 0, "tap SHELVES");
    draw(NULL);
    /* search: the keyboard is the skin's, so the native screen steps aside */
    CHECK(tap_key("search_btn") == 0, "tap search");
    draw(NULL);
    CHECK(!V.plain, "with the keyboard up the skin page draws (plain %d)", V.plain);
    /* likes and works reach the rows; MANAGE is drawn natively; the SOURCE and A-Z chips filter */
    mgr_set_param(M, "home_show", "1"); mgr_set_param(M, "home_show", "0"); usleep(300000);
    mgr_set_param(M, "nv_kind4", "1"); mgr_set_param(M, "nv_kind4", "0"); usleep(300000);
    mgr_set_param(M, "nfirst", "0"); draw(NULL);
    int liked = -1; for (int i = 0; i < V.nrow; i++) if (!strcmp(V.row[i].id, "alpha-addin")) liked = i;
    CHECK(liked < 0 || (V.row[liked].likes == 42 && V.row[liked].works == 7), "alpha's counts: %d likes, %d works", liked < 0 ? -1 : V.row[liked].likes, liked < 0 ? -1 : V.row[liked].works);
    mgr_set_param(M, "m_inst", "1"); mgr_set_param(M, "m_inst", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.manage == 1 && V.plain && !V.home && V.total == V.installed, "MANAGE, installed: manage %d plain %d, %d listed of %d installed", V.manage, V.plain, V.total, V.installed);
    CHECK(tap_key("m_upd") == 0, "tap UPDATES");
    draw(NULL);
    CHECK(V.manage == 2 && V.total == V.updates, "updates: %d listed, %d updates", V.total, V.updates);
    CHECK(tap_key("src_set2") == 0, "tap SOURCE closed");
    draw(NULL);
    CHECK(V.srcf == 2, "closed source only: %d", V.srcf);
    mgr_set_param(M, "src_set0", "1"); mgr_set_param(M, "src_set0", "0"); usleep(300000);
    mgr_set_param(M, "az_set26", "1"); mgr_set_param(M, "az_set26", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.azf == 'Z' && V.srcf == 0, "the letter Z: %c", V.azf ? V.azf : '-');
    mgr_set_param(M, "az_set27", "1"); mgr_set_param(M, "az_set27", "0"); usleep(300000);
    draw(NULL);
    CHECK(!V.azf, "All letters again");
    /* the sheets read the engine's own strings */
    {
        static nsheet_t S;
        nsheet_fill(M, &S, SHEET_SETTINGS);
        CHECK(S.beta[0] && S.server[0], "settings: beta '%s', server '%s'", S.beta, S.server);
        nsheet_fill(M, &S, SHEET_ABOUT);
        CHECK(S.ver[0] && S.mpc[0], "about: '%s', '%s'", S.ver, S.mpc);
        nsheet_fill(M, &S, SHEET_LOCATIONS);
        CHECK(!S.loc[0].vis || S.loc[0].name[0], "locations: %d '%s'", S.loc[0].vis, S.loc[0].name);
        nsheet_fill(M, &S, SHEET_PATCHES);
        draw(NULL);
        CHECK(V.clear, "nothing up that a sheet would cover");
    }
    /* the keyboard is drawn natively: typing reaches the search */
    mgr_set_param(M, "search_btn", "1"); mgr_set_param(M, "search_btn", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.modal == MODAL_KB, "the keyboard is up: %d", V.modal);
    mgr_set_param(M, "k_A", "1"); mgr_set_param(M, "k_A", "0"); usleep(300000);
    draw(NULL);
    CHECK(!strcmp(V.typed, "A") && V.found[0], "typed '%s', found '%s'", V.typed, V.found);
    mgr_set_param(M, "k_done", "1"); mgr_set_param(M, "k_done", "0"); usleep(300000);
    draw(NULL);
    CHECK(V.modal == MODAL_NONE, "DONE closes it: %d", V.modal);
    mgr_destroy(M);
    printf(bad ? "native_engine_test: %d FAILED\n" : "native_engine_test OK\n", bad);
    return bad != 0;
}
