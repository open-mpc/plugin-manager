/* The data wheel on the native screens, with the daemon's own drawing and input code: it goes from card to card, the page follows, a press
 * opens the card and BACK returns to where it was; a finger takes the highlight away. Built like native_engine_test.c. */
#define _GNU_SOURCE
#define PM_DAEMON
#define main daemon_main
#include "../src/daemon.c"
#undef main
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
static uint8_t FB[1280 * 800 * 3];
static void draw(void) { n_render(FB, 1280, 738); usleep(20000); }   /* without the tab bar, whose font is the skin's */
static void turn(int clicks) { n_touch(2, 0, clicks); draw(); }
static int in_view(void) { int y = N_nat.sel_top - N_sy; return y >= -8 && y + N_nat.sel_h <= N_nat.vp_y1 - N_nat.vp_y0 + 8; }
int main(void) {
    system("rm -rf /tmp/openmpc-pm; mkdir -p /tmp/openmpc-pm");
    setenv("PM_TILES_RAM", "1", 1);
    N_m = mgr_create(NULL);
    if (!N_m) return 1;
    for (int i = 0; i < 200 && !N_m->loaded; i++) usleep(100000);
    CHECK(N_m->loaded, "the engine loaded the fixture catalog");
    CHECK(!ui_font_load(&N_ui, "vst/TitilliumWeb-SemiBold.ttf", "vst/TitilliumWeb-Bold.ttf"), "fonts");
    P.ok = 1; P.ntabs = 2; P.tab = 0; P.h = 738;
    snprintf(P.tabname[0], sizeof P.tabname[0], "DISCOVER"); snprintf(P.tabname[1], sizeof P.tabname[1], "MANAGE");
    mgr_set_param(N_m, "tab", "0");
    mgr_set_param(N_m, "home_show", "1"); mgr_set_param(N_m, "home_show", "0");
    draw();
    CHECK(N_v.home && !N_nat.sel && N_nat.nsel > 6, "the home, no highlight, its pads and tiles (%d)", N_nat.nsel);
    turn(1);
    CHECK(N_nat.sel == 1 && !strcmp(N_nat.sel_key, "hk_open1"), "the first click: the first pad (%d %s)", N_nat.sel, N_nat.sel_key);
    turn(1);
    CHECK(N_nat.sel == 2, "the next (%d)", N_nat.sel);
    int hidden = 0, total = N_nat.nsel;
    for (int i = 2; i < total; i++) { turn(1); hidden += !in_view() || (N_nat.sel_shelf >= 0 && (N_nat.sel_left < N_sx[N_nat.sel_shelf] || N_nat.sel_left + N_nat.sel_w > N_sx[N_nat.sel_shelf] + NAT_SHELFW)); }
    CHECK(N_nat.sel == total && !hidden && N_sy > 0, "through every card, each in view (sel %d of %d, %d hidden, scrolled %d)", N_nat.sel, total, hidden, N_sy);
    turn(-1000);
    CHECK(N_nat.sel == 1 && N_sy == 0, "back to the start: the top of the page (%d, %d)", N_nat.sel, N_sy);
    /* the list: every plugin, beyond the window of rows the engine sends */
    n_touch(3, 0, 0); draw();
    CHECK(!N_v.home && N_v.kind == 1, "a press on the first pad opens Instruments (kind %d)", N_v.kind);
    mgr_set_param(N_m, "filters_clear", "1"); mgr_set_param(N_m, "filters_clear", "0"); draw();
    turn(1);
    CHECK(N_nat.sel == 1 && in_view(), "the first plugin (%d)", N_nat.sel);
    total = N_nat.nsel; hidden = 0;
    for (int i = 1; i < total; i++) { turn(1); hidden += !in_view(); }
    CHECK(total == N_v.total && N_nat.sel == total && !hidden, "through all %d, each in view (%d hidden)", total, hidden);
    turn(-(total / 2));
    int sel = N_nat.sel, sy = N_sy;
    n_touch(3, 0, 0); draw();
    CHECK(N_v.det && !N_nat.nsel, "a press opens the plugin's page, where the wheel scrolls");
    mgr_set_param(N_m, "d_back", "1"); mgr_set_param(N_m, "d_back", "0"); draw();
    CHECK(!N_v.det && N_nat.sel == sel && N_sy == sy, "BACK: the same card and place (%d/%d, %d/%d)", N_nat.sel, sel, N_sy, sy);
    /* the filter sheet: the wheel goes through its options, a press takes one; CANCEL returns to the same place, SHOW to the top of the new list */
    mgr_set_param(N_m, "flt_open", "1"); mgr_set_param(N_m, "flt_open", "0"); draw();
    CHECK(N_v.modal == MODAL_FILTER && !N_nat.sel && N_sy == 0, "the sheet opens at its top");
    turn(1); CHECK(N_nat.sel == 1 && !strcmp(N_nat.sel_key, "sort_set0"), "the first click: the first option (%s)", N_nat.sel_key);
    turn(6); CHECK(!strcmp(N_nat.sel_key, "nv_kind2"), "through the rows to Effects (%s)", N_nat.sel_key);
     n_touch(3, 0, 0); draw();
    CHECK(N_v.kind == 2 && N_v.modal == MODAL_FILTER, "a press takes Effects (%d)", N_v.kind);
    mgr_set_param(N_m, "flt_cancel", "1"); mgr_set_param(N_m, "flt_cancel", "0"); draw();
    CHECK(N_v.modal == MODAL_NONE && N_v.kind == 0 && N_nat.sel == sel && N_sy == sy, "CANCEL: the same list and place (%d/%d, %d/%d)", N_nat.sel, sel, N_sy, sy);
    usleep(300000);
    mgr_set_param(N_m, "flt_open", "1"); mgr_set_param(N_m, "flt_open", "0"); draw();
    turn(1); turn(6); n_touch(3, 0, 0); draw(); turn(1000);
    CHECK(!strcmp(N_nat.sel_key, "flt_apply"), "the wheel's last stop is the button (%s)", N_nat.sel_key);
    n_touch(3, 0, 0); draw();
    CHECK(N_v.modal == MODAL_NONE && N_v.kind == 2 && N_sy == 0 && !N_nat.sel, "SHOW: the effects, from the top (kind %d, %d)", N_v.kind, N_sy);
    turn(1);
    n_touch(0, 100, 400);
    CHECK(!N_nat.sel, "a finger takes the highlight away");
    n_touch(3, 0, 0); draw();
    CHECK(!N_v.det, "a press without a highlight does nothing");
    /* the scroll buttons: a row, a page, the ends */
    {
        mgr_set_param(N_m, "filters_clear", "1"); draw(); N_sy = 0; draw();
        static const struct { const char *key; int dir; } b[] = { {"scroll_down", 1}, {"scroll_down", 1}, {"scroll_up", -1}, {"scroll_pgdn", 2}, {"scroll_pgup", -2}, {"scroll_end", 9}, {"scroll_top", -9} };
        int row = N_item, page = N_nat.vp_y1 - N_nat.vp_y0 - row, at = 0;
        CHECK(row > 0 && page > 0 && N_nat.max_y > row, "a list that scrolls (%d, %d, %d)", row, page, N_nat.max_y);
        for (unsigned i = 0; i < sizeof b / sizeof *b; i++) {
            int x = -1, y = -1;
            for (int k = 0; k < N_nat.nhit; k++) if (!strcmp(N_nat.hit[k].key, b[i].key)) { x = N_nat.hit[k].x + 36; y = N_nat.hit[k].y + 30; }
            n_touch(0, x, y); n_tap(x, y); draw();
            at = b[i].dir == 9 ? N_nat.max_y : b[i].dir == -9 ? 0 : n_clamp(at + (abs(b[i].dir) == 2 ? page : row) * (b[i].dir > 0 ? 1 : -1), N_nat.max_y);
            CHECK(N_sy == at, "%s: at %d, wanted %d", b[i].key, N_sy, at);
        }
    }
    /* a finger on a button is shown at once, before it lifts; scrolling away, or a touch on nothing, leaves the picture as it was */
    static uint8_t was[sizeof FB];
    mgr_set_param(N_m, "home_show", "1"); draw(); draw();
    memcpy(was, FB, sizeof FB);
    const nhit_t *h = NULL;
    for (int i = 0; i < N_nat.nhit; i++) if (!strcmp(N_nat.hit[i].key, "hk_open2")) h = &N_nat.hit[i];
    CHECK(h != NULL, "the Effects pad is there");
    if (h) {
        int x = h->x + h->w / 2, y = h->y + h->h / 2, out = 0, in = 0, hx = h->x, hy = h->y, hw = h->w, hh = h->h;
        n_touch(0, x, y);
        CHECK(n_press(FB, 1280, 738) == 1 && n_press(FB, 1280, 738) == 0, "the pad under the finger is drawn pressed, once");
        for (int i = 0; i < 1280 * 738; i++) if (memcmp(FB + i * 3, was + i * 3, 3)) { int px = i % 1280, py = i / 1280; if (px >= hx && px < hx + hw && py >= hy && py < hy + hh) in++; else out++; }
        CHECK(in > hw * hh / 2 && !out, "the pad, and only the pad (%d of %d, %d outside)", in, hw * hh, out);
        n_touch(1, x, y - 4); n_touch(1, x, y - 60);
        CHECK(n_press(FB, 1280, 738) == 1 && !memcmp(FB, was, 1280 * 738 * 3), "it scrolls: as it was");
        draw(); n_touch(0, 640, 3);
        if (!nat_at(&N_nat, 640, 3)) CHECK(n_press(FB, 1280, 738) == 0, "a touch on nothing shows nothing");
    }
    mgr_destroy(N_m);
    printf(bad ? "wheel_screen_test: %d FAILED\n" : "wheel_screen_test OK\n", bad);
    return bad != 0;
}
