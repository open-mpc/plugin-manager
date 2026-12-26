/* src/pmwheel.h: the data wheel is taken out of the control surface's MIDI and counted; everything else passes through byte for byte. */
#include <stdio.h>
#include <string.h>
#include "../src/pmwheel.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* feed `in` in pieces of `piece` bytes; the output and the clicks must not depend on where the reads are cut */
static void run(const char *what, const unsigned char *in, int n, const unsigned char *want, int nwant, int wsteps) {
    for (int piece = 1; piece <= n; piece++) {
        pm_wheel_t w;
        memset(&w, 0, sizeof w);
        unsigned char out[256];
        int o = 0, steps = 0;
        for (int i = 0; i < n; i += piece) {
            int m = n - i < piece ? n - i : piece, got = pm_wheel_filter(&w, in + i, m, out + o, &steps);
            CHECK(got <= m + PM_WHEEL_SPARE, "%s, pieces of %d: %d bytes out of %d read", what, piece, got, m);
            o += got;
        }
        CHECK(o == nwant && !memcmp(out, want, nwant) && steps == wsteps, "%s, pieces of %d: %d bytes (want %d), %d clicks (want %d)", what, piece, o, nwant, steps, wsteps);
    }
}

#define RUN(what, in, want, steps) run(what, in, (int)sizeof in, want, (int)sizeof want, steps)

int main(void) {
    {   /* clicks both ways, a note and a Q-Link between them */
        unsigned char in[] = {0xB0, 100, 1, 0x90, 36, 127, 0xB0, 100, 127, 0xB0, 16, 1, 0xB0, 100, 3, 0x80, 36, 0};
        unsigned char want[] = {0x90, 36, 127, 0xB0, 16, 1, 0x80, 36, 0};
        RUN("mixed", in, want, 1 - 1 + 3);
    }
    {   /* controller 100 on another channel is not the wheel */
        unsigned char in[] = {0xB1, 100, 1}, want[] = {0xB1, 100, 1};
        RUN("channel 2", in, want, 0);
    }
    {   /* running status: the message after a taken wheel click gets its status back; others stay as they were */
        unsigned char in[] = {0xB0, 100, 1, 16, 5, 17, 6}, want[] = {0xB0, 16, 5, 17, 6};
        RUN("running after the wheel", in, want, 1);
        unsigned char in2[] = {0xB0, 16, 1, 100, 127, 100, 127, 17, 2}, want2[] = {0xB0, 16, 1, 0xB0, 17, 2};
        RUN("wheel inside a run", in2, want2, -2);
    }
    {   /* sysex and real time pass; a clock byte inside a wheel message does not break it */
        unsigned char in[] = {0xF0, 1, 2, 3, 0xF7, 0xB0, 0xF8, 100, 2, 0xC0, 5}, want[] = {0xF0, 1, 2, 3, 0xF7, 0xF8, 0xC0, 5};
        RUN("sysex and clock", in, want, 2);
    }
    {   /* a mode button leaves; a release, another button and a pad on channel 10 do not; all pass through */
        static const struct { unsigned char m[3]; int leave; } t[] = { {{0x90, 123, 127}, 1}, {{0x90, 52, 127}, 1}, {{0x90, 12, 1}, 1}, {{0x90, 121, 127}, 1},
            {{0x90, 123, 0}, 0}, {{0x80, 123, 127}, 0}, {{0x90, 82, 127}, 0}, {{0x99, 52, 127}, 0} };
        for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
            pm_wheel_t w;
            memset(&w, 0, sizeof w);
            w.model = pm_model_of("Akai Professional MPC Live III\n");
            unsigned char out[8];
            int steps = 0, n = pm_wheel_filter(&w, t[i].m, 3, out, &steps);
            CHECK(n == 3 && !memcmp(out, t[i].m, 3) && w.leave == t[i].leave && !steps, "button %02x %d %d: leave %d", t[i].m[0], t[i].m[1], t[i].m[2], w.leave);
        }
    }
    {   /* the wheel's press and release are taken and counted once, also inside a running-status run */
        unsigned char in[] = {0x90, 111, 127, 0x80, 111, 0, 0x90, 58, 127, 58, 0, 36, 5}, want[] = {0x90, 36, 5};
        RUN("wheel press", in, want, 0);
        pm_wheel_t w;
        memset(&w, 0, sizeof w);
        unsigned char out[32];
        int steps = 0;
        pm_wheel_filter(&w, in, sizeof in, out, &steps);
        CHECK(w.press == 2 && !w.leave, "two presses (%d), no leaving", w.press);
    }
    {   /* each model's own notes */
        static const struct { const char *model; unsigned char note; int leave, press; } t[] = {
            { "Akai Professional Force", 2, 1, 0 }, { "Akai Professional Force", 123, 0, 0 }, { "Akai Professional Force", 111, 0, 1 }, { "Akai Professional Force", 58, 0, 0 },
            { "Akai Professional MPC Live III", 123, 1, 0 }, { "Akai Professional MPC Live III", 111, 0, 1 }, { "Akai Professional MPC One+", 123, 1, 0 },
            { "Akai Professional MPC One", 12, 0, 0 }, { "Akai Professional MPC X SE", 52, 1, 0 }, { "Akai Professional MPC Touch", 52, 1, 0 },
            { "Some Other Thing", 123, 1, 0 }, { "", 52, 1, 0 } };
        for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
            pm_wheel_t w;
            memset(&w, 0, sizeof w);
            w.model = pm_model_of(t[i].model);
            unsigned char in[] = {0x90, t[i].note, 127}, out[8];
            int steps = 0;
            pm_wheel_filter(&w, in, 3, out, &steps);
            CHECK(w.leave == t[i].leave && w.press == t[i].press, "%s note %d: leave %d press %d", t[i].model, t[i].note, w.leave, w.press);
        }
        CHECK(!strcmp(pm_model_of("Akai Professional MPC Key 61")->model, "mpc-key-61") && !pm_model_of("x")->model[0], "model names");
    }
    if (fails) { printf("wheel_test: %d FAILED\n", fails); return 1; }
    puts("wheel_test OK");
    return 0;
}
