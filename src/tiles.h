/* The Plugin Manager's thumbnails, 3.0 (DESIGN.md "The native screen for 3.0"): the site publishes per plugin two raw tiles,
 * tiles/<id>.<s|l>.<hash>.pmt, and tiles/index.json {"format":"PMT1","small":[w,h],"large":[w,h],"tiles":{id:[small hash, large hash]}}.
 * A tile is "PMT1", width and height (16-bit little endian), then width x height pixels of RGB565 little endian: no image decoder.
 * This file is the part that needs no engine: the strict reader of that index, the check of a tile and its conversion to RGB, and a small
 * least-recently-used cache of converted tiles. Everything in a downloaded file is checked here before it is used. */
#ifndef PM_TILES_H
#define PM_TILES_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TILE_MAXDIM 512
#define TILE_MAXIDS 4000
typedef struct { char id[40]; char h[2][13]; } tile_ent_t;
typedef struct { tile_ent_t *e; int n; } tile_idx_t;

static int tile_idok(const char *s, size_t n) {
    if (n < 1 || n > 39) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')) return 0;
    }
    return s[0] != '.';
}
static int tile_hashok(const char *s) {
    for (int i = 0; i < 12; i++) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return 0;
    return s[12] == '"';
}
static int tile_cmp(const void *a, const void *b) { return strcmp(((const tile_ent_t *)a)->id, ((const tile_ent_t *)b)->id); }

/* Reads the "tiles" object of an index (the form tools/catalog_proto/build.py writes: "id":["hash12","hash12"], no spaces). An entry with an
 * unsafe id or a hash that is not 12 hex digits is skipped, never used; at most TILE_MAXIDS. Returns the count, or -1 when there is no
 * tiles object or the format is not PMT1. x->e is allocated (free it), sorted by id. */
static int tiles_parse(const char *json, tile_idx_t *x) {
    x->e = NULL; x->n = 0;
    if (!json || !strstr(json, "\"format\":\"PMT1\"")) return -1;
    const char *p = strstr(json, "\"tiles\":{");
    if (!p) return -1;
    p += 9;
    x->e = calloc(TILE_MAXIDS, sizeof *x->e);
    if (!x->e) return -1;
    while (*p == '"' && x->n < TILE_MAXIDS) {
        const char *q = strchr(p + 1, '"');
        if (!q) break;
        size_t idn = (size_t)(q - p - 1);
        if (strncmp(q, "\":[\"", 4)) break;
        const char *h1 = q + 4, *h2 = NULL;
        int good = tile_idok(p + 1, idn);
        if (strlen(h1) < 13 || !tile_hashok(h1)) good = 0;
        if (strncmp(h1 + 12, "\",\"", 3)) break;
        h2 = h1 + 15;
        if (strlen(h2) < 14 || !tile_hashok(h2) || strncmp(h2 + 12, "\"]", 2)) break;
        if (good) {
            tile_ent_t *e = &x->e[x->n++];
            memcpy(e->id, p + 1, idn);
            memcpy(e->h[0], h1, 12);
            memcpy(e->h[1], h2, 12);
        }
        p = h2 + 14;
        if (*p == ',') p++;
    }
    qsort(x->e, (size_t)x->n, sizeof *x->e, tile_cmp);
    return x->n;
}
static const tile_ent_t *tiles_find(const tile_idx_t *x, const char *id) {
    tile_ent_t k;
    memset(&k, 0, sizeof k);
    snprintf(k.id, sizeof k.id, "%s", id);
    return x->e ? bsearch(&k, x->e, (size_t)x->n, sizeof *x->e, tile_cmp) : NULL;
}

/* A tile's header and length: 0 when it is a good PMT1 of at most TILE_MAXDIM each way, with w and h set */
static int tile_valid(const uint8_t *d, size_t n, int *w, int *h) {
    if (n < 8 || memcmp(d, "PMT1", 4)) return -1;
    int tw = d[4] | d[5] << 8, th = d[6] | d[7] << 8;
    if (tw < 1 || th < 1 || tw > TILE_MAXDIM || th > TILE_MAXDIM || n != 8 + (size_t)tw * th * 2) return -1;
    *w = tw; *h = th;
    return 0;
}
/* RGB565 to RGB888 (the low bits are the high bits again, so white stays white); rgb holds w x h x 3 bytes */
static void tile_to_rgb(const uint8_t *d, int w, int h, uint8_t *rgb) {
    for (size_t i = 0; i < (size_t)w * h; i++) {
        unsigned v = d[8 + 2 * i] | d[9 + 2 * i] << 8;
        unsigned r = v >> 11, g = v >> 5 & 63, b = v & 31;
        rgb[3 * i] = (uint8_t)(r << 3 | r >> 2);
        rgb[3 * i + 1] = (uint8_t)(g << 2 | g >> 4);
        rgb[3 * i + 2] = (uint8_t)(b << 3 | b >> 2);
    }
}

/* Converted tiles in memory, the least recently used one replaced. The key names the file (id, size, hash), so a changed picture is a miss. */
#define TCACHE_N 48
typedef struct { char key[100]; int w, h; uint8_t *rgb; unsigned used; } tcache_ent_t;
typedef struct { tcache_ent_t e[TCACHE_N]; unsigned clock; } tcache_t;
static const tcache_ent_t *tcache_get(tcache_t *c, const char *key) {
    for (int i = 0; i < TCACHE_N; i++)
        if (c->e[i].rgb && !strcmp(c->e[i].key, key)) { c->e[i].used = ++c->clock; return &c->e[i]; }
    return NULL;
}
static const tcache_ent_t *tcache_put(tcache_t *c, const char *key, int w, int h, uint8_t *rgb) {   /* takes rgb */
    int v = 0;
    for (int i = 0; i < TCACHE_N; i++) {
        if (!c->e[i].rgb) { v = i; break; }
        if (c->e[i].used < c->e[v].used) v = i;
    }
    free(c->e[v].rgb);
    snprintf(c->e[v].key, sizeof c->e[v].key, "%s", key);
    c->e[v].w = w; c->e[v].h = h; c->e[v].rgb = rgb; c->e[v].used = ++c->clock;
    return &c->e[v];
}
static void tcache_free(tcache_t *c) { for (int i = 0; i < TCACHE_N; i++) { free(c->e[i].rgb); c->e[i].rgb = NULL; } }
#endif
