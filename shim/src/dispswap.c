/* dispswap.c: openmpc-pm-shim.so. Shows the Plugin Manager's page on MPC's own screen without stopping MPC (3.0, DESIGN.md "The display
 * swap shim"), and starts the app's daemon with MPC.
 *
 * Preloaded into MPC (MPC OS 3.11 and later: the 3.0 app is a launcher app), the way every addin is. It is all this library does; the mode-slot
 * hooks of the 2.x app (modeslot.so) are gone. It needs no per-build profile: it works on the DRM ioctl MPC already makes, like force-shadow
 * on the Force.
 *
 *   - When MPC starts it runs pm-shim-start.sh from the folder the library was loaded from (detached, without LD_PRELOAD), which starts the
 *     daemon: the web page on port 8790 is up whenever MPC is. (It is a small stub, pm-shim-start.sh, that
 *     finds the app's launcher folder; nothing happens if there is none.)
 *   - It hooks ioctl(). MPC flips its picture with DRM_IOCTL_MODE_ATOMIC on one thread. On the first such commit the shim finds the
 *     primary plane (type property = Primary, with an FB_ID), makes one dumb buffer the size of the framebuffer in that commit, and
 *     wraps it as a framebuffer of its own. Nothing is changed by this.
 *   - While the app holds the display it touches <dir>/open (default /run/openmpc-page/open) about once a second. While that file is
 *     fresh (3 s) the shim swaps FB_ID in each commit for its own framebuffer, for the length of that call, and puts MPC's value back
 *     after it: MPC never sees a difference. A commit that changes the mode (ALLOW_MODESET) is never touched. When the file goes stale
 *     (the app died, or let go) the next commit is MPC's own.
 *   - An MPC with nothing to redraw makes no commits at all (Key 37, 2026-12-24: the page did not open, or not close, until something moved). So
 *     when the page opens and when it closes the shim changes the plane's FB_ID itself, with a commit of its own, between MPC's.
 *   - A thread draws the daemon's frame into that buffer through the panel's rotation (src/pmframe.h): what changed in <dir>/frame.raw, shared memory,
 *     as soon as the daemon says there is a new one; or <dir>/frame.png, looked at 40 times a second, from a daemon that writes that.
 *   - Any failure while setting up turns the shim off for good (logged once to stderr): MPC then runs as if it were not there.
 *   - A second thread takes the touchscreen (EVIOCGRAB, as force-shadow does) for the same time, so MPC's hidden screen does not also react,
 *     and sends the touches to <dir>/input.sock as screen.c does ("size W H" each second, "down", "drag", "up", then "leave" when it lets go).
 *     If the grab fails the page is shown without touch, and MPC keeps the screen's touches.
 * The pure parts (finding an object's property in an atomic request, the swap and restore) are tested on the host: tests/dispswap_test.c. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <stddef.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <time.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "../../src/pmtouch.h"

#define DS_W 1280   /* the page, landscape (the daemon's frame) */
#define DS_H 800
#define DS_FRESH_S 3
#define DRM_MODE_ATOMIC_ALLOW_MODESET 0x400
#define DRM_MODE_ATOMIC_TEST_ONLY 0x100

struct drm_mode_atomic { uint32_t flags, count_objs; uint64_t objs_ptr, count_props_ptr, props_ptr, prop_values_ptr, reserved, user_data; };
struct ds_get_plane_res { uint64_t plane_id_ptr; uint32_t count_planes, pad; };
struct ds_obj_props { uint64_t props_ptr, prop_values_ptr; uint32_t count_props, obj_id, obj_type, pad; };
struct ds_get_property { uint64_t values_ptr, enum_blob_ptr; uint32_t prop_id, flags; char name[32]; uint32_t count_values, count_enum_blobs; };
struct ds_getfb { uint32_t fb_id, width, height, pitch, bpp, depth, handle; };
struct ds_create_dumb { uint32_t height, width, bpp, flags, handle, pitch; uint64_t size; };
struct ds_map_dumb { uint32_t handle, pad; uint64_t offset; };
struct ds_fb2 { uint32_t fb_id, width, height, pixel_format, flags, handles[4], pitches[4], offsets[4]; uint64_t modifier[4]; };

