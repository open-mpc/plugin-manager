/* What the native screen needs from the engine to draw DISCOVER: a plain snapshot, filled under the engine's lock (manager.c nview_fill)
 * and drawn without it (native.h). Strings are copies. */
#ifndef PM_NVIEW_H
#define PM_NVIEW_H
#define NV_ROWS 24   /* rows sent: the grid shows three a line */
#define NV_CHIPS 16
#define NV_DEVS 256   /* developers offered by the filter sheet */
/* the filter sheet's sections, in the order shown (manager.c m->flt); FLT_ALL: every one of them on one page, a section number: that one's full list */
enum { FLT_NONE, FLT_SORT, FLT_TYPE, FLT_STYLE, FLT_TAG, FLT_DEV, FLT_SOURCE, FLT_LETTER, FLT_END };
#define FLT_ALL FLT_END
#define NV_TILES 12   /* tiles per shelf the screen can swipe through */
typedef struct {
    char id[40], name[72], meta[200], ver[24], from[24], tested[40];
    int state;       /* manager.c's S_*: 0 none, 1 install, 2 update, 3 installed, 4 queued install, 5 queued update, 6 queued removal, 7 disabled, 8 menu, 9 register, 10 queued register */
    int chan;        /* 0 none, 1 stable, 2 beta */
    int cpu, old, closed, devs, app;   /* devs: a controller script with a helper: 1 a program, 2 a library */
    int downloads, likes, works;   /* the catalog's count, and the community's from the signals service (#65) */
} nrow_t;
typedef struct { char id[40], title[72], sub[100], badge[24]; int batch; char meta[100]; int downloads, likes, works; } ntile_t;   /* meta: style and tags */
#define NV_EXTRA 5   /* the home's further shelves: trending, recently updated, three starter packs */
typedef struct { char head[48]; ntile_t t[NV_TILES]; int n; } nshelf_t;
/* the details of one plugin (DESIGN.md "details view"): the strings are the ones the skin page shows for d_name, d_by, d_f_version ... */
typedef struct {
    char id[40], name[72], by[160], ver[24], chan[12], size[24], released[24], downloads[16], cpu[48], tested[60];
    char summary[720], closed1[160], closed2[200], wn_head[48], wn[480], tags_head[80];
    char social[64];   /* "12 likes  ·  works for 11", "" none */
    int state;       /* manager.c's S_*: 8 = its menu (REINSTALL, REMOVE) is open */
    int installed;   /* 1: it is installed (the MORE menu is offered) */
    int cpuk;        /* 1 pass, 2 warn, 3 fail, 4 no bench */
    int tested_ok, closed, devs, wnk;   /* closed: a closed-source plugin; devs: a controller script with a helper: closed1 and closed2 say so in a box */
    int ntags; char tag[8][40];
    char dev[32]; int ndev;   /* its developer, and how many of theirs the tab lists */
} ndet_t;
/* SETTINGS, LOCATIONS, PATCHES and ABOUT: the engine's own strings and option numbers, as the skin pages show them */
enum { SHEET_NONE, SHEET_SETTINGS, SHEET_LOCATIONS, SHEET_PATCHES, SHEET_ABOUT };
typedef struct { int vis, bar, canpick, canreg, ok, def; char name[96], info[200], state[200]; } nloc_t;   /* ok: 1 usable, 2 not, 3 new */
typedef struct { int vis, pill, canchk, canact; char title[96], s1[200], s2[200], meta[200], forw[200]; } npat_t;
typedef struct {
    int kind;
    nloc_t loc[4]; npat_t pat[3];
    char foot[200], page[16]; int pages;
    int theme_can; char theme[32], beta[32], server[32], url[80], cache[64];
    char ver[96], inst[160], mpc[160], net[64];
} nsheet_t;
/* what covers a page: the search keyboard, a question before MPC restarts, before closed source or before a controller script with a helper, or the download */
enum { MODAL_NONE, MODAL_KB, MODAL_CONFIRM, MODAL_CWARN, MODAL_BUSY, MODAL_LOADING, MODAL_FILTER };   /* LOADING: the catalog is not read yet, or cannot be */
typedef struct {
    int plain;       /* 1: the native screen may draw (no keyboard, menu, details, prompt or busy overlay); 0: the skin page draws */
    int det;         /* 1: a plugin's details are up and the native screen draws them (d); 0: not */
    ndet_t d;
    int home;        /* 1: the shelf home */
    int kind;        /* 0 all, 1 instruments, 2 effects, 3 addins, 4 MIDI, 5 apps */
    int manage;      /* 0 DISCOVER, 1 MANAGE: installed, 2 MANAGE: updates */
    int installed;   /* how many are installed (the MANAGE switch) */
    int srcf;        /* 0 all, 1 open source, 2 closed source */
    int azf;         /* the A-Z filter: 0 none, '#' or 'A'..'Z' */
    int light;       /* the light theme */
    int clear;       /* no keyboard, menu, question or download is up: a sheet may be drawn */
    int modal;       /* MODAL_*: drawn over whatever tab is up */
    int cw_lib;   /* that script's helper is a library, else a program */
    char cw_name[48], cw_flags[100], cw_os[48];   /* MODAL_CWARN for a controller script with a helper: its name ("": the closed-source question), what it asks the system for, the MPC OS versions it was tested on */
    char typed[32], found[64];   /* the keyboard: what is typed, how many match */
    char ask1[80], ask2[80], dest[200]; int pick;
    struct { int n, state; char title[72], by[100], ver[40], text[600], link[200], note[200]; } app;   /* a listed app or controller script is open (n: its row, 1-based; 0 none) */   /* the restart question: the queued changes, where installs go, whether that can be changed */
    int kind_n[7];   /* counts per kind (the pads; [0] is all) */
    int sort;        /* 0 last updated, 1 newest, 2 downloads, 3 name (the engine's order) */
    char query[64], style[256], tag[320];
    struct { char label[48]; int count; int on; } styles[NV_CHIPS]; int nstyles;
    struct { char label[48]; int count; int on; } tags[NV_CHIPS]; int ntags;
    char dev[320];   /* the developers chosen, in one line; "" everyone */
    int flt, nflt;   /* the filter sheet (0: closed, FLT_ALL, or the section whose full list shows); how many filters are on (the order and the search are not counted) */
    struct { char label[32]; int count, on; } devs[NV_DEVS]; int ndevs, devs_all;   /* filled while the sheet shows them; devs_all: everyone's plugins */
    int total;       /* plugins in the list */
    int updates;     /* updates available */
    int page, pages, rows;
    int first;       /* the list: the number of row[0] among all the rows (the window the screen asked for with nfirst) */
    nrow_t row[NV_ROWS]; int nrow;
    ntile_t news[NV_TILES]; int nnews; char news_head[100];
    ntile_t picks[NV_TILES]; int npicks;
    nshelf_t extra[NV_EXTRA];
    char status[200]; int status_kind;
    int queued;      /* queued steps */
    int apply;       /* 0 off, 1 apply, 2 preparing, 3 ready (restart), 4 retry */
    int busy;        /* a download is running: 0..20 bar steps */
    char drive[40];
    unsigned rev;
} nview_t;
#endif
