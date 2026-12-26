/* Host test of shim/src/dispswap.c's pure parts (built with -DDS_TEST: no ioctl hook, no constructor) and src/pmframe.h's mapping. */
#define DS_TEST 1
#include "../shim/src/dispswap.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* the shared frame: what arrives on the panel is what pm_fill would have put there, for every rotation, on a smaller panel, and when the shim missed frames */
static void raw_test(void) {
    enum { W = 1280, H = 800 };
    static const struct { int rot, bw, bh; } p[] = { {0, 1280, 800}, {180, 1280, 800}, {90, 800, 1280}, {270, 800, 1280}, {0, 800, 480}, {180, 800, 480}, {90, 480, 800}, {270, 480, 800} };
    uint8_t *fb = malloc(W * H * 3), *was = calloc(W * H, 3);
    uint32_t *px = malloc(W * H * 4);
    const char *path = "/tmp/pm_raw_test.raw";
    unlink(path);
    pm_raw_t none = {0};
    CHECK(pm_raw_wait(&none, path, 1) == -1, "no file: says so");
    pm_raw_file_t *f = pm_raw_map(path, 1, NULL);
    CHECK(f != NULL, "the shared frame is made");
    if (!f) return;
    for (unsigned k = 0; k < sizeof p / sizeof *p; k++) {
        int pitch = p[k].bw * 4 + 64;
        size_t size = (size_t)pitch * p[k].bh;
        uint8_t *a = calloc(1, size), *b = calloc(1, size);
        pm_raw_t r = {0};
        for (int i = 0; i < W * H * 3; i++) fb[i] = (uint8_t)(i * 7 + i / 911 + k);
        for (int step = 0; step < 6; step++) {
            if (step) for (int y = step * 90; y < step * 90 + 33; y++) memset(fb + (y * W + step * 111) * 3, step * 40, 150 * 3);
            int n = pm_raw_put(f, fb, was, W, H, step == 0);
            CHECK(step ? n > 0 && n < 40 : n == PM_CELLS_X * PM_CELLS_Y, "only what changed is sent (%d cells)", n);
            CHECK(pm_raw_put(f, fb, was, W, H, 0) == 0, "the same frame again: nothing");
            if (step == 2 || step == 3) continue;   /* the shim was busy: it missed these */
            CHECK(pm_raw_wait(&r, path, 1) == 1, "a new frame is seen");
            pm_raw_show(&r, p[k].rot, a, pitch, p[k].bw, p[k].bh);
            CHECK(pm_raw_wait(&r, path, 1) == 0, "and seen once");
            for (int i = 0; i < W * H; i++) px[i] = (uint32_t)fb[i * 3] << 16 | (uint32_t)fb[i * 3 + 1] << 8 | fb[i * 3 + 2];
            pm_fill(px, W, H, p[k].rot, b, pitch, p[k].bw, p[k].bh);
            CHECK(!memcmp(a, b, size), "rotation %d on %dx%d, step %d: the same picture", p[k].rot, p[k].bw, p[k].bh, step);
        }
        if (r.f) munmap(r.f, sizeof *r.f);
        free(a); free(b);
    }
    munmap(f, sizeof *f); unlink(path); free(fb); free(was); free(px);
}
/* an MPC that draws nothing makes no commits: opening and closing the page changes the plane all the same */
static uint32_t on_plane; static int commits, refuse;
static int fake_ioctl(int fd, unsigned long req, ...) {
    va_list ap; va_start(ap, req); struct drm_mode_atomic *a = va_arg(ap, void *); va_end(ap);
    CHECK(fd == 7 && req == IOC_ATOMIC, "only commits, on MPC's file");
    commits++;
    if (refuse) { errno = EBUSY; return -1; }
    uint64_t *v = ds_find(a, 34, 100);
    if (v && !(a->flags & DRM_MODE_ATOMIC_TEST_ONLY)) on_plane = (uint32_t)*v;
    return 0;
}
static void gate(int open) { if (open) { FILE *f = fopen(D.gate, "w"); if (f) fclose(f); } else unlink(D.gate); }
static void idle_test(void) {
    uint32_t obj = 34, cnt = 1, prop = 100;
    uint64_t val = 50;
    struct drm_mode_atomic a = {0, 1, (uintptr_t)&obj, (uintptr_t)&cnt, (uintptr_t)&prop, (uintptr_t)&val, 0, 0};
    real_ioctl = fake_ioctl;
    memset(&D, 0, sizeof D);
    D.ready = 1; D.plane = 34; D.fbprop = 100; D.fb = 65;
    snprintf(D.gate, sizeof D.gate, "/tmp/pm_gate_test");
    gate(0);
    ds_sync(1);
    CHECK(!commits, "before MPC's first picture: nothing");
    CHECK(!ds_atomic(7, &a) && on_plane == 50 && !D.shown, "MPC's picture");
    gate(1); ds_sync(1);
    CHECK(on_plane == 65 && D.shown, "the page opens without MPC (plane %u)", on_plane);
    int n = commits; ds_sync(1);
    CHECK(commits == n, "once");
    val = 51;
    CHECK(!ds_atomic(7, &a) && on_plane == 65 && val == 51, "MPC draws under it: the page stays, MPC's request is as it was");
    gate(0); ds_sync(0);
    CHECK(on_plane == 51 && !D.shown, "it closes without MPC: MPC's last picture (plane %u)", on_plane);
    gate(1); a.flags = DRM_MODE_ATOMIC_TEST_ONLY;
    CHECK(!ds_atomic(7, &a) && !D.shown, "a test commit shows nothing");
    a.flags = 0;
    CHECK(!ds_atomic(7, &a) && D.shown && on_plane == 65, "MPC's own commit opens it too");
    refuse = 1; gate(0); n = commits;
    for (int i = 0; i < 100; i++) ds_sync(0);
    CHECK(commits - n == 40 && D.shown, "refused: it stops trying (%d)", commits - n);
    refuse = 0;
    CHECK(!ds_atomic(7, &a) && !D.shown && on_plane == 51, "and MPC's next picture closes it");
    gate(0);
    memset(&D, 0, sizeof D); real_ioctl = NULL;
}
int main(void) {
    raw_test();
    idle_test();
    (void)ds_atomic; (void)ds_touch;   /* the live path is not run on the host */
    /* an atomic request: three objects (crtc 82, plane 34 with FB_ID 100 / CRTC_ID 101 / clips 105, plane 40) */
    uint32_t objs[3] = {82, 34, 40}, cnt[3] = {2, 3, 1};
    uint32_t props[6] = {7, 8, 100, 101, 105, 100};   /* crtc: 7 8 | plane 34: 100 101 105 | plane 40: 100 */
    uint64_t vals[6] = {1, 2, 555, 82, 77, 999};
    struct drm_mode_atomic a = {0, 3, (uintptr_t)objs, (uintptr_t)cnt, (uintptr_t)props, (uintptr_t)vals, 0, 0};
    CHECK(ds_find(&a, 34, 100) == &vals[2] && *ds_find(&a, 34, 100) == 555, "plane 34 FB_ID");
    CHECK(ds_find(&a, 40, 100) == &vals[5] && *ds_find(&a, 40, 100) == 999, "another plane's property with the same id is its own");
    CHECK(ds_find(&a, 82, 7) == &vals[0] && ds_find(&a, 82, 8) == &vals[1], "crtc properties");
    CHECK(!ds_find(&a, 34, 9) && !ds_find(&a, 99, 100) && !ds_find(&a, 40, 101), "absent: NULL");

    ds_t d = {0};
    d.plane = 34; d.fbprop = 100; d.clipsprop = 105; d.fb = 4242;
    uint64_t before[6];
    memcpy(before, vals, sizeof vals);
    ds_undo_t u;
    CHECK(ds_swap(&a, &d, &u) == 1 && vals[2] == 4242 && vals[4] == 0, "swap: FB_ID ours, clips zero");
    CHECK(vals[0] == before[0] && vals[1] == before[1] && vals[3] == before[3] && vals[5] == before[5], "swap touches only the plane's two values");
    ds_restore(&u);
    CHECK(!memcmp(before, vals, sizeof vals), "restore: MPC's values back exactly");
    a.flags = DRM_MODE_ATOMIC_ALLOW_MODESET;
    CHECK(ds_swap(&a, &d, &u) == 0 && !memcmp(before, vals, sizeof vals), "a modeset commit is never touched");
    a.flags = 0;
    vals[2] = 4242;   /* already ours */
    CHECK(ds_swap(&a, &d, &u) == 0, "already ours: nothing to do");
    vals[2] = 555;
    d.plane = 35;
    CHECK(ds_swap(&a, &d, &u) == 0 && !u.fb, "plane not in the request: nothing to do");

    /* the mapping: a page through every rotation, touch back, corners */
    enum { W = 1280, H = 800 };
    uint32_t *px = calloc((size_t)W * H, 4);
    int rots[4] = {0, 90, 180, 270};
    for (int r = 0; r < 4; r++) {
        int rot = rots[r], bw = rot == 90 || rot == 270 ? H : W, bh = rot == 90 || rot == 270 ? W : H;
        uint32_t *buf = calloc((size_t)bw * bh, 4);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) px[y * W + x] = (uint32_t)(y * W + x + 1);   /* every pixel distinct */
        pm_fill(px, W, H, rot, (uint8_t *)buf, bw * 4, bw, bh);
        int bad = 0;
        for (int by = 0; by < bh && !bad; by++)
            for (int bx = 0; bx < bw; bx++) {
                int x, y;
                pm_to_page(rot, bw, bh, bx, by, &x, &y);
                if (x < 0 || y < 0 || x >= W || y >= H || buf[(size_t)by * bw + bx] != px[y * W + x]) { bad = 1; CHECK(0, "rot %d: buffer (%d,%d) is not page (%d,%d)", rot, bx, by, x, y); break; }
            }
        CHECK(!bad, "rot %d: touch back-mapping agrees with the picture", rot);
        free(buf);
    }
    free(px);

    /* touch: a finger down, dragged and lifted on the turned panel gives the page's messages at the page points it touched */
    {
        int rot = 90, bw = 800, bh = 1280;
        touch_t t = {.fd = -1, .x0 = 0, .x1 = 4095, .y0 = 0, .y1 = 4095};   /* the panel's own axis ranges, as touch_find reads them */
        int px_[3][2] = {{100, 200}, {640, 400}, {1200, 760}}, lx = -1, ly = -1;
        const char *want[3] = {"down", "drag", "up"};
        for (int i = 0; i < 3; i++) {
            int bx, by;
            pm_to_buf(rot, bw, bh, px_[i][0], px_[i][1], &bx, &by);
            struct input_event e[4] = {{.type = EV_ABS, .code = ABS_MT_POSITION_X, .value = (bx * 4096 + 2048) / bw}, {.type = EV_ABS, .code = ABS_MT_POSITION_Y, .value = (by * 4096 + 2048) / bh},
                                       {.type = EV_ABS, .code = ABS_MT_TRACKING_ID, .value = i == 2 ? -1 : 7}, {.type = EV_SYN, .code = SYN_REPORT}};
            int done = 0;
            for (int k = 0; k < 4; k++) done |= pm_touch_feed(&t, &e[k]);
            char m[40];
            int n = pm_touch_msg(&t, rot, bw, bh, &lx, &ly, m, sizeof m), x, y;
            CHECK(done && n > 0 && !strncmp(m, want[i], strlen(want[i])), "touch %d: message '%s', wanted %s", i, m, want[i]);
            CHECK(sscanf(m + strlen(want[i]), "%d %d", &x, &y) == 2 && abs(x - px_[i][0]) <= 2 && abs(y - px_[i][1]) <= 2, "touch %d: page point in '%s', wanted %d,%d", i, m, px_[i][0], px_[i][1]);
        }
        struct input_event idle = {.type = EV_SYN, .code = SYN_REPORT};
        char m[40];
        CHECK(pm_touch_feed(&t, &idle) && pm_touch_msg(&t, rot, bw, bh, &lx, &ly, m, sizeof m) == 0, "no finger, no message");
    }

    /* EXIT: a touch that starts on the button is the shim's, and lifting on it leaves; one that slides off does not */
    {
        int back = 0;
        CHECK(ds_route(&back, 1, 0, 300, 300) == 0 && ds_route(&back, 1, 1, 310, 310) == 0 && ds_route(&back, 0, 1, 310, 310) == 0, "a touch on the page goes to the page");
        CHECK(ds_route(&back, 1, 0, 1200, 770) == 1 && ds_route(&back, 1, 1, 1210, 770) == 1, "down on EXIT: kept from the page");
        CHECK(ds_route(&back, 0, 1, 1210, 770) == 2, "lifted on EXIT: leave");
        CHECK(ds_route(&back, 1, 0, 1200, 770) == 1 && ds_route(&back, 0, 1, 300, 300) == 1, "slid off EXIT before lifting: no leave, and not sent to the page");
        CHECK(ds_route(&back, 1, 0, 300, 300) == 0, "the next touch is the page's again");
        CHECK(pm_in_back(1065, 738) && pm_in_back(1279, 799) && !pm_in_back(1064, 770) && !pm_in_back(1200, 737), "EXIT is the last slot of the tab bar");
    }
    printf(fails ? "dispswap_test: %d FAILED\n" : "dispswap_test OK\n", fails);
    return fails != 0;
}