#define IOC_ATOMIC _IOWR('d', 0xBC, struct drm_mode_atomic)
#define IOC_PLANERES _IOWR('d', 0xB5, struct ds_get_plane_res)
#define IOC_OBJPROPS _IOWR('d', 0xB9, struct ds_obj_props)
#define IOC_GETPROP _IOWR('d', 0xAA, struct ds_get_property)
#define IOC_GETFB _IOWR('d', 0xAD, struct ds_getfb)
#define IOC_CREATE _IOWR('d', 0xB2, struct ds_create_dumb)
#define IOC_MAP _IOWR('d', 0xB3, struct ds_map_dumb)
#define IOC_ADDFB2 _IOWR('d', 0xB8, struct ds_fb2)
#define FOURCC_XR24 0x34325258u

typedef int (*ioctl_fn)(int, unsigned long, ...);
static ioctl_fn real_ioctl;

typedef struct {
    int ready, dead, rot, w, h;
    uint32_t plane, fbprop, clipsprop, fb, pitch;
    uint8_t *map;
    int fd, shown, fails;   /* MPC's DRM file (its last commit's), 1 while our buffer is on the plane, tries to change that that failed */
    uint32_t mpcfb;         /* the framebuffer MPC last asked for: what goes back on the plane when the page closes */
    char dir[96], gate[120], frame[120], raw[120];   /* dir + "/input.sock" fits a socket path (107) */
} ds_t;
static ds_t D;

/* ---- the pure part: an atomic request's value for (object, property) ---- */

/* The address of the value the request sets for property `prop` of object `obj`, or NULL. The request is MPC's own arrays in its memory:
 * objs[count_objs] object ids, count_props[count_objs] counts, then props[] and values[] for all of them in order. */
static uint64_t *ds_find(const struct drm_mode_atomic *a, uint32_t obj, uint32_t prop) {
    const uint32_t *objs = (const uint32_t *)(uintptr_t)a->objs_ptr, *cnt = (const uint32_t *)(uintptr_t)a->count_props_ptr;
    const uint32_t *props = (const uint32_t *)(uintptr_t)a->props_ptr;
    uint64_t *vals = (uint64_t *)(uintptr_t)a->prop_values_ptr;
    if (!objs || !cnt || !props || !vals) return NULL;
    size_t at = 0;
    for (uint32_t i = 0; i < a->count_objs; i++) {
        if (objs[i] == obj)
            for (uint32_t k = 0; k < cnt[i]; k++)
                if (props[at + k] == prop) return &vals[at + k];
        at += cnt[i];
    }
    return NULL;
}

/* Swap: set the plane's FB_ID (and zero its damage clips) to ours; fills `undo` so ds_restore puts MPC's values back. 1 if swapped. */
typedef struct { uint64_t *fb, *clips, fb0, clips0; } ds_undo_t;
static int ds_swap(const struct drm_mode_atomic *a, const ds_t *d, ds_undo_t *u) {
    memset(u, 0, sizeof *u);
    if (a->flags & DRM_MODE_ATOMIC_ALLOW_MODESET) return 0;
    u->fb = ds_find(a, d->plane, d->fbprop);
    if (!u->fb || *u->fb == d->fb) { u->fb = NULL; return 0; }
    u->fb0 = *u->fb;
    *u->fb = d->fb;
    if (d->clipsprop && (u->clips = ds_find(a, d->plane, d->clipsprop))) { u->clips0 = *u->clips; *u->clips = 0; }
    return 1;
}
static void ds_restore(const ds_undo_t *u) {
    if (u->fb) *u->fb = u->fb0;
    if (u->clips) *u->clips = u->clips0;
}

