/* Host test of modeslot/src/dispswap.c's pure parts (built with -DDS_TEST: no ioctl hook, no constructor) and src/pmframe.h's mapping. */
#define DS_TEST 1
#include "../modeslot/src/dispswap.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    (void)ds_atomic;   /* the live path is not run on the host */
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
    printf(fails ? "dispswap_test: %d FAILED\n" : "dispswap_test OK\n", fails);
    return fails != 0;
}
