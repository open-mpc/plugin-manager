/* Host test of src/tiles.h: the index reader (also with hostile input), the tile check, RGB565 conversion, the cache. */
#include <stdio.h>
#include "../src/tiles.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main(void) {
    const char *idx = "{\"format\":\"PMT1\",\"large\":[224,112],\"small\":[136,68],\"tiles\":{\"alpha\":[\"0123456789ab\",\"fedcba987654\"],"
                      "\"beta-2\":[\"aaaaaaaaaaaa\",\"bbbbbbbbbbbb\"],\"bad id\":[\"aaaaaaaaaaaa\",\"bbbbbbbbbbbb\"],\"../x\":[\"aaaaaaaaaaaa\",\"bbbbbbbbbbbb\"],"
                      "\"upper\":[\"AAAAAAAAAAAA\",\"bbbbbbbbbbbb\"],\"zed\":[\"111111111111\",\"222222222222\"],\"short\":[\"abc\",\"bbbbbbbbbbbb\"],\"after\":[\"111111111111\",\"222222222222\"]}}";
    tile_idx_t x;
    int n = tiles_parse(idx, &x);
    CHECK(n == 3, "three good entries, the unsafe ones skipped: %d", n);
    const tile_ent_t *e = tiles_find(&x, "alpha");
    CHECK(e && !strcmp(e->h[0], "0123456789ab") && !strcmp(e->h[1], "fedcba987654"), "alpha's hashes");
    CHECK(tiles_find(&x, "zed") && tiles_find(&x, "beta-2") && !tiles_find(&x, "after") && !tiles_find(&x, "bad id") && !tiles_find(&x, "../x") && !tiles_find(&x, "short") && !tiles_find(&x, "upper") && !tiles_find(&x, "nope"),
          "lookups: good found; skipped, unknown, and anything after a broken entry not");
    free(x.e);
    CHECK(tiles_parse("{\"format\":\"PMT2\",\"tiles\":{}}", &x) == -1 && tiles_parse("{\"tiles\":{}}", &x) == -1 && tiles_parse("{\"format\":\"PMT1\"}", &x) == -1 && tiles_parse(NULL, &x) == -1, "wrong format or no tiles object");
    free(x.e);
    CHECK(tiles_parse("{\"format\":\"PMT1\",\"tiles\":{}}", &x) == 0, "an empty index");
    free(x.e);
    const char *trunc[] = { "{\"format\":\"PMT1\",\"tiles\":{\"a\":[\"0123456789ab\",\"fedcba98", "{\"format\":\"PMT1\",\"tiles\":{\"a", "{\"format\":\"PMT1\",\"tiles\":{\"a\":[\"0123456789ab\"", "{\"format\":\"PMT1\",\"tiles\":{\"" };
    for (unsigned i = 0; i < sizeof trunc / sizeof *trunc; i++) { int r = tiles_parse(trunc[i], &x); CHECK(r <= 0, "truncated input %u gives no entry (%d)", i, r); free(x.e); }
    /* many entries: capped */
    char *big = malloc(400000), *p = big;
    p += sprintf(p, "{\"format\":\"PMT1\",\"tiles\":{");
    for (int i = 0; i < 4100; i++) p += sprintf(p, "%s\"id%d\":[\"0123456789ab\",\"0123456789ab\"]", i ? "," : "", i);
    strcpy(p, "}}");
    CHECK(tiles_parse(big, &x) == TILE_MAXIDS, "capped at %d", TILE_MAXIDS);
    free(x.e); free(big);
    /* a tile */
    uint8_t t[8 + 2 * 2 * 2] = { 'P', 'M', 'T', '1', 2, 0, 2, 0, 0x00, 0xF8, 0xE0, 0x07, 0x1F, 0x00, 0xFF, 0xFF };   /* red, green, blue, white */
    int w, h;
    CHECK(!tile_valid(t, sizeof t, &w, &h) && w == 2 && h == 2, "a good tile");
    uint8_t rgb[12];
    tile_to_rgb(t, 2, 2, rgb);
    CHECK(rgb[0] == 255 && rgb[1] == 0 && rgb[2] == 0 && rgb[3] == 0 && rgb[4] == 255 && rgb[5] == 0 && rgb[6] == 0 && rgb[7] == 0 && rgb[8] == 255 && rgb[9] == 255 && rgb[10] == 255 && rgb[11] == 255,
          "RGB565 to RGB: red, green, blue and white come out full");
    CHECK(tile_valid(t, sizeof t - 1, &w, &h) < 0, "a short file");
    uint8_t u[sizeof t + 1]; memcpy(u, t, sizeof t); u[sizeof t] = 0;
    CHECK(tile_valid(u, sizeof u, &w, &h) < 0, "a long file");
    memcpy(u, t, sizeof t); u[0] = 'X';
    CHECK(tile_valid(u, sizeof t, &w, &h) < 0, "a wrong magic");
    memcpy(u, t, sizeof t); u[5] = 4;   /* width 1026 */
    CHECK(tile_valid(u, sizeof t, &w, &h) < 0, "a width over the limit");
    memcpy(u, t, sizeof t); u[4] = 0; u[5] = 0;
    CHECK(tile_valid(u, sizeof t, &w, &h) < 0 && tile_valid(t, 4, &w, &h) < 0, "zero width, and shorter than a header");
    /* the cache */
    static tcache_t c;
    char key[80];
    for (int i = 0; i < TCACHE_N + 10; i++) {
        snprintf(key, sizeof key, "k%d", i);
        tcache_put(&c, key, 1, 1, calloc(3, 1));
        if (i == 5) CHECK(tcache_get(&c, "k0"), "k0 is still there early");
        tcache_get(&c, "k0");   /* kept in use, so it is never the one replaced */
    }
    CHECK(tcache_get(&c, "k0") && !tcache_get(&c, "k1") && tcache_get(&c, "k57"), "least recently used goes, the one in use stays");
    tcache_free(&c);
    printf(bad ? "tiles_test: %d FAILED\n" : "tiles_test OK\n", bad);
    return bad != 0;
}