/* ---- the live part ---- */

static void ds_log(const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    fprintf(stderr, "dispswap: %s\n", b);
}

static int ds_gate_open(void) {
    struct stat st;
    return !stat(D.gate, &st) && time(NULL) - st.st_mtime <= DS_FRESH_S;
}

static int prop_named(int fd, uint32_t id, char *name, size_t n) {
    struct ds_get_property g;
    memset(&g, 0, sizeof g);
    g.prop_id = id;
    if (real_ioctl(fd, IOC_GETPROP, &g) < 0) return -1;
    snprintf(name, n, "%.32s", g.name);
    return 0;
}

/* The primary plane: a plane with FB_ID whose "type" is 1 (Primary). Fills D.plane, D.fbprop, D.clipsprop. */
static int ds_find_plane(int fd) {
    struct ds_get_plane_res pr;
    memset(&pr, 0, sizeof pr);
    if (real_ioctl(fd, IOC_PLANERES, &pr) < 0 || !pr.count_planes || pr.count_planes > 64) return -1;
    uint32_t ids[64];
    pr.plane_id_ptr = (uintptr_t)ids;
    if (real_ioctl(fd, IOC_PLANERES, &pr) < 0) return -1;
    for (uint32_t i = 0; i < pr.count_planes && i < 64; i++) {
        uint32_t pid[64];
        uint64_t pv[64];
        struct ds_obj_props op;
        memset(&op, 0, sizeof op);
        op.obj_id = ids[i];
        op.obj_type = 0xeeeeeeeeu;   /* DRM_MODE_OBJECT_PLANE */
        if (real_ioctl(fd, IOC_OBJPROPS, &op) < 0 || !op.count_props || op.count_props > 64) continue;
        op.props_ptr = (uintptr_t)pid;
        op.prop_values_ptr = (uintptr_t)pv;
        if (real_ioctl(fd, IOC_OBJPROPS, &op) < 0) continue;
        uint32_t fbp = 0, clips = 0;
        int primary = 0;
        for (uint32_t k = 0; k < op.count_props; k++) {
            char nm[40];
            if (prop_named(fd, pid[k], nm, sizeof nm)) continue;
            if (!strcmp(nm, "FB_ID")) fbp = pid[k];
            else if (!strcmp(nm, "FB_DAMAGE_CLIPS")) clips = pid[k];
            else if (!strcmp(nm, "type")) primary = pv[k] == 1;
        }
        if (fbp && primary) { D.plane = ids[i]; D.fbprop = fbp; D.clipsprop = clips; return 0; }
    }
    return -1;
}

static int ds_panel_rot(int bw, int bh) {
    const char *e = getenv("PM_SPLASH_ROT");
    if (e && *e) { int r = atoi(e); if (r == 0 || r == 90 || r == 180 || r == 270) return r; }
    if (bh <= bw) return 0;
    static const char *const prop[] = { "inmusic,panel-rotation", "dsi@fde20000/panel@0/rotation" };   /* as splash.c panel_rotation() */
    int deg = 0;
    for (unsigned i = 0; i < sizeof prop / sizeof *prop && !deg; i++) {
        char path[256];
        unsigned char b[4];
        snprintf(path, sizeof path, "/proc/device-tree/%s", prop[i]);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        if (fread(b, 1, 4, f) == 4) deg = (int)((uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]);
        fclose(f);
    }
    return deg == 90 ? 270 : 90;
}

