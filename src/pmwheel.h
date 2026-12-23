/* The data wheel while the Manager is on the screen (shim/src/dispswap.c): its turns are taken out of what MPC reads from its control
 * surface, and counted for the Manager's page to scroll by. Else the hidden MPC would act on them too, and change whatever it had selected.
 * The wheel is controller 100 on channel 1, relative: 1..63 clockwise, 65..127 counter-clockwise (MPC Live III, 2026-12-23). Everything else
 * passes through as it came. Pure, tested on the host: tests/wheel_test.c. */
#ifndef PM_WHEEL_H
#define PM_WHEEL_H
#include <stddef.h>

#define PM_WHEEL_CC 100
#define PM_WHEEL_SPARE 3

typedef struct {
    unsigned char status;     /* the running status of the stream, 0 none */
    unsigned char msg[3];     /* the message being read: it may end in a later read */
    int len;                  /* bytes of it held back */
    int implied;              /* msg[0] is the running status, not a byte that was read */
    int lost;                 /* a wheel message that carried the status byte was taken out: the next one without its own gets it back */
    int leave;                /* a button that goes to another screen of MPC was pressed (the host clears it) */
} pm_wheel_t;

/* The MPC Live III's buttons that change what MPC shows (notes on channel 1; its profile in mpc-addin-remote): MENU 123, MAIN 52, EDIT 12,
 * SOUNDS 121, MIXER 33, ARRANGE 112, LOAD 41, SAVE 50, NOTE 114, SAMPLE EDIT 43, TRACK MUTE 44. A press goes on to MPC, and the Manager
 * leaves the screen so that what MPC then shows is seen. */
static int pm_leaves(unsigned char note) {
    static const unsigned char n[] = { 123, 52, 12, 121, 33, 112, 41, 50, 114, 43, 44 };
    for (unsigned i = 0; i < sizeof n; i++) if (n[i] == note) return 1;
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
        if (w->msg[0] == 0x90 && w->len == 3 && w->msg[2] && pm_leaves(w->msg[1])) w->leave = 1;   /* pads are on channel 10: never here */
        if (w->msg[0] == 0xB0 && w->msg[1] == PM_WHEEL_CC) {
            *steps += w->msg[2] < 64 ? w->msg[2] : w->msg[2] - 128;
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
