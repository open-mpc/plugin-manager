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
    n.list_view = 1;   /* the list view is tested first; the grid (the default) below */
    /* the shelf home */
    v.plain = 1; v.home = 1;
    v.kind_n[1] = 149; v.kind_n[2] = 264; v.kind_n[3] = 9; v.kind_n[4] = 5; v.kind_n[5] = 2; v.kind_n[0] = 430;
    strcpy(v.news_head, "NEW THIS WEEK  \xc2\xb7  12 plugins");
    v.nnews = 3; v.npicks = 2;
    for (int i = 0; i < 3; i++) { snprintf(v.news[i].id, 40, i ? "x%d" : "has-tile", i); snprintf(v.news[i].title, 72, "Fresh plugin %d", i); strcpy(v.news[i].sub, "by Somebody  \xc2\xb7  today"); strcpy(v.news[i].badge, i == 1 ? "NEW" : ""); }
    for (int i = 0; i < 2; i++) { snprintf(v.picks[i].id, 40, "p%d", i); snprintf(v.picks[i].title, 72, "A featured pick %d", i); strcpy(v.picks[i].sub, "by Another"); }
    strcpy(v.status, "Ready  \xc2\xb7  catalog from 5 minutes ago");
    for (int i = 0; i < 3; i++) { strcpy(v.news[i].meta, "wavetable  \xc2\xb7  arpeggiator  \xc2\xb7  pads"); v.news[i].downloads = 1234; v.news[i].likes = 12; v.news[i].works = 3; }
    for (int i = 0; i < 2; i++) { strcpy(v.picks[i].meta, "polysynth  \xc2\xb7  analog modeling"); v.picks[i].downloads = 23000; v.picks[i].likes = 80; v.picks[i].works = 103; }
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_home.ppm");
    {   /* home: three whole tiles, clear of the scroll buttons at the right */
        int right = 0;
        for (int i = 0; i < n.nhit; i++) {
            const nhit_t *t = &n.hit[i];
            if (!strncmp(t->key, "hn_t", 4) && t->x + t->w > right) right = t->x + t->w;
            if (!strncmp(t->key, "scroll_", 7)) CHECK(t->x == 1184, "home: %s beside the shelves, at %d", t->key, t->x);
        }
        CHECK(right == 1168, "the third tile is whole: ends at %d", right);
    }
    CHECK(has(&n, "hk_open1", "1") && has(&n, "hk_open5", "1") && has(&n, "hk_open6", "1") && has(&n, "hn_t3", "1") && has(&n, "hp_t2", "1") && has(&n, "hn_all", "1") && has(&n, "search_btn", "1") && has(&n, "flt_open", "1"), "the home's hit areas");
    CHECK(!has(&n, "home_show", NULL) && !has(&n, "sort", NULL), "no SHELVES or sort on the home");
    const nhit_t *h = nat_at(&n, 24 + 3 * 207 + 100, 140);   /* six pads, 195 wide, 12 apart */
    CHECK(h && !strcmp(h->key, "hk_open3"), "a tap on the fourth pad is Addins, engine kind 3: got %s", h ? h->key : "none");
    int found = 0;
    for (int yy = 250; yy < 660 && !found; yy++) found = px(&u, 60, yy) == 0x28c85a;   /* the has-tile picture's green */
    CHECK(found, "the tile's picture is drawn on the first New tile");
    /* the list */
    memset(&v, 0, sizeof v);
    v.plain = 1; v.kind = 2; v.sort = 1; strcpy(v.style, "Distortion"); strcpy(v.tag, "tube"); v.nflt = 3;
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
    CHECK(has(&n, "home_show", "1") && has(&n, "flt_open", "1") && has(&n, "filters_clear", "1") && !has(&n, "nv_kind2", NULL) && !has(&n, "style_set2", NULL) && !has(&n, "tag_set1", NULL), "the list's hit areas: the filters are behind their button");
    CHECK(has(&n, "refresh", "1") && has(&n, "row1_open", "1") && has(&n, "row1_act", "1") && has(&n, "row4_act", "1") && !has(&n, "page_next", NULL) && has(&n, "update_all", "1") && has(&n, "apply", "1"), "rows and the footer");
    for (int i = 0; i < n.nhit; i++) if (!strcmp(n.hit[i].key, "row1_act")) { h = nat_at(&n, n.hit[i].x + n.hit[i].w / 2, n.hit[i].y + n.hit[i].h / 2); break; }
    CHECK(h && !strcmp(h->key, "row1_act"), "a tap on a row's action button is that button");
    int rows_drawn = 0;
    for (int i = 0; i < n.nhit; i++) rows_drawn += !strncmp(n.hit[i].key, "row", 3) && strstr(n.hit[i].key, "_open") && n.hit[i].h > 0;
    CHECK(rows_drawn >= 4 && rows_drawn <= 5, "four rows and the top of a fifth show: %d", rows_drawn);
    CHECK(n.pos_n == 30 && n.pos_a == 1 && n.pos_b >= 4 && n.pos_b <= 5, "the footer says rows %d-%d of %d", n.pos_a, n.pos_b, n.pos_n);
    CHECK(n.max_y == n.hdr_h + 30 * NAT_RH - (n.vp_y1 - n.vp_y0) && has(&n, "scroll_top", "1") && has(&n, "scroll_pgup", "1") && has(&n, "scroll_up", "1") && has(&n, "scroll_down", "1") && has(&n, "scroll_pgdn", "1") && has(&n, "scroll_end", "1"), "scrolls %d, the six buttons are there", n.max_y);
    for (int i = 0; i < n.nhit; i++) if (!strncmp(n.hit[i].key, "scroll_", 7)) CHECK(n.hit[i].w >= 64 && n.hit[i].h >= 64 && n.hit[i].x >= 1184 && n.hit[i].x + n.hit[i].w <= 1280, "scroll button %s: big enough, right of the rows", n.hit[i].key);
    for (int i = 0; i < n.nhit; i++) if (strstr(n.hit[i].key, "_act") || strstr(n.hit[i].key, "_open") || strstr(n.hit[i].key, "_remove")) CHECK(n.hit[i].x + n.hit[i].w <= 1184, "%s is clear of TOP and BOTTOM", n.hit[i].key);
    for (int i = 0; i < n.nhit; i++) if (n.hit[i].y < 100 || n.hit[i].y > 660) CHECK(n.hit[i].h == 0 || n.hit[i].h >= 60 || strstr(n.hit[i].key, "row"), "%s is tall enough for a finger: %d", n.hit[i].key, n.hit[i].h);
    for (int i = 0; i < n.nhit; i++) if (!strncmp(n.hit[i].key, "row", 3)) CHECK(n.hit[i].x + n.hit[i].w <= 1256, "row hit %s within the page", n.hit[i].key);
    for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 740 && n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1281, "hit area %s inside the screen", n.hit[i].key);
    /* an empty list says so */
    v.nrow = 0; v.total = 0; v.pages = 1; v.apply = 0; v.updates = 0;
    native_draw(&u, &n, &v, 738);
    CHECK(!has(&n, "row1_open", NULL) && n.pos_n == 0 && !has(&n, "apply", NULL), "an empty list has no rows, position or APPLY");
    /* scrolling the list: rows move up by sy, the ones scrolled off cannot be tapped, TOP appears; a window further down draws from v.first */
    {
        memset(&v, 0, sizeof v);
        v.plain = 1; v.kind = 2; v.kind_n[2] = 40; v.total = 40; v.first = 0; v.nrow = 9;
        for (int i = 0; i < 9; i++) { nrow_t *r = &v.row[i]; snprintf(r->id, 40, "q%d", i); snprintf(r->name, 72, "Row %d", i + 1); strcpy(r->meta, "by x"); strcpy(r->ver, "v1"); r->state = 1; }
        n.sy = 0; native_draw(&u, &n, &v, 738);
        int y0 = 0; for (int i = 0; i < n.nhit; i++) if (!strcmp(n.hit[i].key, "row1_open")) y0 = n.hit[i].y;
        n.sy = n.hdr_h + 2 * NAT_RH + 30; v.first = 2;   /* the host asked the engine for rows from 2 */
        for (int i = 0; i < 9; i++) snprintf(v.row[i].name, 72, "Row %d", i + 3);
        native_draw(&u, &n, &v, 738);
        int y3 = 0; for (int i = 0; i < n.nhit; i++) if (!strcmp(n.hit[i].key, "row3_open")) y3 = n.hit[i].y;
        CHECK(has(&n, "scroll_top", "1") && !has(&n, "row1_open", NULL) && y3 && y3 < y0 + 2 * NAT_RH, "scrolled: row 3 moved up (%d vs %d)", y3, y0);
        CHECK(n.pos_a == 3 && n.pos_n == 40, "footer position starts at row %d of %d", n.pos_a, n.pos_n);
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].h == 0 || (n.hit[i].y >= 0 && n.hit[i].y + n.hit[i].h <= 740), "scrolled hit area %s inside the screen", n.hit[i].key);
        n.sy = 99999; native_draw(&u, &n, &v, 738);   /* the host clamps by max_y; the draw itself never goes past the end */
        n.sy = 0;
    }
    /* the shelves swipe sideways: more tiles than fit, shifted by sx, each tile keeps its own number */
    {
        memset(&v, 0, sizeof v);
        v.plain = 1; v.home = 1; v.nnews = 8; v.npicks = 2;
        for (int i = 0; i < 8; i++) { snprintf(v.news[i].id, 40, "n%d", i); snprintf(v.news[i].title, 72, "New %d", i); strcpy(v.news[i].sub, "by x"); }
        for (int i = 0; i < 2; i++) { snprintf(v.picks[i].id, 40, "p%d", i); snprintf(v.picks[i].title, 72, "Pick %d", i); strcpy(v.picks[i].sub, "by y"); }
        n.sx[1] = 0; native_draw(&u, &n, &v, 738);
        CHECK(n.max_sx[1] == 8 * 386 - 14 - NAT_SHELFW && n.max_sx[0] == 0 && n.shelf_y0[0] > 0 && n.shelf_y0[1] > n.shelf_y1[0], "the New shelf swipes (%d), Picks above it does not (%d)", n.max_sx[1], n.max_sx[0]);
        int x1 = -1; for (int i = 0; i < n.nhit; i++) if (!strcmp(n.hit[i].key, "hn_t1")) x1 = n.hit[i].x;
        CHECK(x1 == 24 && has(&n, "hn_t3", "1") && !has(&n, "hn_t4", NULL), "three tiles show at rest: first at %d", x1);
        n.sx[1] = 386 * 2; native_draw(&u, &n, &v, 738);
        int moved1 = 1; for (int i = 0; i < n.nhit; i++) if (!strcmp(n.hit[i].key, "hn_t1") && n.hit[i].w > 0) moved1 = 0;
        CHECK(moved1 && has(&n, "hn_t3", "1") && has(&n, "hn_t5", "1"), "swiped two tiles: tile 1 gone, tile 3 in front, tile 5 coming in");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].w == 0 || (n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1281), "swiped hit area %s inside the screen", n.hit[i].key);
        n.sx[1] = 0;
    }
    /* the grid: three a line, the same row keys, scrolled by lines */
    {
        memset(&v, 0, sizeof v);
        v.plain = 1; v.kind = 1; v.kind_n[1] = 40; v.total = 40; v.nrow = 24;
        for (int i = 0; i < 24; i++) { nrow_t *r = &v.row[i]; snprintf(r->id, 40, "g%d", i); snprintf(r->name, 72, "Grid %d", i + 1); strcpy(r->meta, "by x"); strcpy(r->ver, "v1"); r->state = 1; r->downloads = 1234; r->likes = 12; r->works = 3; }
        n.list_view = 0; n.sy = 0; native_draw(&u, &n, &v, 738);
        save(&u, "/tmp/native_grid.ppm");
        int x1 = 0, x3 = 0, x4 = 0, y1 = 0, y4 = 0;
        for (int i = 0; i < n.nhit; i++) {
            const nhit_t *h = &n.hit[i];
            if (!strcmp(h->key, "row1_open")) { x1 = h->x; y1 = h->y; }
            if (!strcmp(h->key, "row3_open")) x3 = h->x;
            if (!strcmp(h->key, "row4_open")) { x4 = h->x; y4 = h->y; }
        }
        CHECK(n.cols == 3 && n.item_h == NAT_GRID_H && x1 == 24 && x4 == 24 && x3 > 700 && y4 == y1 + NAT_GRID_H, "three a line: %d %d %d, %d %d", x1, x3, x4, y1, y4);
        CHECK(n.max_y == n.hdr_h + 14 * NAT_GRID_H - (n.vp_y1 - n.vp_y0), "14 lines scroll %d", n.max_y);
        CHECK(n.pos_a == 1 && n.pos_b >= 9 && n.pos_b <= 12, "the footer says %d-%d", n.pos_a, n.pos_b);
        CHECK(has(&n, "row2_act", "1") && has(&n, "view_list", "1") && has(&n, "flt_open", "1") && !has(&n, "src_set2", NULL) && !has(&n, "az_set1", NULL), "the grid's controls");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].h == 0 || (n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1280 && n.hit[i].y >= 0 && n.hit[i].y + n.hit[i].h <= 740), "grid hit %s inside the screen", n.hit[i].key);
        /* MANAGE: its switch instead of SHELVES, the same kinds as DISCOVER, an installed plugin offers MORE (its details) */
        v.manage = 1; v.installed = 40; v.updates = 2; v.row[0].state = 3; native_draw(&u, &n, &v, 738);
        CHECK(has(&n, "m_inst", "1") && has(&n, "m_upd", "1") && !has(&n, "home_show", NULL) && has(&n, "flt_open", "1") && has(&n, "update_all", "1"), "MANAGE's top row and pads");
        save(&u, "/tmp/native_manage.ppm");
        int acts1 = 0, opens1 = 0; for (int i = 0; i < n.nhit; i++) { acts1 += !strcmp(n.hit[i].key, "row1_act"); opens1 += !strcmp(n.hit[i].key, "row1_open"); }
        CHECK(!acts1 && opens1 == 1 && has(&n, "row1_remove", "1"), "an installed one: REMOVE on its card (%d %d)", acts1, opens1);
        {   /* the scroll buttons: six, in order from the top, one column under REFRESH, none over another or below the page */
            static const char *const key[6] = { "scroll_top", "scroll_pgup", "scroll_up", "scroll_down", "scroll_pgdn", "scroll_end" };
            int y = n.vp_y0, k = 0;
            for (int i = 0; i < n.nhit; i++) {
                const nhit_t *t = &n.hit[i];
                if (strncmp(t->key, "scroll_", 7)) continue;
                CHECK(k < 6 && !strcmp(t->key, key[k]) && t->x == 1184 && t->w == 72 && t->h >= 64 && t->y >= y && t->y + t->h <= n.vp_y1, "scroll button %d: %s at %d, %d high", k, t->key, t->y, t->h);
                CHECK(nat_at(&n, t->x + 36, t->y + t->h / 2) == t, "%s takes its own tap", t->key);
                y = t->y + t->h + 8; k++;
            }
            CHECK(k == 6, "six of them (%d)", k);
        }
        /* the light theme: a light background */
        v.light = 1; native_draw(&u, &n, &v, 738);
        CHECK(px(&u, 4, 4) == 0xe9e7e2, "light background %06x", px(&u, 4, 4));
        save(&u, "/tmp/native_light.ppm");
        v.light = 0; v.manage = 0; n.list_view = 1; n.sy = 0;
    }
    /* SETTINGS, LOCATIONS, PATCHES, ABOUT: cards with the engine's strings, each button its skin key */
    {
        static nsheet_t s;
        memset(&v, 0, sizeof v);
        v.clear = 1; strcpy(v.status, "Ready");
        memset(&s, 0, sizeof s); s.kind = SHEET_SETTINGS; s.theme_can = 1; strcpy(s.theme, "DARK"); strcpy(s.beta, "SHOWN"); strcpy(s.server, "ON"); strcpy(s.url, "http://192.168.2.217:8790"); strcpy(s.cache, "87% used");
        native_draw_sheet(&u, &n, &v, &s, 738);
        save(&u, "/tmp/native_settings.ppm");
        CHECK(has(&n, "theme_btn", "1") && has(&n, "set_beta_btn", "1") && has(&n, "set_bgsrv_btn", "1") && has(&n, "set_cache_btn", "1") && has(&n, "nav_about", "1") && n.max_y == 0, "settings' five buttons, nothing to scroll");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 738, "settings %s on the screen", n.hit[i].key);
        memset(&s, 0, sizeof s); s.kind = SHEET_ABOUT; strcpy(s.ver, "Plugin Manager 3.0.0");
        native_draw_sheet(&u, &n, &v, &s, 738); save(&u, "/tmp/native_about.ppm");
        CHECK(has(&n, "nav_settings", "1"), "ABOUT has BACK");
        memset(&s, 0, sizeof s); s.kind = SHEET_LOCATIONS; s.pages = 1; strcpy(s.page, "1 / 2");
        for (int i = 0; i < 4; i++) { nloc_t *l = &s.loc[i]; l->vis = 1; l->ok = 1 + i % 3; l->bar = 5 * (i + 1); l->canpick = i == 1; l->canreg = i == 2 ? 1 : i == 3 ? 2 : 0; l->def = i == 0; snprintf(l->name, sizeof l->name, "Drive %d  /media/x/Synths", i); strcpy(l->info, "ext4  read-write"); strcpy(l->state, "Ready  12 plugins"); }
        strcpy(s.foot, "4 Synths folders listed in MPC.settings");
        native_draw_sheet(&u, &n, &v, &s, 738);
        save(&u, "/tmp/native_locations.ppm");
        CHECK(has(&n, "loc2_pick", "1") && has(&n, "loc3_reg", "1") && has(&n, "loc4_reg", "1") && !has(&n, "loc1_pick", NULL) && has(&n, "loc_rescan", "1") && has(&n, "loc_next", "1"), "locations' buttons");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 738, "locations %s on the screen", n.hit[i].key);
        memset(&s, 0, sizeof s); s.kind = SHEET_PATCHES;
        for (int i = 0; i < 3; i++) { npat_t *p = &s.pat[i]; p->vis = 1; p->pill = 2 + i; p->canchk = 1 + i % 2; p->canact = i + 1; snprintf(p->title, sizeof p->title, "Patch %d", i); strcpy(p->s1, "What it does, first line."); strcpy(p->s2, "Second line."); strcpy(p->meta, "by someone"); strcpy(p->forw, "MPC Live III, OS 3.11"); }
        native_draw_sheet(&u, &n, &v, &s, 738);
        save(&u, "/tmp/native_patches.ppm");
        CHECK(has(&n, "pat1_chk", "1") && has(&n, "pat3_act", "1") && !has(&n, "pat_next", NULL), "patches' buttons");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 738, "patches %s on the screen", n.hit[i].key);
    }
    /* what covers a page: the keyboard's keys are the engine's k_ keys, the questions' buttons its confirm_ and cwarn_ ones */
    {
        memset(&v, 0, sizeof v);
        v.modal = MODAL_KB; strcpy(v.typed, "ACID"); strcpy(v.found, "3 plugins");
        native_draw_modal(&u, &n, &v, 738);
        save(&u, "/tmp/native_kb.ppm");
        CHECK(has(&n, "k_A", "1") && has(&n, "k_0", "1") && has(&n, "k_M", "1") && has(&n, "k_space", "1") && has(&n, "k_back", "1") && has(&n, "k_clear", "1") && has(&n, "k_done", "1"), "the keyboard's keys");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1280 && n.hit[i].y + n.hit[i].h <= 738, "key %s on the screen", n.hit[i].key);
        v.modal = MODAL_CONFIRM; strcpy(v.ask1, "Install Acid-303 2.1.1"); strcpy(v.dest, "Install to: Internal  (1 of 2)"); v.pick = 1;
        native_draw_modal(&u, &n, &v, 738);
        save(&u, "/tmp/native_confirm.ppm");
        CHECK(has(&n, "confirm_go", "1") && has(&n, "confirm_cancel", "1") && has(&n, "target_next", "1") && n.nhit == 3, "the restart question: %d", n.nhit);
        v.modal = MODAL_CWARN; native_draw_modal(&u, &n, &v, 738); save(&u, "/tmp/native_cwarn.ppm");
        CHECK(has(&n, "cwarn_go", "1") && has(&n, "cwarn_cancel", "1") && n.nhit == 2, "the closed-source question");
        strcpy(v.cw_name, "A Controller Script With Quite A Long Name Here"); strcpy(v.cw_flags, "network, runs programs, loads code at runtime, changes the system"); strcpy(v.cw_os, "3.11.0.12, 3.11.1, 3.11.2.4, 3.11.3");
        native_draw_modal(&u, &n, &v, 738); save(&u, "/tmp/native_rwarn.ppm");
        CHECK(has(&n, "cwarn_go", "1") && has(&n, "cwarn_cancel", "1") && n.nhit == 2, "the question before a script with a program");
        strcpy(v.cw_name, "Step Lock (Live III + Force)"); v.cw_flags[0] = 0; v.cw_lib = 1; native_draw_modal(&u, &n, &v, 738); save(&u, "/tmp/native_lwarn.ppm");
        CHECK(has(&n, "cwarn_go", "1") && has(&n, "cwarn_cancel", "1") && n.nhit == 2, "the question before a script with a library");
        v.modal = MODAL_BUSY; v.busy = 10; native_draw_modal(&u, &n, &v, 738);
        CHECK(n.nhit == 0, "the download takes no taps");
    }
    /* the Controllers shelf: scripts on their own, with a library and with a program */
    {
        static const struct { const char *name, *meta; int devs, app, state; } c[4] = {
            { "Launchpad Pro Clips", "Lua only  \xc2\xb7  by a-developer  \xc2\xb7  v1.2.0", 0, 1, 1 }, { "Komplete Kontrol M32", "Runs a program as root  \xc2\xb7  by anthonytheinventor", 1, 0, 3 },
            { "Step Lock (Live III + Force)", "Includes a native library  \xc2\xb7  by sd88me", 2, 0, 1 }, { "Pad", "Runs a program as root  \xc2\xb7  by a", 1, 0, 2 } };
        memset(&v, 0, sizeof v);
        v.kind = 6; v.nflt = 1; v.total = v.nrow = v.kind_n[6] = 4;
        for (int i = 0; i < 4; i++) {
            nrow_t *r = &v.row[i];
            snprintf(r->id, sizeof r->id, "ctl-%d", i); snprintf(r->name, sizeof r->name, "%s", c[i].name); snprintf(r->meta, sizeof r->meta, "%s", c[i].meta);
            strcpy(r->ver, "1.2.0"); r->devs = c[i].devs; r->app = c[i].app; r->state = c[i].state;
        }
        for (int l = 0; l < 2; l++) {
            n.list_view = l; n.sy = 0; n.sel = 0; native_draw(&u, &n, &v, 738); save(&u, l ? "/tmp/native_ctl_list.ppm" : "/tmp/native_ctl_grid.ppm");
            CHECK(has(&n, "row2_open", "1") && has(&n, "row3_act", "1"), "the Controllers shelf, %s", l ? "list" : "grid");
        }
        n.list_view = 0;
    }
    /* the filter sheet: every filter on one page as pills, a long row cut to "+ N more"; each filter also has a full list */
    {
        static const char *first[FLT_END] = { "", "sort_set0", "nv_kind0", "style_set1", "tag_set1", "dev_set0", "src_set0", "az_set27" };
        static const char *sec[FLT_END] = { "", "sort_set3", "nv_kind6", "style_set5", "tag_set3", "dev_set2", "src_set2", "az_set26" };
        memset(&v, 0, sizeof v);
        v.modal = MODAL_FILTER; v.kind = 2; v.sort = 1; v.total = 42; v.nflt = 3; strcpy(v.style, "Distortion"); strcpy(v.dev, "Developer 100");
        v.kind_n[0] = 430; v.kind_n[1] = 149; v.kind_n[2] = 264; v.kind_n[3] = 9; v.kind_n[4] = 5; v.kind_n[5] = 2; v.kind_n[6] = 3;
        v.nstyles = 5; for (int i = 0; i < 5; i++) { snprintf(v.styles[i].label, 48, "%s", (const char *[]){ "All styles", "Distortion", "Delay", "Reverb", "Channel strip and more" }[i]); v.styles[i].count = 30 + i; v.styles[i].on = i == 1; }
        v.ntags = 3; for (int i = 0; i < 3; i++) { snprintf(v.tags[i].label, 48, "tag%d", i); v.tags[i].count = 9 - i; }
        v.ndevs = 120; v.devs_all = 430; for (int i = 0; i < 120; i++) { snprintf(v.devs[i].label, 32, "Developer %d", i + 1); v.devs[i].count = 120 - i; v.devs[i].on = i == 99; }
        v.flt = FLT_ALL; n.sy = 0; n.sel = 0; native_draw_modal(&u, &n, &v, 738); save(&u, "/tmp/native_flt_all.ppm");
        for (int k = FLT_SORT; k < FLT_END; k++) CHECK(has(&n, first[k], "1"), "filter %d is on the page", k);
        CHECK(has(&n, "nv_kind6", "1"), "every type fits");
        CHECK(has(&n, "dev_set100", "1") && !has(&n, "dev_set120", NULL) && has(&n, "flt_sec5", "1") && has(&n, "flt_sec7", "1"), "a long row: the chosen developer and + more");
        CHECK(!has(&n, "flt_sec1", NULL) && has(&n, "flt_apply", "1") && has(&n, "flt_cancel", "1") && has(&n, "flt_clear", "1") && n.max_y == 0, "no + more on a short row; one screen");
        for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].h >= 60 && n.hit[i].w >= 60 && n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1280 && n.hit[i].y >= 0 && n.hit[i].y + n.hit[i].h <= 738, "filter %s: on the screen, big enough", n.hit[i].key);
        n.sel = 1; native_draw_modal(&u, &n, &v, 738);
        CHECK(!strcmp(n.sel_key, "sort_set0"), "the wheel starts at the first pill (%s)", n.sel_key);
        for (int k = FLT_SORT; k < FLT_END; k++) {
            char path[40]; snprintf(path, sizeof path, "/tmp/native_flt%d.ppm", k);
            v.flt = k; n.sy = 0; n.sel = 0; native_draw_modal(&u, &n, &v, 738); save(&u, path);
            CHECK(has(&n, k == FLT_DEV ? "dev_set2" : sec[k], "1") && has(&n, "flt_apply", "1") && has(&n, "flt_back", "1") && !has(&n, "flt_cancel", NULL), "list %d: its options and the buttons", k);
            for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].h == 0 || (n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1280 && n.hit[i].y >= 0 && n.hit[i].y + n.hit[i].h <= 738), "filter %s on the screen", n.hit[i].key);
            if (k != FLT_DEV) CHECK(n.max_y == 0, "list %d fits without scrolling (%d)", k, n.max_y);
        }
        v.flt = FLT_DEV; n.sy = 0; native_draw_modal(&u, &n, &v, 738);
        CHECK(n.max_y > 0 && !has(&n, "dev_set120", NULL), "120 developers scroll (%d)", n.max_y);
        n.sy = n.max_y; native_draw_modal(&u, &n, &v, 738);
        CHECK(has(&n, "dev_set120", "1") && !has(&n, "dev_set1", NULL) && has(&n, "flt_apply", "1"), "scrolled to the last developer, the buttons stay");
        n.sy = 0; n.sel = 3; native_draw_modal(&u, &n, &v, 738);
        CHECK(!strcmp(n.sel_key, "dev_set2") && n.sel_h > 0 && n.nsel == 121 + 2, "the wheel reaches the options, BACK and SHOW (%s, %d)", n.sel_key, n.nsel);
    }
    /* a listed app, and the catalog not read yet: both drawn here, never by the skin */
    {
        memset(&v, 0, sizeof v);
        v.plain = 1; v.app.n = 2; v.app.state = 1; strcpy(v.app.title, "An app"); strcpy(v.app.by, "by someone"); strcpy(v.app.text, "What it does.");
        native_draw(&u, &n, &v, 738);
        CHECK(has(&n, "app_back", "1") && has(&n, "app_act", "1"), "the app's page: BACK and its action");
        v.app.n = 0; v.modal = MODAL_LOADING; native_draw_modal(&u, &n, &v, 738);
        CHECK(has(&n, "refresh", "1") && n.nhit == 1, "loading: REFRESH only (%d)", n.nhit);
    }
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
    v.d.state = 2; v.d.installed = 1; strcpy(v.d.dev, "CLVRKE"); v.d.ndev = 7;
    strcpy(v.status, "Ready.");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_detail.ppm");
    CHECK(has(&n, "d_back", "1") && has(&n, "d_act", "1") && has(&n, "d_more", "1") && has(&n, "d_tag1", "1") && has(&n, "d_tag3", "1") && has(&n, "d_dev", "1") && !has(&n, "d_tag4", NULL), "the details' hit areas");
    CHECK(!has(&n, "row1_open", NULL) && n.pos_n == 0 && !has(&n, "update_all", NULL) && !has(&n, "home_show", NULL), "the details have no list parts");
    found = 0;
    for (int yy = 80; yy < 340 && !found; yy++) found = px(&u, 200, yy) == 0x28c85a;
    CHECK(found, "the details' big picture is drawn");
    for (int i = 0; i < n.nhit; i++) CHECK(n.hit[i].y + n.hit[i].h <= 740 && n.hit[i].x >= 0 && n.hit[i].x + n.hit[i].w <= 1281, "details hit area %s inside the screen", n.hit[i].key);
    v.d.ndev = 1; native_draw(&u, &n, &v, 738);
    CHECK(!has(&n, "d_dev", NULL), "nothing else of theirs: no button to it");
    v.d.ndev = 7;
    v.d.state = 8;   /* its menu is open */
    native_draw(&u, &n, &v, 738);
    CHECK(has(&n, "d_reinstall", "1") && has(&n, "d_remove", "1") && has(&n, "d_more", "1") && !has(&n, "d_act", NULL), "the open menu: REINSTALL, REMOVE and CLOSE");
    v.d.state = 3; native_draw(&u, &n, &v, 738);
    CHECK(!has(&n, "d_act", NULL) && has(&n, "d_more", "1"), "installed: no action, MORE");
    v.d.state = 1; v.d.installed = 0; v.d.closed = 1; strcpy(v.d.closed1, "CLOSED SOURCE  \xc2\xb7  Private code, not reviewed. Only install from developers you trust."); strcpy(v.d.closed2, "It asks the system for: network");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_detail_closed.ppm");
    v.d.closed = 0; v.d.devs = 1; strcpy(v.d.closed1, "RUNS A PROGRAM AS ROOT  \xc2\xb7  It works while UNVERIFIED CONTROLLER SCRIPTS is on (Preferences > Enhancements)."); strcpy(v.d.closed2, "It asks the system for: network, runs programs");
    strcpy(v.d.tested, "MPC One+  \xc2\xb7  MPC OS 3.11.0.12, 3.11.1");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_detail_root.ppm");
    CHECK(has(&n, "d_act", "1") && !has(&n, "d_more", NULL), "not installed: INSTALL, no MORE");
    /* a launcher app's page: installed, its button still works (REMOVE); a long warning in the status line wraps and is not cut */
    memset(&v, 0, sizeof v);
    v.plain = 1; v.app.n = 2; v.app.state = 3; strcpy(v.app.title, "An app"); strcpy(v.app.by, "by someone"); v.status_kind = 2;
    strcpy(v.status, "MPC's image cache is nearly full: empty it under SETTINGS, then APPLY, or new plugin screens may stay blank until you do");
    native_draw(&u, &n, &v, 738);
    save(&u, "/tmp/native_app.ppm");
    CHECK(has(&n, "app_remove", "1") && !has(&n, "app_act", NULL), "an installed app's page can remove it");
    v.app.state = 2; native_draw(&u, &n, &v, 738);
    CHECK(has(&n, "app_remove", "1") && has(&n, "app_act", "1"), "with an update waiting: update or remove");
    free(u.fb);
    ui_free(&u);
    printf(bad ? "native_test: %d FAILED\n" : "native_test OK\n", bad);
    return bad != 0;
}