/* One-time setup on the first real commit: the plane, and a buffer the size of the framebuffer that commit shows. */
static int ds_setup(int fd, const struct drm_mode_atomic *a) {
    if (ds_find_plane(fd)) { ds_log("no primary plane with FB_ID: off"); return -1; }
    uint64_t *cur = ds_find(a, D.plane, D.fbprop);
    if (!cur || !*cur) return 1;   /* this commit does not show the plane: try the next one */
    struct ds_getfb g;
    memset(&g, 0, sizeof g);
    g.fb_id = (uint32_t)*cur;
    if (real_ioctl(fd, IOC_GETFB, &g) < 0 || g.bpp != 32 || g.width < 64 || g.height < 64 || g.width > 4096 || g.height > 4096) { ds_log("framebuffer not usable: off"); return -1; }
    struct ds_create_dumb c;
    memset(&c, 0, sizeof c);
    c.width = g.width; c.height = g.height; c.bpp = 32;
    if (real_ioctl(fd, IOC_CREATE, &c) < 0) { ds_log("no dumb buffer (%s): off", strerror(errno)); return -1; }
    struct ds_fb2 f;
    memset(&f, 0, sizeof f);
    f.width = g.width; f.height = g.height; f.pixel_format = FOURCC_XR24; f.handles[0] = c.handle; f.pitches[0] = c.pitch;
    if (real_ioctl(fd, IOC_ADDFB2, &f) < 0) { ds_log("no framebuffer for it (%s): off", strerror(errno)); return -1; }
    struct ds_map_dumb m;
    memset(&m, 0, sizeof m);
    m.handle = c.handle;
    if (real_ioctl(fd, IOC_MAP, &m) < 0) { ds_log("cannot map it: off"); return -1; }
    void *p = mmap(NULL, c.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)m.offset);
    if (p == MAP_FAILED) { ds_log("cannot map it: off"); return -1; }
    memset(p, 0, c.size);
    D.map = p; D.fb = f.fb_id; D.pitch = c.pitch; D.w = (int)g.width; D.h = (int)g.height;
    D.rot = ds_panel_rot(D.w, D.h);
    ds_log("ready: plane %u FB_ID %u, %dx%d buffer, rotation %d", D.plane, D.fbprop, D.w, D.h, D.rot);
    mkdir(D.dir, 0755);
    char st[240];
    snprintf(st, sizeof st, "%s/swap", D.dir);
    FILE *sf = fopen(st, "w");   /* MPC's pid: the launcher's script knows from it that this MPC has the shim (a file left by an earlier run names another pid) */
    if (sf) { fprintf(sf, "%d\n", (int)getpid()); fclose(sf); }
    return 0;
}

/* Our buffer on the plane, or MPC's picture back, now: a commit of our own that sets only FB_ID. It waits for the panel (one refresh), and MPC's own
 * commits wait for it (ds_mu), so neither finds the other's still pending. Does nothing when MPC's commits did it already. */
static pthread_mutex_t ds_mu = PTHREAD_MUTEX_INITIALIZER;
static void ds_sync(int want) {
    pthread_mutex_lock(&ds_mu);
    if (want == D.shown) D.fails = 0;
    else if (D.mpcfb && D.fails < 40) {   /* mpcfb 0: MPC has the plane off */
        uint32_t obj = D.plane, cnt = 1, prop = D.fbprop;
        uint64_t val = want ? D.fb : D.mpcfb;
        struct drm_mode_atomic a;
        memset(&a, 0, sizeof a);
        a.count_objs = 1; a.objs_ptr = (uintptr_t)&obj; a.count_props_ptr = (uintptr_t)&cnt; a.props_ptr = (uintptr_t)&prop; a.prop_values_ptr = (uintptr_t)&val;
        if (!real_ioctl(D.fd, IOC_ATOMIC, &a)) { D.shown = want; D.fails = 0; }
        else if (++D.fails == 40) ds_log("cannot %s the page (%s): waiting for MPC's next picture", want ? "show" : "close", strerror(errno));
    }
    pthread_mutex_unlock(&ds_mu);
}

