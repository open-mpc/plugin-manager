/* screen.c: the Manager full screen while MPC is stopped (part of splash.c: openmpc-pm-splash --page [DIR]).
 *
 * From MPC OS 3.11 a "launcher" adds a tile to MENU that runs a script, but gives it no screen: MPC owns the display while it
 * runs. So the Plugin Manager app's tile stops MPC (shim/app/pm-screen.sh) and runs this. It does what the mode slot's shim does inside MPC on
 * 3.10.1, with the same protocol: it shows the frame.png the Manager's daemon draws (src/page.c) and sends the touches to its
 * input.sock, in DIR (/run/openmpc-page). On top it draws one thing, EXIT, in the last slot of the tab bar.
 *
 * Touch: the panel reports positions in its own frame, the one it is scanned out in, so they go through the picture's rotation
 * backwards (measured on a Key 37).
 * It ends on EXIT, when told to (APPLY stops its unit and shows the update screen), and at once when MPC runs, which needs the display. */
#include <linux/input.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "pmframe.h"

#define SCR_W 1280
#define SCR_H 800
#define BACK_X PM_BACK_X
#define BACK_Y PM_BACK_Y
#define BACK_W (SCR_W - PM_BACK_X)
#define BACK_H (SCR_H - PM_BACK_Y)

#include "pmtouch.h"

/* A panel position as a point of the picture: put() backwards. */
static void touch_point(const touch_t *t, const canvas_t *c, int *x, int *y) { pm_touch_point(t, c->rot, c->bw, c->bh, x, y); }

static int frame_read(const char *path, uint32_t *px, int w, int h) { return pm_frame_read(path, px, w, h); }

/* the tab bar's last slot, turned inside out (the page draws the same there; this one is there when the page is not) */
static void back_button(canvas_t *c, int pressed) {
    uint32_t bg = pressed ? ACCENT : TEXT;
    rect(c, BACK_X + 8, BACK_Y + 1, BACK_W - 14, BACK_H - 7, bg);
    text_c(c, &sfont_s, BACK_X + 8 + (BACK_W - 14) / 2, BACK_Y + (BACK_H - sfont_s.h) / 2, "EXIT", 0, bg);
}
static int in_back(int x, int y) { return pm_in_back(x, y); }

static void page_send(int s, const struct sockaddr_un *to, const char *what, int x, int y) {
    char m[64];
    int n = snprintf(m, sizeof m, "%s %d %d", what, x, y);
    sendto(s, m, (size_t)n, MSG_DONTWAIT, (const struct sockaddr *)to, sizeof *to);   /* no daemon yet: "size" is sent again */
}

