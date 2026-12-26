/* Host test of src/ui.h: text width and the ellipsis, the chips' layout (wrapping, row limit, hit testing), the rounded boxes and a blit.
 * Writes /tmp/ui_test.ppm for a look. Run from the project folder. */
#include <assert.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../src/ui.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int px(ui_t *u, int x, int y) { uint8_t *d = u->fb + ((size_t)y * u->W + x) * 3; return d[0] << 16 | d[1] << 8 | d[2]; }
int main(void) {
    ui_t u = { .W = 1280, .H = 800 };
    u.fb = calloc((size_t)u.W * u.H, 3);
    CHECK(!ui_font_load(&u, "vst/TitilliumWeb-SemiBold.ttf", "vst/TitilliumWeb-Bold.ttf"), "fonts load");
    /* text */
    float w1 = ui_text_w(&u, 0, 22, "Distortion", NULL), w2 = ui_text_w(&u, 0, 22, "Distortion Distortion", NULL), w3 = ui_text_w(&u, 0, 44, "Distortion", NULL);
    CHECK(w1 > 40 && w2 > w1 * 1.9f && w3 > w1 * 1.9f && w3 < w1 * 2.1f, "text widths %.1f %.1f %.1f", w1, w2, w3);
    char cut[64];
    float fw = ui_fit(&u, 0, 22, "A very long plugin name that cannot fit here", 150, cut, sizeof cut);
    CHECK(fw <= 150.5f && strlen(cut) > 5 && !strcmp(cut + strlen(cut) - 3, "..."), "ellipsis: '%s' %.1f", cut, fw);
    CHECK(ui_fit(&u, 0, 22, "Short", 150, cut, sizeof cut) < 150 && !strcmp(cut, "Short"), "a short text is kept");
    CHECK(ui_text_w(&u, 0, 22, "Caf\xc3\xa9", NULL) > ui_text_w(&u, 0, 22, "Caf", NULL), "UTF-8 is read as characters");
    /* boxes */
    ui_fill(&u, 0, 0, 1280, 800, 0x0c0c0d);
    ui_rrect(&u, 100, 100, 200, 60, 20, 0xe0342c, 0);
    CHECK(px(&u, 200, 130) == 0xe0342c, "box centre %06x", px(&u, 200, 130));
    CHECK(px(&u, 100, 100) == 0x0c0c0d, "the corner pixel is outside the arc %06x", px(&u, 100, 100));
    CHECK(px(&u, 120, 100) == 0xe0342c || (px(&u, 120, 100) >> 16) > 0x80, "the straight edge is filled %06x", px(&u, 120, 100));
    ui_rrect(&u, 400, 100, 200, 60, 30, 0x3a3c41, 2);
    CHECK(px(&u, 500, 130) == 0x0c0c0d && px(&u, 500, 101) != 0x0c0c0d, "a ring is hollow: centre %06x top %06x", px(&u, 500, 130), px(&u, 500, 101));
    /* chips */
    const char *names[] = { "All styles", "Distortion", "Delay", "Reverb", "Compressor", "Chorus", "Flanger", "Phaser", "Lo-fi", "Filter", "Saturation", "Pitch shifter" };
    ui_chip_t c[12];
    for (int i = 0; i < 12; i++) { memset(&c[i], 0, sizeof c[i]); snprintf(c[i].label, sizeof c[i].label, "%s", names[i]); c[i].count = (i + 1) * 7; c[i].on = i == 1; }
    int shown = ui_chips_layout(&u, c, 12, 24, 600, 1232, 36, 16, 10, 20, 3);
    CHECK(shown == 12, "all twelve chips fit in three rows (%d)", shown);
    int rows = 0;
    for (int i = 0; i < 12; i++) { CHECK(c[i].x >= 24 && c[i].x + c[i].w <= 24 + 1232, "chip %d inside the width", i); if (c[i].y > 600 + rows * 46) rows++; }
    CHECK(c[0].x == 24 && c[0].y == 600, "the first chip starts the first row");
    for (int i = 1; i < 12; i++) if (c[i].y == c[i - 1].y) CHECK(c[i].x >= c[i - 1].x + c[i - 1].w + 10, "chips %d and %d do not touch", i - 1, i);
    CHECK(c[11].y > c[0].y, "the twelfth chip wrapped to a later row (y %d)", c[11].y);
    ui_chip_t d[12];
    memcpy(d, c, sizeof d);
    shown = ui_chips_layout(&u, d, 12, 24, 600, 500, 36, 16, 10, 20, 2);
    CHECK(shown > 0 && shown < 12, "a narrow area with two rows shows some: %d", shown);
    for (int i = 0; i < 12; i++) CHECK(!d[i].shown || d[i].y < 600 + 2 * 46, "chip %d within two rows", i);
    CHECK(ui_chip_at(d, 12, d[11].x + 1, d[11].y + 1) == -1 || d[11].shown, "a chip that is not shown cannot be hit");
    ui_chips_draw(&u, c, 12, 16, 20, 0x151517, 0x3a3c41, 0xf0a830, 0xececed, 0x9da1a7);
    CHECK(ui_chip_at(c, 12, c[3].x + c[3].w / 2, c[3].y + 5) == 3 && ui_chip_at(c, 12, 2, 2) == -1 && ui_chip_at(c, 12, c[0].x + c[0].w + 2, c[0].y + 5) == -1,
          "hit testing: inside, outside and the gap");
    CHECK(px(&u, c[1].x + c[1].w - 4, c[1].y + c[1].h / 2) == 0xf0a830, "the chip that is on is filled with the accent");
    int lit = 0;
    for (int x = c[0].x; x < c[0].x + c[0].w; x++) for (int y = c[0].y; y < c[0].y + c[0].h; y++) lit += px(&u, x, y) == 0xececed || (px(&u, x, y) & 0xff) > 0xc0;
    CHECK(lit > 30, "a chip's label has text pixels (%d)", lit);
    /* blit */
    uint8_t tile[4 * 2 * 3];
    for (int i = 0; i < 8; i++) { tile[i * 3] = (uint8_t)(i < 4 ? 255 : 0); tile[i * 3 + 1] = 0; tile[i * 3 + 2] = (uint8_t)(i < 4 ? 0 : 255); }
    ui_blit_rgb(&u, tile, 4, 2, 800, 100, 40, 20);
    CHECK(px(&u, 801, 101) == 0xff0000 && px(&u, 839, 119) == 0x0000ff, "raw tile blit scales: %06x %06x", px(&u, 801, 101), px(&u, 839, 119));
    ui_blit_rgb(&u, tile, 4, 2, 1270, 790, 40, 20);   /* partly off the canvas: clipped, no crash */
    FILE *f = fopen("/tmp/ui_test.ppm", "wb");
    if (f) { fprintf(f, "P6\n%d %d\n255\n", u.W, u.H); fwrite(u.fb, 3, (size_t)u.W * u.H, f); fclose(f); }
    ui_free(&u);
    free(u.fb);
    printf(bad ? "ui_test: %d FAILED\n" : "ui_test OK\n", bad);
    return bad != 0;
}