static void *ds_draw(void *arg) {
    (void)arg;
    uint32_t *px = malloc((size_t)DS_W * DS_H * 4);
    time_t seen_s = 0;
    long seen_ns = 0;
    int was = 0;
    pm_raw_t raw;
    memset(&raw, 0, sizeof raw);
    while (px) {
        struct timespec ts = {0, 25 * 1000 * 1000};
        struct stat st;
        if (!ds_gate_open()) { ds_sync(0); was = 0; raw.seen = 0; nanosleep(&ts, NULL); continue; }   /* shown again: all of it */
        if (access(D.frame, F_OK)) {
            if (pm_raw_wait(&raw, D.raw, 25) > 0 && ds_gate_open()) pm_raw_show(&raw, D.rot, D.map, (int)D.pitch, D.w, D.h);
            if (raw.seen && ds_gate_open()) ds_sync(1);   /* there is a page in the buffer */
            was = 0;
            continue;
        }
        raw.seen = 0;
        nanosleep(&ts, NULL);
        if (was && ds_gate_open()) ds_sync(1);
        if (stat(D.frame, &st) || (was && st.st_mtim.tv_sec == seen_s && st.st_mtim.tv_nsec == seen_ns)) continue;
        if (!pm_frame_read(D.frame, px, DS_W, DS_H)) {
            pm_fill(px, DS_W, DS_H, D.rot, D.map, (int)D.pitch, D.w, D.h);
            seen_s = st.st_mtim.tv_sec; seen_ns = st.st_mtim.tv_nsec; was = 1;
        }
    }
    return NULL;
}

/* What to do with a touch sample: the EXIT button is the shim's own (the page does not see a touch that starts on it).
 * back: 1 while a finger that went down on EXIT is down. Returns 0 forward to the page, 1 keep it from the page, 2 leave (finger lifted on EXIT). */
static int ds_route(int *back, int down, int was, int x, int y) {
    if (down && !was) *back = pm_in_back(x, y);
    if (!*back) return 0;
    if (!down && was) { *back = 0; return pm_in_back(x, y) ? 2 : 1; }
    return 1;
}

/* Touch: while the heartbeat is fresh, the page's touchscreen is ours (grabbed) and its touches go to the daemon's page. */
static void ds_say(int s, const struct sockaddr_un *to, const char *m) { sendto(s, m, strlen(m), MSG_DONTWAIT, (const struct sockaddr *)to, sizeof *to); }

static volatile int ds_shown;   /* the page is on the screen (the touch thread's view of the gate) */

static void *ds_touch(void *arg) {
    (void)arg;
    struct sockaddr_un to;
    memset(&to, 0, sizeof to);
    to.sun_family = AF_UNIX;
    snprintf(to.sun_path, sizeof to.sun_path, "%s/input.sock", D.dir);
    int s = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0) return NULL;
    touch_t t;
    int active = 0, tick = 0, lx = -1, ly = -1, nograb = 0, back = 0;
    t.fd = -1;
    for (;;) {
        int open = ds_gate_open();
        if (open && !active) {
            tick = 0; lx = ly = -1;
            if (!touch_find(&t)) {
                if (ioctl(t.fd, EVIOCGRAB, 1)) { if (!nograb++) ds_log("touch grab failed (%s): the page is shown without touch", strerror(errno)); close(t.fd); t.fd = -1; }
                else { memset(&t.rx, 0, sizeof t - offsetof(touch_t, rx)); ds_log("touch grabbed"); }
            }
            active = 1;
        } else if (!open && active) {
            if (t.fd >= 0) { ioctl(t.fd, EVIOCGRAB, 0); close(t.fd); t.fd = -1; }
            ds_say(s, &to, "leave");
            active = 0;
        }
        ds_shown = active;
        if (!active) { struct timespec ts = {0, 50 * 1000 * 1000}; nanosleep(&ts, NULL); continue; }
        if (tick % 50 == 0) { char m[40]; snprintf(m, sizeof m, "size %d %d raw", DS_W, DS_H); ds_say(s, &to, m); }   /* also says the page is on show */
        tick++;
        if (t.fd < 0) { struct timespec ts = {0, 20 * 1000 * 1000}; nanosleep(&ts, NULL); continue; }
        struct pollfd pf = {t.fd, POLLIN, 0};
        if (poll(&pf, 1, 20) > 0 && (pf.revents & POLLIN)) {
            struct input_event ev[32];
            ssize_t n = read(t.fd, ev, sizeof ev);
            for (ssize_t i = 0; i < n / (ssize_t)sizeof ev[0]; i++)
                if (pm_touch_feed(&t, &ev[i])) {
                    char m[40];
                    int x, y, was = t.was;
                    pm_touch_point(&t, D.rot, D.w, D.h, &x, &y);
                    int len = pm_touch_msg(&t, D.rot, D.w, D.h, &lx, &ly, m, sizeof m), r = ds_route(&back, t.down, was, x, y);
                    if (r == 2) unlink(D.gate);   /* EXIT: the heartbeat's file goes; the next pass lets go of the touchscreen and says leave */
                    else if (!r && len > 0) ds_say(s, &to, m);
                }
        }
    }
    return NULL;
}

