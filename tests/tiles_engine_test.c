/* The engine's side of the thumbnail tiles (manager.c tile_get / tile thread), against the fixture's tiles over file:// (tests/fixture.py).
 * Built like drive.c, with the engine included. */
#define _GNU_SOURCE
#include "../src/manager.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const tcache_ent_t *wait_tile(mgr_t *m, const char *id, int large) {
    const tcache_ent_t *t = NULL;
    for (int i = 0; i < 100 && !t; i++) { t = tile_get(m, id, large); if (!t) usleep(50000); }
    return t;
}
int main(void) {
    char ids[400] = "", tid[4][40];
    FILE *tf = fopen("/p/vst/build/tests/tile-ids.txt", "r");
    if (!tf || !fgets(ids, sizeof ids, tf) || sscanf(ids, "%39s %39s %39s %39s", tid[0], tid[1], tid[2], tid[3]) != 4) { printf("FAIL: no tile ids in the fixture\n"); return 1; }
    fclose(tf);
    system("[ -d /p/vst/build/tests/tiles.away ] && mv /p/vst/build/tests/tiles.away /p/vst/build/tests/tiles; rm -rf /tmp/openmpc-pm/tiles; mkdir -p /tmp/openmpc-pm");   /* a failed earlier run may have left the site away */
    setenv("PM_TILES_RAM", "1", 1);   /* the folder is WORK/tiles, whatever device the engine sees */
    mgr_t *m = mgr_create(NULL);
    CHECK(m != NULL, "engine");
    if (!m) return 1;
    CHECK(!tile_get(m, tid[0], 0), "no tile before the thread has the index");
    tiles_start(m);
    const tcache_ent_t *t0 = wait_tile(m, tid[0], 0);
    CHECK(t0 && t0->w == 136 && t0->h == 68 && t0->rgb[0] == 255 && t0->rgb[1] == 0 && t0->rgb[2] == 0, "small tile: %p", (void *)t0);
    const tcache_ent_t *t1 = wait_tile(m, tid[0], 1);
    CHECK(t1 && t1->w == 224 && t1->h == 112 && t1->rgb[0] == 0 && t1->rgb[1] == 255, "large tile: %p", (void *)t1);
    CHECK(wait_tile(m, tid[1], 0) != NULL, "the second plugin's small tile");
    CHECK(!system("ls /tmp/openmpc-pm/tiles/*.s.*.pmt >/dev/null 2>&1"), "the tiles are kept on disk");
    /* served from memory, then from disk after the memory copy is gone, without the network */
    system("mv /p/vst/build/tests/tiles /p/vst/build/tests/tiles.away");
    CHECK(tile_get(m, tid[0], 0) != NULL, "a second ask is answered from memory");
    if (m->tc) tcache_free(m->tc);
    CHECK(tile_get(m, tid[0], 0) != NULL, "and from the drive when the memory copy is gone (the site is not asked)");
    system("mv /p/vst/build/tests/tiles.away /p/vst/build/tests/tiles");
    for (int i = 0; i < 5; i++) { tile_get(m, tid[2], 0); tile_get(m, tid[3], 0); tile_get(m, "no-such-plugin", 0); usleep(100000); }
    usleep(800000);
    CHECK(!tile_get(m, tid[2], 0) && !tile_get(m, tid[3], 0) && !tile_get(m, "no-such-plugin", 0), "a cut-short tile, a missing one and an unknown id are not accepted");
    char f[400];
    snprintf(f, sizeof f, "ls /tmp/openmpc-pm/tiles/%s.s.*.pmt /tmp/openmpc-pm/tiles/*.part >/dev/null 2>&1", tid[2]);
    CHECK(system(f) != 0, "nothing of the cut-short tile was kept");
    mgr_destroy(m);
    /* started with the site out of reach (MPC starting before the network is up): a refresh brings the list, and so the pictures */
    system("rm -rf /tmp/openmpc-pm/tiles; mv /p/vst/build/tests/tiles /p/vst/build/tests/tiles.away");
    m = mgr_create(NULL);
    tiles_start(m);
    for (int i = 0; i < 200 && !m->loaded; i++) usleep(100000);
    usleep(500000);
    CHECK(!tile_get(m, tid[0], 0) && !m->tidx.n, "no list while the site is out of reach");
    system("mv /p/vst/build/tests/tiles.away /p/vst/build/tests/tiles");
    mgr_set_param(m, "refresh", "1"); mgr_set_param(m, "refresh", "0");
    CHECK(wait_tile(m, tid[0], 0) != NULL, "after a refresh the picture arrives");
    mgr_destroy(m);
    printf(bad ? "tiles_engine_test: %d FAILED\n" : "tiles_engine_test OK\n", bad);
    return bad != 0;
}