static int page_screen(const char *dir) {
    if (!dir || !*dir) dir = "/run/openmpc-page";
    signal(SIGTERM, on_sig); signal(SIGINT, on_sig); signal(SIGHUP, on_sig); signal(SIGPIPE, SIG_IGN);
    if (mpc_running()) { fprintf(stderr, "screen: MPC is running, not drawing\n"); return 4; }
    disp_t d;
    int r = -1;
    for (int i = 0; i < 20 && !stop && r; i++) {   /* where Akai's splash shows between two runs of MPC, it is asked to let go of the display */
        if (have_splashctl()) { pid_t p = fork(); if (!p) { execl(ctl_path(), ctl_path(), "drop-display", (char *)NULL); _exit(127); } if (p > 0) waitpid(p, NULL, 0); }
        if ((r = disp_open(&d))) nap(250);
    }
    if (r) return 3;
    touch_t t;
    uint32_t *px = calloc((size_t)SCR_W * SCR_H, 4);
    int s = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0), ret = 0;
    if (touch_find(&t) || !px || s < 0 || d.c.w < SCR_W || d.c.h < SCR_H) {   /* a screen nobody could leave: MPC back instead */
        fprintf(stderr, "screen: no touchscreen, or a %dx%d display: not drawing\n", d.c.w, d.c.h);
        disp_close(&d);
        return 3;
    }
    struct sockaddr_un to = { .sun_family = AF_UNIX };
    char frame[512];
    snprintf(to.sun_path, sizeof to.sun_path, "%s/input.sock", dir);
    snprintf(frame, sizeof frame, "%s/frame.png", dir);
    unlink(frame);   /* the last visit's */
    struct timespec seen = {0};
    ino_t ino = 0;
    int have = 0, dirty = 1, back = 0, page = 0, x = 0, y = 0, lx = 0, ly = 0;
    for (unsigned tick = 0; !stop; tick++) {
        if (tick % 10 == 0 && mpc_running()) { fprintf(stderr, "screen: MPC runs: leaving the display\n"); break; }
        if (tick % 40 == 0) page_send(s, &to, "size", SCR_W, SCR_H);   /* also says the page is on show, to a daemon that (re)started */
        struct pollfd pf = { .fd = t.fd, .events = POLLIN };
        if (poll(&pf, 1, 25) > 0) {
            if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) { fprintf(stderr, "screen: the touchscreen is gone\n"); ret = 3; break; }
            struct input_event e;
            int left = 0;
            while (!left && read(t.fd, &e, sizeof e) == (ssize_t)sizeof e) {
                if (e.type == EV_ABS && e.code == ABS_MT_SLOT) t.slot = e.value;
                else if (e.type == EV_ABS && t.slot == 0 && e.code == ABS_MT_POSITION_X) t.rx = e.value;   /* the first finger only */
                else if (e.type == EV_ABS && t.slot == 0 && e.code == ABS_MT_POSITION_Y) t.ry = e.value;
                else if (e.type == EV_ABS && t.slot == 0 && e.code == ABS_MT_TRACKING_ID) t.down = e.value >= 0;
                else if (e.type == EV_SYN && e.code == SYN_REPORT) {
                    touch_point(&t, &d.c, &x, &y);
                    if (t.down && !t.was) {
                        back = in_back(x, y); page = !back && have;
                        if (back) dirty = 1;
                        if (page) page_send(s, &to, "down", x, y);
                    } else if (t.down && page && (x != lx || y != ly)) page_send(s, &to, "drag", x, y);
                    else if (!t.down && t.was) {
                        if (back && in_back(x, y)) left = 1;
                        if (page) page_send(s, &to, "up", x, y);
                        if (back) dirty = 1;
                        back = page = 0;
                    }
                    t.was = t.down; lx = x; ly = y;
                }
            }
            if (left) { fprintf(stderr, "screen: back to MPC\n"); break; }
        }
        struct stat st;
        if (!stat(frame, &st) && (st.st_ino != ino || st.st_mtim.tv_nsec != seen.tv_nsec || st.st_mtim.tv_sec != seen.tv_sec)) {
            ino = st.st_ino; seen = st.st_mtim;
            if (!frame_read(frame, px, SCR_W, SCR_H)) have = dirty = 1;
        }
        if (!have && tick == 800) dirty = 1;
        if (!dirty) continue;
        dirty = 0;
        if (have) for (int j = 0; j < SCR_H; j++) for (int i = 0; i < SCR_W; i++) put(&d.c, i, j, px[j * SCR_W + i]);
        else {
            rect(&d.c, 0, 0, d.c.w, d.c.h, BG);
            text_c(&d.c, &sfont_s, SCR_W / 2, SCR_H / 2 - sfont_s.h, tick < 800 ? "Starting the Plugin Manager..." : "The Plugin Manager does not answer. Go back to MPC and try again.", TEXT, BG);
        }
        back_button(&d.c, back);
        if (disp_show(&d)) { ret = 3; break; }
    }
    sendto(s, "leave", 5, MSG_DONTWAIT, (const struct sockaddr *)&to, sizeof to);
    disp_close(&d);
    close(s); close(t.fd); free(px);
    return ret;
}

/* openmpc-pm-splash --ask TITLE TEXT: a card with OK and NOT NOW, for the first run (shim/app/pm-screen.sh asks to install the display add-in).
 * TEXT's lines are split at '|'. MPC must be stopped. Exit 0: OK, 1: NOT NOW, 3: it cannot show (no display or touchscreen), 4: MPC runs. */