static int ds_atomic(int fd, struct drm_mode_atomic *a) {
    if (D.dead) return real_ioctl(fd, IOC_ATOMIC, a);
    if (!D.ready) {
        int r = ds_setup(fd, a);
        if (!r) { D.fd = fd; D.mpcfb = (uint32_t)*ds_find(a, D.plane, D.fbprop); }
        if (r < 0) D.dead = 1;
        else if (!r) {
            pthread_t th, tt;
            if (pthread_create(&th, NULL, ds_draw, NULL)) { ds_log("no thread: off"); D.dead = 1; }
            else { pthread_detach(th); D.ready = 1; if (!pthread_create(&tt, NULL, ds_touch, NULL)) pthread_detach(tt); }
        }
        return real_ioctl(fd, IOC_ATOMIC, a);
    }
    ds_undo_t u;
    pthread_mutex_lock(&ds_mu);
    const uint64_t *p = ds_find(a, D.plane, D.fbprop);
    uint32_t theirs = p ? (uint32_t)*p : 0;
    int swapped = ds_gate_open() && ds_swap(a, &D, &u);
    int r = real_ioctl(fd, IOC_ATOMIC, a), e = errno;
    if (swapped) ds_restore(&u);
    if (!r && p && !(a->flags & DRM_MODE_ATOMIC_TEST_ONLY)) { D.fd = fd; D.mpcfb = theirs; D.shown = swapped; }
    pthread_mutex_unlock(&ds_mu);
    errno = e;
    return r;
}

#ifndef DS_TEST
/* The folder this library was loaded from ("" if unknown). */
static void so_dir(char *out, size_t n) {
    Dl_info di;
    out[0] = 0;
    if (!dladdr((void *)so_dir, &di) || !di.dli_fname || di.dli_fname[0] != '/') return;
    snprintf(out, n, "%s", di.dli_fname);
    char *sl = strrchr(out, '/');
    if (sl && sl != out) *sl = 0;
    else out[0] = 0;
}

/* Run the app's start script, fully detached (a double fork, so MPC never waits on it) and without LD_PRELOAD, so nothing it runs loads the
 * addins. Once, from MPC's start. */
