/* The data wheel while the Manager is on the screen (shim/src/dispswap.c): its turns and presses are taken out of what MPC reads from its
 * control surface, and counted for the Manager's page (a highlight from card to card, and open). Else the hidden MPC would act on them too,
 * and change whatever it had selected. The wheel is controller 100 on channel 1, relative: 1..63 clockwise, 65..127 counter-clockwise, on
 * every model; its press and the buttons that change MPC's screen are notes on channel 1 that differ by model (src/pmbuttons.h). Everything
 * else passes through as it came. Pure, tested on the host: tests/wheel_test.c. */
#ifndef PM_WHEEL_H
#define PM_WHEEL_H
#include <stddef.h>
#include <string.h>
#include "pmbuttons.h"

#define PM_WHEEL_CC 100
#define PM_WHEEL_SPARE 3

typedef struct {
    unsigned char status;     /* the running status of the stream, 0 none */
    unsigned char msg[3];     /* the message being read: it may end in a later read */
    int len;                  /* bytes of it held back */
    int implied;              /* msg[0] is the running status, not a byte that was read */
    int lost;                 /* a wheel message that carried the status byte was taken out: the next one without its own gets it back */
    int leave;                /* a button that goes to another screen of MPC was pressed (the host clears it) */
    int press;                /* presses of the wheel taken out (the host counts them down) */
    const pm_model_t *model;  /* this MPC's notes (pm_model_of); NULL: MENU and MAIN as most models have them */
} pm_wheel_t;

/* This MPC's entry, from /proc/device-tree/model ("Akai Professional MPC Live III"). A model not in the list gets MENU and MAIN (123, 52: the
 * two notes swap on a One Gen2, so either way both leave) and the usual wheel press. */
static const pm_model_t *pm_model_of(const char *dt) {
    static const pm_model_t other = { "", { 58, 111 }, { 52, 123 } };
    static const char *const alias[][2] = { { "mpc-touch", "mpc-live" }, { "mpc-one+", "mpc-one" }, { "mpc-x-se", "mpc-x" } };
    char m[48];
    size_t k = 0;
    if (!strncmp(dt, "Akai Professional ", 18)) dt += 18;
    for (; *dt && *dt != '\n' && k + 1 < sizeof m; dt++) m[k++] = *dt == ' ' ? '-' : (*dt >= 'A' && *dt <= 'Z') ? *dt + 32 : *dt;
    m[k] = 0;
    if (strstr(m, "force")) strcpy(m, "force");
    for (unsigned i = 0; i < sizeof alias / sizeof *alias; i++) if (!strcmp(m, alias[i][0])) strcpy(m, alias[i][1]);
    for (unsigned i = 0; i < sizeof pm_models / sizeof *pm_models; i++) if (!strcmp(m, pm_models[i].model)) return &pm_models[i];
    return &other;
}
static int pm_has(const unsigned char *list, int n, unsigned char note) {
    for (int i = 0; i < n && list[i]; i++) if (list[i] == note) return 1;
    return 0;
}

static int pm_wheel_size(unsigned char st) {   /* the whole size of a channel or system common message */
    if (st >= 0xF0) return st == 0xF2 ? 3 : st == 0xF1 || st == 0xF3 ? 2 : 1;
    return (st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 ? 2 : 3;
}

/* in[0..n) as read, out what MPC gets (room for n + PM_WHEEL_SPARE bytes: a held part of a message, or a status byte put back). Returns the bytes written to out;
 * *steps gets the wheel clicks taken out added to it, clockwise positive. */
static int pm_wheel_filter(pm_wheel_t *w, const unsigned char *in, int n, unsigned char *out, int *steps) {
    int o = 0;
    for (int i = 0; i < n; i++) {
        unsigned char b = in[i];
        if (b >= 0xF8) { out[o++] = b; continue; }   /* real time: anywhere, at once */
        if (b & 0x80) {
            for (int k = w->implied && !w->lost; k < w->len; k++) out[o++] = w->msg[k];   /* a message cut short: as it was */
            w->len = 0;
            w->lost = 0;
            w->status = b < 0xF0 ? b : 0;
            if (b == 0xF0 || b == 0xF7 || pm_wheel_size(b) == 1) { out[o++] = b; continue; }
            w->implied = 0;
            w->msg[w->len++] = b;
            continue;
        }
        if (!w->len) {
            if (!w->status) { out[o++] = b; continue; }   /* sysex data */
            w->implied = 1;                               /* running status: held with its status, written only if the one carrying it was taken out */
            w->msg[w->len++] = w->status;
            w->msg[w->len++] = b;
            if (w->len < pm_wheel_size(w->status)) continue;
        } else {
            w->msg[w->len++] = b;
            if (w->len < pm_wheel_size(w->msg[0])) continue;
        }
        const pm_model_t *md = w->model ? w->model : pm_model_of("");
        int note = w->len == 3 && (w->msg[0] == 0x90 || w->msg[0] == 0x80);   /* pads are on channel 10: never here */
        int down = note && w->msg[0] == 0x90 && w->msg[2];
        int press = note && pm_has(md->press, 2, w->msg[1]);
        if (down && !press && pm_has(md->leave, 32, w->msg[1])) w->leave = 1;
        if ((w->msg[0] == 0xB0 && w->msg[1] == PM_WHEEL_CC) || press) {
            if (!press) *steps += w->msg[2] < 64 ? w->msg[2] : w->msg[2] - 128;
            else if (down) w->press++;
            w->lost = 1;
        } else {
            for (int k = w->implied && !w->lost; k < w->len; k++) out[o++] = w->msg[k];
            w->lost = 0;
        }
        w->len = 0;
    }
    return o;
}
#endif
