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
    for (int i = 2; i < total; i++) { turn(1); hidden += !in_view() || (N_nat.sel_shelf >= 0 && (N_nat.sel_left < N_sx[N_nat.sel_shelf] || N_nat.sel_left + N_nat.sel_w > N_sx[N_nat.sel_shelf] + 1232)); }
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
    n_touch(0, 100, 400);
    CHECK(!N_nat.sel, "a finger takes the highlight away");
    n_touch(3, 0, 0); draw();
    CHECK(!N_v.det, "a press without a highlight does nothing");
    mgr_destroy(N_m);
    printf(bad ? "wheel_screen_test: %d FAILED\n" : "wheel_screen_test OK\n", bad);
    return bad != 0;
}