static void start_app(const char *dir) {
    char script[600];
    if (getenv("OMM_NO_APP") || !dir[0]) return;
    snprintf(script, sizeof script, "%s/pm-shim-start.sh", dir);
    if (access(script, R_OK) != 0) return;
    pid_t pid = fork();
    if (pid < 0) return;
    if (pid == 0) {
        if (fork() == 0) {
            setsid();
            unsetenv("LD_PRELOAD");
            int fd = open("/dev/null", O_RDWR);
            if (fd >= 0) { dup2(fd, 0); if (fd > 2) close(fd); }
            execl("/bin/sh", "sh", script, (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    (void)waitpid(pid, NULL, 0);
    fprintf(stderr, "pm-shim: started %s\n", script);
}

__attribute__((constructor)) static void ds_init(void) {
    char exe[256] = {0};
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    const char *base = n > 0 ? strrchr(exe, '/') : NULL;
    if (!base || strcmp(base + 1, "MPC") || getenv("OMM_DISABLE")) { D.dead = 1; return; }
    { char dir[400]; so_dir(dir, sizeof dir); start_app(dir); }
    if (getenv("OMM_NO_SWAP")) { D.dead = 1; return; }
    real_ioctl = (ioctl_fn)dlsym(RTLD_NEXT, "ioctl");
    const char *d = getenv("OMM_PAGE_DIR");
    snprintf(D.dir, sizeof D.dir, "%s", d && *d ? d : "/run/openmpc-page");
    snprintf(D.gate, sizeof D.gate, "%s/open", D.dir);
    snprintf(D.frame, sizeof D.frame, "%s/frame.png", D.dir);
    snprintf(D.raw, sizeof D.raw, "%s/frame.raw", D.dir);
    if (!real_ioctl) D.dead = 1;
}

__attribute__((visibility("default"))) int ioctl(int fd, unsigned long req, ...) {
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (!real_ioctl) { real_ioctl = (ioctl_fn)dlsym(RTLD_NEXT, "ioctl"); if (!real_ioctl) { errno = ENOSYS; return -1; } }
    if (req == IOC_ATOMIC && arg && !D.dead) return ds_atomic(fd, arg);
    return real_ioctl(fd, req, arg);
}
/* ---- the data wheel ----
 * MPC reads its control surface with snd_rawmidi_read (the port named "Private", as mpc-addin-remote finds it). While the page is on the
 * screen, the wheel's turns and presses are taken out of what MPC gets (the hidden MPC would change whatever it had selected) and sent to the daemon as
 * "wheel N" and "press". Nothing else is touched, and nothing at all while the page is not shown. */
#include "../../src/pmwheel.h"
typedef struct { void *h; int surface; pm_wheel_t w; unsigned char q[256 + PM_WHEEL_SPARE]; int qn; } ds_midi_t;
static ds_midi_t ds_midi[8];
static long (*real_rawread)(void *, void *, size_t);

static pthread_mutex_t ds_midi_mu = PTHREAD_MUTEX_INITIALIZER;   /* MPC reads its ports on several threads: one at a time takes a slot */
static ds_midi_t *ds_midi_slot(void *h);
static ds_midi_t *ds_midi_for(void *h) {
    for (int i = 0; i < 8; i++) if (ds_midi[i].h == h) return &ds_midi[i];
    pthread_mutex_lock(&ds_midi_mu);
    ds_midi_t *m = ds_midi_slot(h);
    pthread_mutex_unlock(&ds_midi_mu);
    return m;
}
static ds_midi_t *ds_midi_slot(void *h) {   /* one slot per open port; asked about once */
    ds_midi_t *m = NULL;
    for (int i = 0; i < 8; i++) {
        if (ds_midi[i].h == h) return &ds_midi[i];
        if (!ds_midi[i].h && !m) m = &ds_midi[i];
    }
    if (!m) return NULL;
    size_t (*size)(void) = (size_t (*)(void))dlsym(RTLD_DEFAULT, "snd_rawmidi_info_sizeof");
    int (*get)(void *, void *) = (int (*)(void *, void *))dlsym(RTLD_DEFAULT, "snd_rawmidi_info");
    const char *(*name)(const void *) = (const char *(*)(const void *))dlsym(RTLD_DEFAULT, "snd_rawmidi_info_get_subdevice_name");
    if (!size || !get || !name || size() > 1024) return NULL;
    unsigned char info[1024];
    memset(info, 0, sizeof info);
    const char *n = get(h, info) ? NULL : name(info);
    m->surface = n && strstr(n, "Private") != NULL;
    if (m->surface) ds_log("the data wheel is read from %s", n);
    m->h = h;
    return m;
}

__attribute__((visibility("default"))) int snd_rawmidi_close(void *h) {   /* a port closed: its slot is free for the next */
    static int (*real)(void *);
    if (!real) real = (int (*)(void *))dlsym(RTLD_NEXT, "snd_rawmidi_close");
    for (int i = 0; i < 8; i++) if (ds_midi[i].h == h) memset(&ds_midi[i], 0, sizeof ds_midi[i]);
    return real ? real(h) : -ENOSYS;
}

static const pm_model_t *ds_model(void) {
    static const pm_model_t *md;
    if (!md) {
        char b[96] = "";
        FILE *f = fopen("/proc/device-tree/model", "r");
        if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
        md = pm_model_of(b);
    }
    return md;
}
static void ds_page(const char *msg) {   /* to the daemon's page, as the touches go */
    static int s = -1;
    struct sockaddr_un to;
    memset(&to, 0, sizeof to);
    to.sun_family = AF_UNIX;
    snprintf(to.sun_path, sizeof to.sun_path, "%s/input.sock", D.dir);
    if (s < 0) s = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s >= 0) ds_say(s, &to, msg);
}

__attribute__((visibility("default"))) long snd_rawmidi_read(void *h, void *buf, size_t size) {
    if (!real_rawread) real_rawread = (long (*)(void *, void *, size_t))dlsym(RTLD_NEXT, "snd_rawmidi_read");
    if (!real_rawread) return -ENOSYS;
    if (D.dead || !size) return real_rawread(h, buf, size);
    ds_midi_t *m = ds_midi_for(h);
    if (!m || !m->surface) return real_rawread(h, buf, size);
    if (!m->qn && !ds_shown && !m->w.len) { memset(&m->w, 0, sizeof m->w); return real_rawread(h, buf, size); }
    while (!m->qn) {   /* a read of wheel turns only is followed by the next: blocking or not, ALSA's own answer then reaches MPC */
        unsigned char in[256];
        long r = real_rawread(h, in, sizeof in);
        if (r <= 0) return r;
        int steps = 0;
        m->w.model = ds_model();
        m->qn = pm_wheel_filter(&m->w, in, (int)r, m->q, &steps);
        if (m->w.leave) {   /* MENU, MAIN, EDIT ...: MPC gets the press, the Manager leaves the screen (as EXIT does) */
            m->w.leave = 0;
            unlink(D.gate);
            ds_shown = 0;
            steps = m->w.press = 0;
        }
        if (steps) {
            char msg[24];
            snprintf(msg, sizeof msg, "wheel %d", steps);
            ds_page(msg);
        }
        for (; m->w.press > 0; m->w.press--) ds_page("press");
    }
    int give = (size_t)m->qn < size ? m->qn : (int)size;   /* MPC may ask for less than was read: the rest is kept */
    memcpy(buf, m->q, (size_t)give);
    memmove(m->q, m->q + give, (size_t)(m->qn - give));
    m->qn -= give;
    return give;
}

#if defined(__arm__)
/* 32-bit ARM with glibc 2.34 or later: drmIoctl() may reach the kernel through ioctl's time64 name (force-shadow's notes); the same hook. */
__attribute__((visibility("default"))) int __ioctl_time64(int fd, unsigned long req, ...) {
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (!real_ioctl) { real_ioctl = (ioctl_fn)dlsym(RTLD_NEXT, "ioctl"); if (!real_ioctl) { errno = ENOSYS; return -1; } }
    if (req == IOC_ATOMIC && arg && !D.dead) return ds_atomic(fd, arg);
    return real_ioctl(fd, req, arg);
}
#endif
#endif