#define ASK_BW 300
#define ASK_BH 90
#define ASK_BY 560
static int ask_in(int which, int x, int y) {   /* 0 OK (left), 1 NOT NOW (right) */
    int bx = which ? SCR_W / 2 + 20 : SCR_W / 2 - 20 - ASK_BW;
    return x >= bx && x < bx + ASK_BW && y >= ASK_BY && y < ASK_BY + ASK_BH;
}
/* Left-aligned, word-wrapped lines from x, at most w wide; returns the y below the last one. */
static int ask_para_l(canvas_t *c, const sfont_t *f, int x, int y, int w, const char *s, uint32_t col, uint32_t under) {
    char line[512] = "";
    const char *p = s;
    while (*p) {
        const char *e = p;
        while (*e && *e != ' ') e++;
        char t[512];
        snprintf(t, sizeof t, "%s%s%.*s", line, *line ? " " : "", (int)(e - p), p);
        if (*line && text_w(f, t) > w) { text(c, f, x, y, line, col, under); y += f->h * 6 / 5; snprintf(line, sizeof line, "%.*s", (int)(e - p), p); }
        else snprintf(line, sizeof line, "%s", t);
        p = *e ? e + 1 : e;
    }
    if (*line) { text(c, f, x, y, line, col, under); y += f->h * 6 / 5; }
    return y;
}
/* TEXT's lines: "- Heading" is a bold line with a bullet; a plain line is its text, indented under it; "~ note" is a small centred line at the end. */
static void ask_draw(canvas_t *c, const char *title, const char *body, int pressed) {
    rect(c, 0, 0, c->w, c->h, BG);
    rrect(c, 120, 120, SCR_W - 240, 560, 28, PANEL, BG);
    text_c(c, &sfont_l, SCR_W / 2, 150, title, TEXT, PANEL);
    char buf[600], *save = NULL;
    snprintf(buf, sizeof buf, "%s", body);
    const int X = 190, IND = 38, W = SCR_W - 2 * X;
    int y = 240;
    for (char *l = strtok_r(buf, "|", &save); l && y < 560; l = strtok_r(NULL, "|", &save)) {
        if (l[0] == '-' && l[1] == ' ') {
            if (y > 240) y += 30;   /* a gap before each new group */
            rrect(c, X + 4, y + sfont_m.h / 2 - 5, 10, 10, 5, ACCENT, PANEL);
            text(c, &sfont_m, X + IND, y, l + 2, TEXT, PANEL);
            y += sfont_m.h + 4;
        } else if (l[0] == '~' && l[1] == ' ') {
            y += 34;
            text_c(c, &sfont_s, SCR_W / 2, y, l + 2, SUBTEXT, PANEL);
            y += sfont_s.h;
        } else y = ask_para_l(c, &sfont_s, X + IND, y, W - IND, l, SUBTEXT, PANEL);
    }
    for (int b = 0; b < 2; b++) {
        int bx = b ? SCR_W / 2 + 20 : SCR_W / 2 - 20 - ASK_BW;
        uint32_t bg = !b ? (pressed == 1 ? mix(ACCENT, TEXT, 90) : ACCENT) : (pressed == 2 ? mix(TRACK, TEXT, 60) : TRACK);
        rrect(c, bx, ASK_BY, ASK_BW, ASK_BH, 12, bg, PANEL);
        text_c(c, &sfont_m, bx + ASK_BW / 2, ASK_BY + (ASK_BH - sfont_m.h) / 2, b ? "NOT NOW" : "OK", TEXT, bg);
    }
}
static int ask_screen(const char *title, const char *text) {
    signal(SIGTERM, on_sig); signal(SIGINT, on_sig); signal(SIGHUP, on_sig);
    if (mpc_running()) { fprintf(stderr, "screen: MPC is running, not drawing\n"); return 4; }
    disp_t d;
    int r = -1;
    for (int i = 0; i < 20 && !stop && r; i++) {
        if (have_splashctl()) { pid_t p = fork(); if (!p) { execl(ctl_path(), ctl_path(), "drop-display", (char *)NULL); _exit(127); } if (p > 0) waitpid(p, NULL, 0); }
        if ((r = disp_open(&d))) nap(250);
    }
    if (r) return 3;
    touch_t t;
    if (touch_find(&t) || d.c.w < SCR_W || d.c.h < SCR_H) { fprintf(stderr, "screen: no touchscreen, or a %dx%d display: not asking\n", d.c.w, d.c.h); disp_close(&d); return 3; }
    int down = 0, ret = 3, lx = 0, ly = 0;
    ask_draw(&d.c, title, text, 0);
    if (disp_show(&d)) { disp_close(&d); close(t.fd); return 3; }
    while (!stop) {
        if (mpc_running()) { ret = 4; break; }
        struct pollfd pf = { .fd = t.fd, .events = POLLIN };
        if (poll(&pf, 1, 200) <= 0) continue;
        if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
        struct input_event e;
        int done = 0;
        while (!done && read(t.fd, &e, sizeof e) == (ssize_t)sizeof e)
            if (pm_touch_feed(&t, &e)) {
                int x, y;
                pm_touch_point(&t, d.c.rot, d.c.bw, d.c.bh, &x, &y);
                if (t.down && !t.was) { down = ask_in(0, x, y) ? 1 : ask_in(1, x, y) ? 2 : 0; ask_draw(&d.c, title, text, down); disp_show(&d); }
                else if (!t.down && t.was) {
                    int up = ask_in(0, x, y) ? 1 : ask_in(1, x, y) ? 2 : 0;
                    if (down && up == down) { ret = down == 1 ? 0 : 1; done = 1; }
                    else { down = 0; ask_draw(&d.c, title, text, 0); disp_show(&d); }
                }
                t.was = t.down; lx = x; ly = y;
            }
        (void)lx; (void)ly;
        if (done) break;
    }
    disp_close(&d);
    close(t.fd);
    return ret;
}
