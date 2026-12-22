/* Host test of src/native.h: DISCOVER's shelf home and list drawn from a hand-made snapshot, tapped through the hit areas. Writes
 * /tmp/native_home.ppm and /tmp/native_list.ppm. Run from the project folder. */
#define STB_TRUETYPE_IMPLEMENTATION
#include "../src/native.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const uint8_t *tile_of(void *ud, const char *id, int large, int *w, int *h) {
    (void)ud; (void)large;
    static uint8_t px[8 * 4 * 3];
    if (strcmp(id, "has-tile")) return NULL;
    for (int i = 0; i < 32; i++) { px[3 * i] = 40; px[3 * i + 1] = 200; px[3 * i + 2] = 90; }
    *w = 8; *h = 4;
    return px;
}
static void save(const ui_t *u, const char *path) { FILE *f = fopen(path, "wb"); if (f) { fprintf(f, "P6\n%d %d\n255\n", u->W, u->H); fwrite(u->fb, 3, (size_t)u->W * u->H, f); fclose(f); } }
static int px(const ui_t *u, int x, int y) { const uint8_t *d = u->fb + ((size_t)y * u->W + x) * 3; return d[0] << 16 | d[1] << 8 | d[2]; }
static int has(const native_t *n, const char *key, const char *val) { for (int i = 0; i < n->nhit; i++) if (!strcmp(n->hit[i].key, key) && (!val || !strcmp(n->hit[i].val, val))) return 1; return 0; }
int main(void) {
    ui_t u = { .W = 1280, .H = 800 };
    u.fb = calloc((size_t)u.W * u.H, 3);
    if (ui_font_load(&u, "vst/TitilliumWeb-SemiBold.ttf", "vst/TitilliumWeb-Bold.ttf")) { printf("FAIL: fonts\n"); return 1; }
    static native_t n;
    n.tile = tile_of;
    static nview_t v;
    /* the shelf home */
    v.plain = 1; v.home = 1;
    v.kind_n[1] = 149; v.kind_n[2] = 264; v.kind_n[3] = 9; v.kind_n[4] = 5; v.kind_n[5] = 2; v.kind_n[0] = 430;
    strcpy(v.news_head, "NEW THIS WEEK  \xc2\xb7  12 plugins");
    v.nnews = 3; v.npicks = 2;
    for (int i = 0; i < 3; i++) { snprintf(v.news[i].id, 40, i ? "x%d" : "has-tile", i); snprintf(v.news[i].title, 72, "Fresh plugin %d", i); strcpy(v.news[i].sub, "by Somebody  \xc2\xb7  today"); strcpy(v.news[i].badge, i == 1 ? "NEW" : ""); }
    for (int i = 0; i < 2; i++) { snprintf(v.picks[i].id, 40, "p%d", i); snprintf(v.picks[i].title, 72, "A featured pick %d", i); strcpy(v.picks[i].sub, "by Another"); }
    strcpy(v.status, "Ready  \xc2\xb7  catalog from 5 minutes ago");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_home.ppm");
    CHECK(has(&n, "hk_open1", "1") && has(&n, "hk_open5", "1") && has(&n, "hk_open6", "1") && has(&n, "hn_open3", "1") && has(&n, "hp_open2", "1") && has(&n, "hn_all", "1") && has(&n, "search_btn", "1"), "the home's hit areas");
    CHECK(!has(&n, "home_show", NULL) && !has(&n, "sort", NULL), "no SHELVES or sort on the home");
    const nhit_t *h = nat_at(&n, 24 + 3 * 207 + 100, 100);   /* six pads, 195 wide, 12 apart */
    CHECK(h && !strcmp(h->key, "hk_open3"), "a tap on the fourth pad is Addins, engine kind 3: got %s", h ? h->key : "none");
    int found = 0;
    for (int yy = 250; yy < 450 && !found; yy++) found = px(&u, 60, yy) == 0x28c85a;   /* the has-tile picture's green */
    CHECK(found, "the tile's picture is drawn on the first New tile");
    /* the list */
    memset(&v, 0, sizeof v);
    v.plain = 1; v.kind = 2; v.sort = 1; strcpy(v.style, "Distortion"); strcpy(v.tag, "tube");
    v.kind_n[0] = 430; v.kind_n[1] = 149; v.kind_n[2] = 264; v.kind_n[3] = 9; v.kind_n[4] = 5; v.kind_n[5] = 2;
    v.nstyles = 5; const char *sl[5] = { "All styles", "Distortion", "Delay", "Reverb", "Compressor" };
    for (int i = 0; i < 5; i++) { strcpy(v.styles[i].label, sl[i]); v.styles[i].count = 30 + i; v.styles[i].on = i == 1; }
    v.ntags = 3; const char *tl[3] = { "tube", "analog", "lofi" };
    for (int i = 0; i < 3; i++) { strcpy(v.tags[i].label, tl[i]); v.tags[i].count = 9 - i; v.tags[i].on = i == 0; }
    v.total = 30; v.pages = 5; v.page = 1; v.updates = 2; v.apply = 1;
    v.nrow = 6;
    for (int i = 0; i < 6; i++) {
        nrow_t *r = &v.row[i];
        snprintf(r->id, 40, i == 0 ? "has-tile" : "r%d", i);
        snprintf(r->name, 72, "Distortion Plugin Number %d with a long name to cut", i);
        strcpy(r->meta, "by SomeDeveloper  \xc2\xb7  Distortion  \xc2\xb7  tube  \xc2\xb7  analog");
        strcpy(r->ver, "v1.2.0"); r->state = i == 0 ? 1 : i == 1 ? 2 : i == 2 ? 3 : i == 3 ? 4 : i == 4 ? 7 : 6;
        if (i == 1) strcpy(r->from, "from 1.0.0");
        r->chan = i == 2 ? 2 : 1; r->cpu = i == 3; r->closed = i == 4;
    }
    strcpy(v.status, "2 updates available");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_list.ppm");
    CHECK(has(&n, "home_show", "1") && has(&n, "sort", "2") && has(&n, "nv_kind2", "1") && has(&n, "style_set2", "1") && has(&n, "tag_set1", "1") && has(&n, "filters_clear", "1"), "the list's hit areas");
    CHECK(has(&n, "r1_open", "1") && has(&n, "r1_act", "1") && has(&n, "r5_act", "1") && has(&n, "page_prev", "1") && has(&n, "page_next", "1") && has(&n, "update_all", "1") && has(&n, "apply", "1"), "rows and the footer");
    h = nat_at(&n, 1100, 260);
    CHECK(h != NULL, "something at a row's action button");
    int rows_drawn = 0;
    for (int i = 0; i < n.nhit; i++) rows_drawn += n.hit[i].key[0] == 'r' && !strcmp(n.hit[i].key + 2, "_open");
    CHECK(rows_drawn == 5, "five rows fit under the chips: %d", rows_drawn);
    for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 740 && n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1281, "hit area %s inside the screen", n.hit[i].key);
    /* an empty list says so */
    v.nrow = 0; v.pages = 1; v.apply = 0; v.updates = 0;
    native_draw(&u, &n, &v, 738);
    CHECK(!has(&n, "r1_open", NULL) && !has(&n, "page_next", NULL) && !has(&n, "apply", NULL), "an empty list has no rows, paging or APPLY");
    /* a plugin's details */
    memset(&v, 0, sizeof v);
    v.det = 1;
    strcpy(v.d.id, "has-tile"); strcpy(v.d.name, "Warpline"); strcpy(v.d.by, "by CLVRKE  \xc2\xb7  Instrument  \xc2\xb7  wavetable");
    strcpy(v.d.ver, "1.6.0"); strcpy(v.d.chan, "Stable"); strcpy(v.d.size, "3.4 MB"); strcpy(v.d.released, "4 Oct 2026"); strcpy(v.d.downloads, "212");
    strcpy(v.d.cpu, "8%  \xc2\xb7  PASS"); v.d.cpuk = 1; strcpy(v.d.tested, "MPC Live III (Gen2)"); v.d.tested_ok = 1;
    strcpy(v.d.summary, "A wavetable synth with a morphing oscillator, two filters and an arpeggiator that fits the MPC's Q-Links and pads. It plays warm pads, plucks and aggressive leads, and every page has its own screen on the device so nothing needs a menu.");
    v.d.wnk = 1; strcpy(v.d.wn_head, "WHAT'S NEW IN 1.6.0"); strcpy(v.d.wn, "Arpeggiator rate sync\nBetter filter curve on low notes\nFixes a click on preset change");
    strcpy(v.d.tags_head, "TAGS  \xc2\xb7  TAP ONE TO FIND SIMILAR PLUGINS");
    v.d.ntags = 3; strcpy(v.d.tag[0], "wavetable"); strcpy(v.d.tag[1], "arpeggiator"); strcpy(v.d.tag[2], "pads");
    v.d.state = 2; v.d.installed = 1;
    strcpy(v.status, "Ready.");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_detail.ppm");
    CHECK(has(&n, "d_back", "1") && has(&n, "d_act", "1") && has(&n, "d_more", "1") && has(&n, "d_tag1", "1") && has(&n, "d_tag3", "1") && !has(&n, "d_tag4", NULL), "the details' hit areas");
    CHECK(!has(&n, "r1_open", NULL) && !has(&n, "page_next", NULL) && !has(&n, "update_all", NULL) && !has(&n, "home_show", NULL), "the details have no list parts");
    found = 0;
    for (int yy = 80; yy < 340 && !found; yy++) found = px(&u, 200, yy) == 0x28c85a;
    CHECK(found, "the details' big picture is drawn");
    for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 740 && n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1281, "details hit area %s inside the screen", n.hit[i].key);
    v.d.state = 8;   /* its menu is open */
    native_draw(&u, &n, &v, 738);
    CHECK(has(&n, "d_reinstall", "1") && has(&n, "d_remove", "1") && has(&n, "d_more", "1") && !has(&n, "d_act", NULL), "the open menu: REINSTALL, REMOVE and CLOSE");
    v.d.state = 3; native_draw(&u, &n, &v, 738);
    CHECK(!has(&n, "d_act", NULL) && has(&n, "d_more", "1"), "installed: no action, MORE");
    v.d.state = 1; v.d.installed = 0; v.d.closed = 1; strcpy(v.d.closed1, "CLOSED SOURCE  \xc2\xb7  The code is private: nobody outside the developer can read or rebuild it."); strcpy(v.d.closed2, "It asks the system for: network");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_detail_closed.ppm");
    CHECK(has(&n, "d_act", "1") && !has(&n, "d_more", NULL), "not installed: INSTALL, no MORE");
    free(u.fb);
    ui_free(&u);
    printf(bad ? "native_test: %d FAILED\n" : "native_test OK\n", bad);
    return bad != 0;
}
