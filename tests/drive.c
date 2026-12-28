/* Drives the engine like the screen would (tests/run.sh): waits for the catalog, prints each page of cards with
 * their fields and states, then queues an install and runs APPLY up to the (dry-run) restart. With "addins" it
 * runs the addin flow against the offline fixture instead: update, install and a refused removal. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
typedef struct { void *(*create)(const char *); void (*destroy)(void *); void (*midi)(void *, const uint8_t *, int);
  void (*set_param)(void *, const char *, const char *); int (*get_param)(void *, const char *, char *, int);
  void (*render)(void *, int16_t *, int); void *process; } E;
const E *mpc_engine(void);
static const E *e;
static void *m;

static const char *get(const char *k) { static char b[32][128]; static int i; i = (i + 1) % 32; b[i][0] = 0; e->get_param(m, k, b[i], 128); return b[i]; }
static void set(const char *k, const char *v) { e->set_param(m, k, v); }
/* the manager drops the same button twice within 250 ms (MPC delivers one tap twice): a test that really taps one twice waits */
static int tapms(void) { const char *e = getenv("PM_TAPMS"); return e ? atoi(e) : 250; }   /* the manager's double-tap window */
static void press(const char *k) {
  static char last[64];
  if (!strcmp(k, last)) usleep((tapms() + 20) * 1000);
  snprintf(last, sizeof last, "%s", k);
  set(k, "1"); set(k, "0");
}
/* a page tap after a pause (as a finger), once or delivered twice (as MPC did on a Live III: the second one must not step again) */
static void page(const char *k, int twice) { usleep((tapms() + 50) * 1000); if (twice) set(k, "1"); set(k, "1"); set(k, "0"); }

/* INSTALLED lists what waits for an update first: on the page shown, no update (state 2, or queued 5) after a row without one */
static void updates_first(void) {
  int plain = 0;
  for (int r = 1; r <= 5; r++) {
    char k[16];
    snprintf(k, sizeof k, "r%d_vis", r);
    if (!strcmp(get(k), "0")) continue;
    snprintf(k, sizeof k, "r%d_state", r);
    const char *s = get(k);
    if (strcmp(s, "2") && strcmp(s, "5")) plain = 1;
    else if (plain) { printf("FAIL: INSTALLED shows an update below a plugin without one (card %d)\n", r); exit(1); }
  }
}
static void tab_is(const char *want, const char *what) {
  if (strcmp(get("tab"), want)) { printf("FAIL: tab %s, want %s: %s\n", get("tab"), want, what); exit(1); }
}
static void cards(void) {
  printf("  [%s] %s | status(%s): %s | apply_state %s\n", get("page_txt"), get("summary"), get("status_kind"), get("status"), get("apply_state"));
  if (get("problem")[0] == '1') printf("  banner: %s\n", get("problem_txt"));
  for (int r = 1; r <= 5; r++) {
    char k[32];
    #define F(f) (snprintf(k, sizeof k, "r%d_" f, r), get(k))
    snprintf(k, sizeof k, "card%d_1", r);
    if (!strcmp(F("vis"), "0")) { printf("  card %d: -\n", r); continue; }
    printf("  card %d: %-13s [%s|%s] state=%s inst=%s chan=%s cpu=%s old=%s tested=%s(%s) %s %s %s %s | %s\n", r, get(k), F("init"), F("kindtxt"),
           F("state"), F("inst"), F("chan"), F("cpu"), F("old"), F("tested"), F("tested_txt"), F("ver"), F("from"), F("size"), F("info"), F("meta"));
  }
}

static void details(void) {
  printf("  view=%s shot=%s [%s] %s | %s | state=%s inst=%s nav=%s%s card1 vis=%s\n", get("view"), get("d_shot"), get("d_init"),
         get("d_name"), get("d_by"), get("d_state"), get("d_inst"), get("nav_prev"), get("nav_next"), get("r1_vis"));
  printf("    v%s %s %s released %s, %s downloads, cpu %s (%s), tested %s (%s)\n", get("d_f_version"), get("d_f_channel"), get("d_f_size"),
         get("d_f_released"), get("d_f_downloads"), get("d_f_cpu"), get("d_cpuk"), get("d_f_tested"), get("d_testk"));
  for (int i = 1; i <= 4; i++) { char k[8]; snprintf(k, sizeof k, "d_sum%d", i); printf("    |%s|\n", get(k)); }
  printf("    %s (%s)\n", get("d_wn_head"), get("d_wnk"));
  for (int i = 1; i <= 3; i++) { char k[8]; snprintf(k, sizeof k, "d_wn%d", i); printf("    |%s|\n", get(k)); }
  printf("    tags:");
  for (int i = 1; i <= 8; i++) { char k[10], t[10]; snprintf(k, sizeof k, "d_tag%dv", i); snprintf(t, sizeof t, "d_tagt%d", i); if (!strcmp(get(k), "1")) printf(" %s", get(t)); }
  printf("\n");
}

static int card_of(const char *name) {   /* the card row showing that plugin, 0 none */
  for (int r = 1; r <= 5; r++) {
    char k[16];
    snprintf(k, sizeof k, "card%d_1", r);
    if (!strcmp(get(k), name)) return r;
  }
  return 0;
}
static const char *card_state_of(const char *name) {
  char k[16];
  snprintf(k, sizeof k, "r%d_state", card_of(name));
  return get(k);
}
static void closed_cards(const char *title) {   /* name, the closed badge and the info line of every card */
  printf("%s:", title);
  for (int r = 1; r <= 5; r++) {
    char k[16], s[16], v[16], i[16];
    snprintf(k, sizeof k, "card%d_1", r); snprintf(s, sizeof s, "r%d_src", r); snprintf(v, sizeof v, "r%d_vis", r); snprintf(i, sizeof i, "r%d_meta", r);
    if (!strcmp(get(v), "1")) printf(" [%s src=%s %s]", get(k), get(s), get(i));
  }
  printf("\n");
}

static void prompt(void) {
  printf("  confirm=%s |%s|%s|\n", get("confirm"), get("confirm_txt1"), get("confirm_txt2"));
}

static void wait_for(const char *key, const char *val) {
  for (int i = 0; i < 120; i++) {
    if (!strcmp(get(key), val)) return;
    /* never started (a device with a problem refuses APPLY): 2 min per such device in CI. run.sh still requires "ready" where problem is none */
    if (!strcmp(key, "apply_state") && i >= 5 && !strcmp(get(key), "0")) { printf("  (apply_state=0 after 5 s: APPLY did not start)\n"); return; }
    if (!strcmp(key, "apply_state") && !strcmp(get(key), "4")) { printf("  (apply_state=4 while waiting for %s: the prepare step failed)\n", val); return; }   /* failed: no point waiting out the timeout */
    sleep(1);
  }
  printf("  (timeout waiting for %s=%s)\n", key, val);
}

/* a request to the manager's web page on 127.0.0.1 (src/web.c); prints the reply, or "no answer" */
static void http(const char *method, const char *path, const char *hdrs) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(8790)};
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { printf("GET %s: no answer\n", path); close(s); return; }
  static char b[1048576]; int n = snprintf(b, sizeof b, "%s %s HTTP/1.0\r\nHost: 127.0.0.1:8790\r\n%s\r\n", method, path, hdrs), k, t = 0;
  if (write(s, b, n) != n) { close(s); return; }
  while (t < (int)sizeof b - 1 && (k = read(s, b + t, sizeof b - 1 - t)) > 0) t += k;
  b[t] = 0; close(s);
  printf("%s %s:\n%s\n", method, path, b);
}
static void http_get(const char *path) { http("GET", path, ""); }
/* A request with a binary body (zeros and all), sent in one write so the server reads it with the headers. */
static void http_body(const char *method, const char *path, const char *hdrs, const char *body, int len) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(8790)};
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { printf("%s %s: no answer\n", method, path); close(s); return; }
  static char b[65536]; int n = snprintf(b, sizeof b, "%s %s HTTP/1.0\r\nHost: 127.0.0.1:8790\r\n%sContent-Length: %d\r\n\r\n", method, path, hdrs, len), k, t = 0;
  memcpy(b + n, body, len); n += len;
  if (write(s, b, n) != n) { close(s); return; }
  while (t < (int)sizeof b - 1 && (k = read(s, b + t, sizeof b - 1 - t)) > 0) t += k;
  b[t] = 0; close(s);
  printf("%s %s:\n%s\n", method, path, b);
}

int main(int argc, char **argv) {
  e = mpc_engine(); m = e->create(NULL);
  /* wait for the first catalog load. "available" alone is no sign of it: the summary reads "0 plugins available" before the load, so a
     catalog that took over a second left the whole scenario running on an empty list (seen 2026-11-11: "the install never reached ready").
     Loaded = the status is past "Loading" and either plugins are listed or the status is a warning or an error (offline, a device problem). */
  for (int i = 0; i < 60; i++) {
    const char *st = get("status"), *su = get("summary");
    if (st[0] && !strstr(st, "Loading") && (strncmp(su, "0 plugins", 9) || strcmp(get("status_kind"), "0"))) break;
    sleep(1);
  }
  sleep(1);
  printf("net=%s problem=%s (%s) empty=%s disk=%s %s upd_badge=%s count=%s\n", get("net"), get("problem"), get("problem_txt"), get("empty"),
         get("disk"), get("disk_txt"), get("upd_badge"), get("upd_count"));
  for (int i = 1; i <= 4; i++) {   /* the LOCATIONS tab's rows */
    char k[24], nm[24], in[24], st[24], ok[24], bar[24];
    snprintf(k, sizeof k, "loc%d_vis", i); snprintf(nm, sizeof nm, "loc%d_name", i); snprintf(in, sizeof in, "loc%d_info", i);
    snprintf(st, sizeof st, "loc%d_state", i); snprintf(ok, sizeof ok, "loc%d_ok", i); snprintf(bar, sizeof bar, "loc%d_bar", i);
    char rg[24]; snprintf(rg, sizeof rg, "loc%d_canreg", i);
    printf("loc%d: vis=%s ok=%s bar=%s |%s|%s|%s| reg=%s\n", i, get(k), get(ok), get(bar), get(nm), get(in), get(st), get(rg));
  }
  printf("locfoot: %s\n", get("loc_foot"));
  if (argc > 1 && !strcmp(argv[1], "closed")) {   /* free closed-source plugins: the mark, the filter and the warning before an install */
    const char *what = argc > 2 ? argv[2] : "all";
    static const char *const tabs[] = {"DISCOVER", "INSTALLED", "UPDATES"};
    for (int t = 0; t < 3; t++) {
      char n[2] = {(char)('0' + t), 0};
      set("tab", n);
      if (t == 0) press("home_all");   /* DISCOVER opens on its shelf home; the list is what is checked here */
      closed_cards(tabs[t]);
    }
    set("tab", "0"); press("home_all");
    if (!strcmp(what, "all")) {
      static const char *const picks[] = {"src_pick2", "src_pick3", "src_pick1"};
      for (int k = 0; k < 3; k++) {
        press("src_btn");
        printf("menu: open=%s hl=%s\n", get("src_open"), get("src_hl"));
        press(picks[k]);
        printf("filter %s: open=%s\n", get("src_txt"), get("src_open"));
        closed_cards("FILTERED");
      }
      int r = card_of("Closedy");
      char k[24], o[24];
      snprintf(k, sizeof k, "r%d_act", r);
      snprintf(o, sizeof o, "r%d_open", r);
      press(o);
      printf("detail: src=%s |%s|%s|%s|%s|%s|\n", get("d_src"), get("d_closed1"), get("d_closed2"), get("d_csum1"), get("d_csum2"), get("d_sum1"));
      press("d_back");
      press(k);
      printf("INSTALL: cwarn=%s apply_state=%s\n", get("cwarn"), get("apply_state"));
      set("tab", "1");   /* the warning takes every tap until it is answered */
      press("apply");
      printf("behind it: cwarn=%s tab=%s apply_state=%s\n", get("cwarn"), get("tab"), get("apply_state"));
      press("cwarn_cancel");
      printf("CANCEL: cwarn=%s apply_state=%s state=%s\n", get("cwarn"), get("apply_state"), card_state_of("Closedy"));
      press(k);
      printf("INSTALL again: cwarn=%s\n", get("cwarn"));
      press("cwarn_go");
      printf("accepted: cwarn=%s apply_state=%s state=%s\n", get("cwarn"), get("apply_state"), card_state_of("Closedy"));
      set("tab", "2");
      snprintf(k, sizeof k, "r%d_act", card_of("Closedold"));
      press(k);
      printf("UPDATE: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Closedold"));
      press("apply");
      wait_for("apply_state", "3");
      printf("prepared: apply_state=%s\n", get("apply_state"));
      press(k);   /* cancel the queued update, then ask to remove: no warning either */
      snprintf(o, sizeof o, "r%d_more", card_of("Closedold"));
      press(o);
      snprintf(o, sizeof o, "r%d_remove", card_of("Closedold"));
      press(o);
      printf("REMOVE: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Closedold"));
    } else if (!strcmp(what, "web")) {
      http("POST", "/api/queue?id=closedy&do=install", "X-PM: 1\r\n");
      http("POST", "/api/queue?id=closedy&do=install&accept=closed", "X-PM: 1\r\n");
      http_get("/api/state");
      printf("screen: cwarn=%s\n", get("cwarn"));
    }
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "devaddins")) {   /* controller scripts with a helper: the question before an install, an update, a removal */
    const char *what = argc > 2 ? argv[2] : "tabs";
    char k[24];
    static const char *const tabs[] = {"DISCOVER", "INSTALLED", "UPDATES"};
    printf("start: %s\n", get("status"));
    set("tab", "0"); set("kind", "3"); closed_cards("ADDINS");
    set("tab", "1"); closed_cards("MYADDINS"); set("tab", "0");
    set("kind", "0"); press("search_btn"); press("k_P"); press("k_A"); press("k_D"); press("k_done"); closed_cards("SEARCH"); press("filters_clear");
    set("kind", "1"); set("kind", "0"); closed_cards("ALL");
    set("kind", "6"); printf("shelf: %s\n", get("summary"));
    for (int t = 0; t < 3; t++) { char n[2] = {(char)('0' + t), 0}; set("tab", n); closed_cards(tabs[t]); }
    set("tab", "0");
    if (!strcmp(what, "install")) {
      snprintf(k, sizeof k, "r%d_open", card_of("Pad One")); press(k);
      printf("detail: %s |%s|%s| tested %s\n", get("d_by"), get("d_closed1"), get("d_closed2"), get("d_f_tested"));
      press("d_back");
      snprintf(k, sizeof k, "r%d_act", card_of("Pad One"));
      press(k); printf("INSTALL: cwarn=%s apply_state=%s\n", get("cwarn"), get("apply_state"));
      press("cwarn_cancel"); printf("CANCEL: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Pad One"));
      press(k); press("cwarn_go"); printf("accepted: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Pad One"));
      set("tab", "2");
      snprintf(k, sizeof k, "r%d_act", card_of("Old Pad"));
      press(k); printf("UPDATE: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Old Pad"));
    } else if (!strcmp(what, "local")) {
      snprintf(k, sizeof k, "r%d_act", card_of("Local-pad")); press(k);
      printf("INSTALL: cwarn=%s apply_state=%s\n", get("cwarn"), get("apply_state"));
      press("cwarn_go");
    } else if (!strcmp(what, "localweb")) {   /* a local zip that is closed source as well: the question about root is the one that counts */
      http("POST", "/api/queue?id=local-pad-one&do=install&accept=closed", "X-PM: 1\r\n");
      printf("closed: state=%s\n", card_state_of("Local-pad"));
      http("POST", "/api/queue?id=local-pad-one&do=install&accept=root", "X-PM: 1\r\n");
      printf("root: state=%s\n", card_state_of("Local-pad"));
    } else if (!strcmp(what, "library")) {
      snprintf(k, sizeof k, "r%d_open", card_of("Lib Pad")); press(k);
      printf("detail: %s |%s|%s|\n", get("d_by"), get("d_closed1"), get("d_closed2"));
      press("d_back");
      snprintf(k, sizeof k, "r%d_act", card_of("Lib Pad")); press(k);
      printf("INSTALL: cwarn=%s\n", get("cwarn"));
      press("cwarn_cancel");
      http("POST", "/api/queue?id=lib-pad&do=install", "X-PM: 1\r\n");
      http_get("/api/state");
    } else if (!strcmp(what, "addinscript")) {   /* a script with a helper that maps no controller: installed from the Addins list */
      set("kind", "3");
      snprintf(k, sizeof k, "r%d_open", card_of("Step Thing")); press(k);
      printf("detail: %s\n", get("d_by")); press("d_back");
      snprintf(k, sizeof k, "r%d_act", card_of("Step Thing"));
      press(k); printf("INSTALL: cwarn=%s\n", get("cwarn"));
      press("cwarn_go"); printf("accepted: state=%s\n", card_state_of("Step Thing"));
      http_get("/api/state");
    } else if (!strcmp(what, "swapped")) {
      snprintf(k, sizeof k, "r%d_act", card_of("Swapped")); press(k); press("cwarn_go");
    } else if (!strcmp(what, "ordinary")) {
      set("kind", "0");
      snprintf(k, sizeof k, "r%d_act", card_of("Openy")); press(k);
    } else if (!strcmp(what, "blocked")) {
      snprintf(k, sizeof k, "r%d_act", card_of("Pad One")); press(k);
      printf("INSTALL: cwarn=%s apply_state=%s status=%s\n", get("cwarn"), get("apply_state"), get("status"));
      http("POST", "/api/queue?id=pad-one&do=install&accept=root", "X-PM: 1\r\n");
      printf("after the page: state=%s\n", card_state_of("Pad One"));
    } else if (!strcmp(what, "remove")) {
      set("tab", "1");
      snprintf(k, sizeof k, "r%d_more", card_of("Pad One")); press(k);
      snprintf(k, sizeof k, "r%d_remove", card_of("Pad One")); press(k);
      printf("REMOVE: cwarn=%s state=%s\n", get("cwarn"), card_state_of("Pad One"));
    } else if (!strcmp(what, "web")) {
      http("POST", "/api/queue?id=pad-one&do=install", "X-PM: 1\r\n");
      http("POST", "/api/queue?id=pad-one&do=install&accept=closed", "X-PM: 1\r\n");
      printf("refused: state=%s\n", card_state_of("Pad One"));
      http("POST", "/api/queue?id=pad-one&do=install&accept=root", "X-PM: 1\r\n");
      http_get("/api/state");
    }
    if (!strcmp(what, "gone")) {   /* an update in the queue, and then its folder is not there: a new install, which asks */
      set("tab", "2");
      snprintf(k, sizeof k, "r%d_act", card_of("Old Pad")); press(k);
      printf("UPDATE: state=%s\n", card_state_of("Old Pad"));
      system("rm -rf '/nvme/MPC Documents/Devices/Old-Pad'");
      set("tab", "0"); press("refresh");
      for (int i = 0; i < 100 && !strcmp(card_state_of("Old Pad"), "5"); i++) usleep(100000);
      printf("GONE: state=%s\n", card_state_of("Old Pad"));
      snprintf(k, sizeof k, "r%d_act", card_of("Old Pad")); press(k);
      printf("AGAIN: cwarn=%s\n", get("cwarn"));
    } else if (!strcmp(what, "removeold")) {
      set("tab", "1");
      snprintf(k, sizeof k, "r%d_more", card_of("Old Pad")); press(k);
      snprintf(k, sizeof k, "r%d_remove", card_of("Old Pad")); press(k);
      printf("REMOVE: state=%s status=%s\n", card_state_of("Old Pad"), get("status"));
    }
    if (!strcmp(what, "install") || !strcmp(what, "remove") || !strcmp(what, "local") || !strcmp(what, "swapped") || !strcmp(what, "ordinary") || !strcmp(what, "addinscript")) {
      press("apply"); wait_for("apply_state", "3");
      printf("prepared: apply_state=%s status=%s\n", get("apply_state"), get("status"));
      press("apply"); printf("prompt: |%s|%s| pick=%s\n", get("confirm_txt1"), get("confirm_dest"), get("confirm_pick"));
    }
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "webfiles")) {   /* ROMs into a folder the installed plugin's user_files names, and nowhere else */
    const char *ok = "X-PM: 1\r\nContent-Length: 4\r\n\r\nabcd";   /* the body rides after the headers */
    http_get("/api/state");
    http_get("/api/manifest?id=mpc-plaits");
    http_get("/api/ls?id=mpc-plaits&path=roms");
    http("PUT", "/api/file?id=mpc-plaits&path=roms&name=My%20ROM.bin", ok);
    http("PUT", "/api/file?id=mpc-plaits&path=other&name=x.bin", ok);              /* not a user_files folder */
    http("PUT", "/api/file?id=mpc-plaits&path=..%2Fx&name=x.bin", ok);              /* climbing out */
    http("PUT", "/api/file?id=mpc-plaits&path=roms&name=..%2Fevil.bin", ok);       /* a name with a path */
    http("PUT", "/api/file?id=mpc-plaits&path=roms&name=x.bin", "Content-Length: 4\r\n\r\nabcd");   /* no X-PM */
    http("PUT", "/api/file?id=acid&path=roms&name=x.bin", ok);                      /* a plugin without user_files */
    http_get("/api/ls?id=mpc-plaits&path=roms");
    /* through MPC Gateway: /openmpc/ on the path, a binary body with zeros in it, saved byte for byte */
    http_body("PUT", "/openmpc/api/file?id=mpc-plaits&path=roms&name=Bin.bin", "X-PM: 1\r\n", "ab\0cd\0\1\2ef\0\377gh\0ij", 17);
    http("POST", "/api/delfile?id=mpc-plaits&path=roms&name=My%20ROM.bin", "X-PM: 1\r\n");
    http_get("/api/ls?id=mpc-plaits&path=roms");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "pickfull")) {   /* a drive pick that cannot be saved (the settings drive is full): said, and kept */
    http("POST", "/api/target?k=1", "X-PM: 1\r\n");
    sleep(3);
    printf("PICKFULL\n");
    http_get("/api/state");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "applyrefresh")) {   /* APPLY while a slow refresh (PM_REFRESH_MS) runs: not lost, it prepares when the refresh ends */
    int screen = argc > 2;
    http("POST", "/api/queue?id=beta-addin&do=install", "X-PM: 1\r\n");
    http("POST", "/api/refresh", "X-PM: 1\r\n");
    usleep(300 * 1000);
    if (screen) press("apply"); else http("POST", "/api/apply", "X-PM: 1\r\n");
    wait_for("apply_state", "3");
    printf("APPLYREFRESH state=%s\n", get("apply_state"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "refreshtwice")) {   /* REFRESH while a slow refresh runs: not dropped, a second one follows */
    wait_for("apply_state", "0");
    sleep(5);                                                          /* the first load is over */
    http("POST", "/api/refresh", "X-PM: 1\r\n");
    usleep(300 * 1000);
    http("POST", "/api/refresh", "X-PM: 1\r\n");
    sleep(4);                                                          /* the first (3 s) is over, the second is at work */
    http_get("/api/state");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "addinroom")) {   /* #99: a new addin that does not fit on /data is refused at the tap, and an installer's refusal is shown in one short line */
    setenv("PM_ADDINS_FREE_MB", "1", 1);
    set("kind", "3"); press("r1_act");
    printf("ADDINROOM-TAP status=[%s] apply_state=%s\n", get("status"), get("apply_state"));
    setenv("PM_ADDINS_FREE_MB", "500", 1);
    press("r1_act");
    printf("ADDINROOM-FITS apply_state=%s\n", get("apply_state"));
    http("POST", "/api/apply", "X-PM: 1\r\n");                       /* prepare */
    wait_for("apply_state", "3");
    mkdir("/tmp/openmpc-pm", 0755);
    http("POST", "/api/apply", "X-PM: 1\r\n");                       /* GO: a host build only writes apply.sh and watches for the result */
    sleep(3);
    FILE *f = fopen("/tmp/openmpc-pm/result", "w");
    if (f) { fputs("beta-addin|fail|not enough free space on the drive of /data/mpc-addins/beta: this needs about 40 MB, 24 MB free. Nothing was changed.\n", f); fclose(f); }
    sleep(5);                                                        /* the watcher looks once a second */
    printf("ADDINROOM-RESULT status=[%s]\n", get("status"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "watchstate")) {   /* the always-on server notices that what is installed changed behind it (an apply from the plugin on a track, an MPC restart) and refreshes by itself */
    sleep(7);                                                          /* the idle watch takes its first look (the baseline) after 5 s */
    system("for f in /media/az01-internal/Settings/*/MPC.settings /data/Settings/*/MPC.settings /sdcard/Settings/*/MPC.settings; do [ -f \"$f\" ] && touch \"$f\"; done");
    sleep(13);                                                         /* a second look sees it again, then it refreshes */
    printf("WATCH-DONE\n");
    e->destroy(m); return 0;
  }
  if (argc > 2 && !strcmp(argv[1], "watchlocal")) {   /* a zip put in local-plugins (argv[2]: the command that does it) is read without REFRESH */
    sleep(7);
    system(argv[2]);
    sleep(13);
    printf("WATCH-DONE\n");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "afterapply")) {   /* the always-on server outlives an apply: when the apply has left its result, it shows it and drops what is done from the queue by itself */
    http("POST", "/api/queue?id=beta-addin&do=install", "X-PM: 1\r\n");
    http("POST", "/api/apply", "X-PM: 1\r\n");                       /* prepare */
    wait_for("apply_state", "3");
    mkdir("/tmp/openmpc-pm", 0755);
    FILE *f = fopen("/tmp/openmpc-pm/result", "w");                    /* a result left by an EARLIER apply (an hour old): not this one */
    if (f) { fputs("stale-thing|ok|install 0.0.1\n", f); fclose(f); }
    struct timeval old[2] = {{time(NULL) - 3600, 0}, {time(NULL) - 3600, 0}};
    utimes("/tmp/openmpc-pm/result", old);
    http("POST", "/api/apply", "X-PM: 1\r\n");                       /* GO: a host build only writes apply.sh and watches for the result */
    sleep(3);
    printf("AFTER-GO\n");
    http_get("/api/state");                                            /* still queued, still the restart message: the stale result was not taken */
    f = fopen("/tmp/openmpc-pm/result", "w");                          /* this apply finished: fresh result */
    if (f) { fputs("beta-addin|ok|install 1.0.0\n", f); fclose(f); }
    sleep(5);                                                          /* the watcher looks once a second */
    printf("AFTER-RESULT\n");
    http_get("/api/state");                                            /* no refresh was asked for: queued 0 */
    e->destroy(m); return 0;
  }
  if (argc > 1 && (!strcmp(argv[1], "apptheme") || !strcmp(argv[1], "themeshow2"))) {   /* the app's daemon (PM_PAGE_SKIN): the theme switch */
    printf("APPTHEME can=%s now=%s\n", get("theme_can"), get("set_theme_txt"));
    if (!strcmp(argv[1], "apptheme")) {
      press("theme_btn");   /* at once: no APPLY, no restart */
      wait_for("skin_gen", "1");
      printf("APPTHEME gen=%s now=%s apply=%s\n", get("skin_gen"), get("set_theme_txt"), get("apply_state"));
    }
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "web")) {   /* the web page; a second instance waits for the port and takes over */
    printf("screen status: %s\n", get("status"));   /* the page's address, once the port is held */
    http_get("/api/state"); http_get("/"); http_get("/nope");
    http("POST", "/api/queue?id=beta-addin&do=install", "");                                          /* no X-PM: refused */
    http("POST", "/api/queue?id=beta-addin&do=install", "X-PM: 1\r\nOrigin: http://evil.example\r\n");   /* another site: refused */
    http("POST", "/api/queue?id=beta-addin&do=install", "X-PM: 1\r\nOrigin: http://127.0.0.1:8790\r\n");
    /* through MPC Gateway: /openmpc/ kept on the path, the browser's origin is the gateway's HTTPS address */
    http_get("/openmpc/api/state"); http_get("/openmpc/"); http_get("/next"); http_get("/classic"); http_get("/openmpc/next");
    http("POST", "/openmpc/api/queue?id=nosuch&do=install",
         "X-PM: 1\r\nOrigin: https://mpc.local:18790\r\nX-Forwarded-Proto: https\r\nX-Forwarded-Host: mpc.local:18790\r\n");   /* trusted: 409 unknown */
    http("POST", "/openmpc/api/queue?id=nosuch&do=install",
         "X-PM: 1\r\nOrigin: https://evil.example\r\nX-Forwarded-Proto: https\r\nX-Forwarded-Host: mpc.local:18790\r\n");   /* refused */
    http_get("/api/state");   /* the queue now holds it */
    http("POST", "/api/queue?id=beta-addin&do=install", "X-PM: 1\r\n");                             /* already queued: 409 */
    http("POST", "/api/queue?id=beta-addin&do=cancel", "X-PM: 1\r\n");
    http("POST", "/api/queue?id=nosuch&do=install", "X-PM: 1\r\n");
    http("POST", "/api/apply", "X-PM: 1\r\n");                                                        /* nothing queued: 409 */
    http("POST", "/api/target?k=9", "X-PM: 1\r\n");                                                   /* no such drive: 409 */
    void *m2 = e->create(NULL); sleep(1);
    e->destroy(m); m = m2; sleep(3);
    http_get("/api/state");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "webpatch")) {   /* the web page asks for a patch; only a tap on the MPC screen runs it */
    http("POST", "/api/patch?id=fx-stock&do=apply", "X-PM: 1\r\n");                                   /* not checked yet: 409 */
    http("POST", "/api/patch?id=nosuch&do=apply", "X-PM: 1\r\n");                                     /* unknown: 409 */
    http("POST", "/api/patch?id=fx-stock&do=check", "X-PM: 1\r\n");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    http("POST", "/api/patch?id=fx-stock&do=apply", "X-PM: 1\r\n");                                   /* asked: nothing runs */
    sleep(1);
    printf("asked: act=%s pill=%s |%s|\n", get("pat1_canact"), get("pat1_pill"), get("pat_foot"));
    http_get("/api/state");
    http("POST", "/api/patch?id=fx-stock&do=cancel", "X-PM: 1\r\n");
    printf("cancelled: act=%s\n", get("pat1_canact"));
    http("POST", "/api/patch?id=fx-stock&do=apply", "X-PM: 1\r\n");
    press("pat1_act");                                                                               /* one tap on the screen confirms */
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "3"); i++) usleep(200000);
    printf("applied: pill=%s act=%s\n", get("pat1_pill"), get("pat1_canact"));
    http("POST", "/api/register?path=%2Fnowhere", "X-PM: 1\r\n");                                     /* not a listed candidate: 409 */
    http_get("/api/state");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "enh")) {   /* Enhancements switched off (and External Plugin Support with them): the page offers to turn them on, APPLY writes the step */
    printf("screen status: %s\n", get("status"));   /* the page's address, once the port is held */
    http_get("/api/state");
    http("POST", "/api/enhancements?on=1", "X-PM: 1\r\n");
    http_get("/api/state");
    press("apply"); wait_for("apply_state", "3");
    printf("prepared: status(%s): %s\n", get("status_kind"), get("status"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "addins")) {   /* the offline fixture (tests/fixture.py, tests/addins.sh) */
    set("kind", "3"); printf("ADDINS (DISCOVER: only the one not installed)\n"); cards();
    printf("install beta (card 1)\n"); press("r1_act"); cards();
    set("tab", "1"); printf("INSTALLED: remove alpha (card 1), remove gamma (card 2: made by hand, refused)\n"); cards();
    press("r1_more"); press("r1_remove"); press("r2_more"); press("r2_remove"); cards();
    press("apply"); wait_for("apply_state", "3"); cards();
    press("apply"); prompt(); press("confirm_go"); sleep(1); cards();
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "thumbs")) {   /* DESIGN 6c: SETTINGS THUMBNAILS offers the pack, GET queues it, APPLY writes the step */
    printf("start: can=%s |%s|\n", get("thumbs_can"), get("set_thumbs_txt"));
    if (strcmp(get("thumbs_can"), "1")) { e->destroy(m); return 0; }
    press("set_thumbs_btn");
    printf("pressed: can=%s |%s| apply_state=%s\n", get("thumbs_can"), get("set_thumbs_txt"), get("apply_state"));
    press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3"); i++) sleep(1);
    press("apply"); printf("prompt: confirm=%s |%s| status: %s\n", get("confirm"), get("confirm_txt1"), get("status"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "shots")) {   /* DESIGN 6c: each card's thumbnail option, from <skin>/openmpc_shots.txt or the compiled list */
    set("kind", "3"); set("tab", "0");
    for (int r = 1; r <= 5; r++) { char k[32], c[32]; snprintf(c, sizeof c, "card%d_1", r); snprintf(k, sizeof k, "r%d_shot", r); if (strcmp(get(c), "")) printf("shot %s=%s\n", get(c), get(k)); }
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strncmp(argv[1], "theme", 5)) {   /* both skins in the plugin folder (tests/run.sh sets PM_OWN): the switch, the prompt, then APPLY */
    printf("start: can=%s theme=%s |%s| apply_state=%s\n", get("theme_can"), get("theme"), get("theme_txt"), get("apply_state"));
    if (!strcmp(argv[1], "themeshow")) { e->destroy(m); return 0; }
    if (!strcmp(argv[1], "themeboot")) {   /* an update brought the light skin back while dark is chosen: the first start prepares the swap and opens the prompt */
      for (int i = 0; i < 60 && strcmp(get("confirm"), "1"); i++) sleep(1);
      printf("boot: confirm=%s apply_state=%s |%s|\n", get("confirm"), get("apply_state"), get("confirm_txt1"));
      e->destroy(m); return 0;
    }
    set("theme_btn", "1"); press("theme_btn");   /* one tap, delivered twice (a Live III does that) */
    printf("pressed: theme=%s |%s| apply_state=%s status: %s\n", get("theme"), get("theme_txt"), get("apply_state"), get("status"));
    press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3"); i++) sleep(1);
    press("apply"); printf("prompt: confirm=%s |%s|\n", get("confirm"), get("confirm_txt1"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "pick")) {   /* two usable locations: the restart prompt names one, CHANGE picks the other */
    set("kind", "1"); press("r1_act"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3"); i++) sleep(1);
    press("apply"); printf("prompt: confirm=%s pick=%s |%s|\n", get("confirm"), get("confirm_pick"), get("confirm_dest"));
    press("target_next");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3"); i++) sleep(1);
    printf("after CHANGE: confirm=%s pick=%s |%s|\n", get("confirm"), get("confirm_pick"), get("confirm_dest"));
    press("confirm_go");   /* the confirmed place is remembered */
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "drives")) {   /* the storage readout opens a menu of drives; a pick is the install target */
    char before[128];
    snprintf(before, sizeof before, "%s", get("disk_txt"));
    printf("readout: |%s|\n", before);
    press("disk_btn");
    printf("menu: open=%s hl=%s |%s|%s|%s|\n", get("drv_open"), get("drv_hl"), get("drv1_txt"), get("drv2_txt"), get("drv3_txt"));
    press("drv_pick2");
    for (int i = 0; i < 60 && !strcmp(get("disk_txt"), before); i++) usleep(200000);   /* the pick refreshes */
    printf("after pick: open=%s readout: |%s|\n", get("drv_open"), get("disk_txt"));
    set("kind", "1"); press("r1_act"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    press("apply"); printf("prompt: |%s|\n", get("confirm_dest"));
    press("confirm_go"); usleep(300000);   /* a test build only writes apply.sh (dry run): the tests read it */
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "locpick")) {   /* LOCATIONS: MAKE DEFAULT on the card's row, then a rescan */
    printf("before: canpick %s %s | %s | %s\n", get("loc1_canpick"), get("loc2_canpick"), get("loc1_state"), get("loc2_state"));
    press("loc1_pick");
    for (int i = 0; i < 60 && strcmp(get("loc2_canpick"), "1"); i++) usleep(200000);   /* the pick refreshes */
    printf("after: canpick %s %s | %s | %s\n", get("loc1_canpick"), get("loc2_canpick"), get("loc1_state"), get("loc2_state"));
    press("loc_rescan"); sleep(2);
    printf("rescan: canpick %s %s\n", get("loc1_canpick"), get("loc2_canpick"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "locreg")) {   /* LOCATIONS: REGISTER on the unlisted drive queues it; APPLY writes the step */
    set("loc2_reg", "1"); set("loc2_reg", "1"); set("loc2_reg", "0");   /* one finger tap reaches the plugin as two events: it counts once */
    usleep((tapms() + 20) * 1000);
    printf("queued: reg=%s |%s| apply=%s\n", get("loc2_canreg"), get("loc2_state"), get("apply_state"));
    press("loc2_reg");
    printf("cancelled: reg=%s apply=%s\n", get("loc2_canreg"), get("apply_state"));
    press("loc2_reg"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    printf("prepared: apply=%s\n", get("apply_state"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "settings")) {   /* SETTINGS: the toggles show their state and are saved */
    printf("before: beta=%s web=%s theme=%s\n", get("set_beta_txt"), get("set_web_txt"), get("set_theme_txt"));
    press("set_beta_btn"); press("set_web_btn");
    usleep(300000);
    printf("after: beta=%s web=%s\n", get("set_beta_txt"), get("set_web_txt"));
    printf("web address: header=|%s| settings=|%s|\n", get("hdr_web_txt"), get("set_web_url"));
    press("set_beta_btn");
    printf("again: beta=%s\n", get("set_beta_txt"));
    printf("cache: |%s|\n", get("set_cache_txt")); press("set_cache_btn");
    printf("cache queued: |%s| apply=%s\n", get("set_cache_txt"), get("apply_state"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "az")) {   /* the A-Z filter: a letter keeps only plugins starting with it, ALL clears it */
    for (int i = 0; i < 40 && !strcmp(get("card1"), ""); i++) usleep(250000);
    printf("start: f=%s |%s| |%s|\n", get("az_f"), get("az_txt"), get("card1"));
    press("az_btn");
    printf("open: %s\n", get("az_open"));
    press("az_pick27");   /* Z */
    printf("after Z: open=%s f=%s |%s| card1=|%s|\n", get("az_open"), get("az_f"), get("az_txt"), get("card1"));
    usleep((tapms() + 30) * 1000); press("az_btn"); press("az_pick2");   /* A: a real second tap comes after the double-tap window */
    printf("after A: open=%s f=%s |%s| card1=|%s|\n", get("az_open"), get("az_f"), get("az_txt"), get("card1"));
    usleep((tapms() + 30) * 1000); press("az_btn"); press("az_pick28");   /* ALL */
    printf("after ALL: f=%s |%s| card1=|%s|\n", get("az_f"), get("az_txt"), get("card1"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "about")) {   /* ABOUT: the running version, the installed copy, this MPC */
    printf("about: |%s|\n|%s|\n|%s|\n|%s|\n", get("about_ver"), get("about_inst"), get("about_dev"), get("about_net"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "patches")) {   /* PATCHES: the list, CHECK runs status after the checksum, a wrong checksum is never run */
    for (int i = 1; i <= 3; i++) {
      char t[24], p[24], c[24], f[24];
      snprintf(t, sizeof t, "pat%d_title", i); snprintf(p, sizeof p, "pat%d_pill", i); snprintf(c, sizeof c, "pat%d_canchk", i); snprintf(f, sizeof f, "pat%d_for", i);
      printf("pat%d: %s pill=%s canchk=%s |%s|\n", i, get(t), get(p), get(c), get(f));
    }
    press("pat1_chk");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    printf("checked1: pill=%s |%s| canchk=%s\n", get("pat1_pill"), get("pat1_for"), get("pat1_canchk"));
    press("pat2_chk");
    for (int i = 0; i < 60 && !strcmp(get("pat2_pill"), "1"); i++) usleep(200000);
    printf("checked2: pill=%s |%s|\n", get("pat2_pill"), get("pat2_for"));
    press("pat3_chk"); usleep(500000);
    printf("checked3: pill=%s\n", get("pat3_pill"));
    printf("foot: %s\n", get("pat_foot"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "prestart")) {   /* PATCHES: a patch that restarts MPC runs detached (PM_DETACHED_RUN: in the foreground here), and the
                                                       next instance (MPC restarted) reports the result */
    press("pat_next");
    press("pat1_chk");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    printf("start: |%s| pill=%s act=%s |%s|\n", get("pat1_title"), get("pat1_pill"), get("pat1_canact"), get("pat1_for"));
    press("pat1_act");
    printf("asked: act=%s |%s|\n", get("pat1_canact"), get("status"));
    press("pat1_act");
    for (int i = 0; i < 100 && access("/tmp/openmpc-pm/patch-result", F_OK); i++) usleep(100000);
    printf("companion: marker=%d old=%d pill=%s\n", !access("/tmp/fx-comp-marker", F_OK), !access("/tmp/fx-comp-old", F_OK), get("pat2_pill"));
    for (int i = 0; i < 50 && !access("/tmp/openmpc-pm/patch-run.sh", F_OK); i++) usleep(100000);
    printf("launched: |%s| result=%d runner=%d script=%d\n", get("status"), !access("/tmp/openmpc-pm/patch-result", F_OK),
           !access("/tmp/openmpc-pm/patch-run.sh", F_OK), !access("/tmp/openmpc-pm/patch-fx-restart.sh", F_OK));
    press("pat1_act"); press("pat1_act");   /* taps while MPC is about to stop: ignored, not a second launch */
    usleep(300000);
    printf("again: |%s|\n", get("status"));
    printf("foot: |%s|\n", get("pat_foot"));
    void *m2 = e->create(NULL); e->destroy(m); m = m2;   /* MPC restarted: a new instance */
    for (int i = 0; i < 100 && !strstr(get("status"), "restarted"); i++) usleep(100000);
    printf("after restart: |%s| pill=%s act=%s\n", get("status"), get("pat1_pill"), get("pat1_canact"));
    press("pat1_act"); press("pat1_act");   /* UNDO, the same way */
    for (int i = 0; i < 100 && access("/tmp/openmpc-pm/patch-result", F_OK); i++) usleep(100000);
    m2 = e->create(NULL); e->destroy(m); m = m2;
    for (int i = 0; i < 100 && !strstr(get("status"), "restarted"); i++) usleep(100000);
    printf("after undo: |%s| pill=%s act=%s companion=%d\n", get("status"), get("pat1_pill"), get("pat1_canact"), !access("/tmp/fx-comp-marker", F_OK));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "pcompfail")) {   /* also_installs: a companion that fails to install stops the main patch before MPC stops */
    press("pat_next");
    press("pat1_chk");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    press("pat1_act"); press("pat1_act");
    for (int i = 0; i < 100 && !strstr(get("status"), "did not finish"); i++) usleep(100000);
    usleep(300000);
    printf("failed: |%s| result=%d runner=%d marker=%d\n", get("status"), !access("/tmp/openmpc-pm/patch-result", F_OK),
           !access("/tmp/openmpc-pm/patch-run.sh", F_OK), !access("/tmp/fx-patch-marker", F_OK));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "papply")) {   /* PATCHES: APPLY and UNDO need two taps; a patch that restarts MPC is offered too */
    press("pat1_chk");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    printf("start: pill=%s act=%s\n", get("pat1_pill"), get("pat1_canact"));
    press("pat1_act");
    printf("asked: act=%s pill=%s\n", get("pat1_canact"), get("pat1_pill"));
    press("pat1_act");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "3"); i++) usleep(200000);
    printf("applied: pill=%s act=%s |%s|\n", get("pat1_pill"), get("pat1_canact"), get("status"));
    press("pat1_act"); press("pat1_act");
    for (int i = 0; i < 60 && strcmp(get("pat1_pill"), "2"); i++) usleep(200000);
    printf("undone: pill=%s act=%s |%s|\n", get("pat1_pill"), get("pat1_canact"), get("status"));
    press("pat_next");
    press("pat1_chk");
    for (int i = 0; i < 60 && !strcmp(get("pat1_pill"), "1"); i++) usleep(200000);
    printf("restarting: |%s| pill=%s act=%s\n", get("pat1_title"), get("pat1_pill"), get("pat1_canact"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "bgheal")) {   /* the always-on daemon is older than the one this plugin ships: the manager's refresh reinstalls it */
    for (int i = 0; i < 50 && access("/tmp/bg-calls", F_OK); i++) usleep(200000);
    usleep(500000);
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "models")) {   /* entries for other devices are hidden when the model is known */
    set("kind", "3");   /* addins */
    int seen = 0;
    for (int pg = 0; pg < 8; pg++) {
      for (int r = 1; r <= 5; r++) { char k[24]; snprintf(k, sizeof k, "card%d", r); if (strstr(get(k), "Sample only")) seen = 1; }
      press("page_next");
    }
    printf("sample entry seen: %d (model %s)\n", seen, getenv("PM_MODEL") ? getenv("PM_MODEL") : "unknown");
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "pickshow")) {   /* a fresh start: which place does the restart prompt name first? */
    set("kind", "1"); press("r1_act"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    press("apply"); printf("first prompt: confirm=%s pick=%s |%s|\n", get("confirm"), get("confirm_pick"), get("confirm_dest"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "keys")) {   /* MPC delivers one tap on a drawn key as two presses with no release (Live III, 2026-10-30) */
    press("search_btn");
    set("k_A", "1"); set("k_A", "1");                                     /* one tap, delivered twice: one letter */
    printf("one tap on A delivered twice: |%s|\n", get("q_txt"));
    usleep((tapms() + 80) * 1000); set("k_A", "1"); set("k_A", "1");       /* a second tap on the same key, a finger later: a second letter */
    printf("then A again: |%s|\n", get("q_txt"));
    set("k_B", "1"); set("k_B", "1"); set("k_L", "1"); set("k_L", "1");    /* other keys right away are not held back, each tap still once */
    printf("then B, L quickly: |%s|\n", get("q_txt"));
    usleep((tapms() + 80) * 1000); set("k_L", "1"); set("k_L", "1");
    printf("then L again after a pause: |%s|\n", get("q_txt"));
    set("k_back", "1"); set("k_back", "1"); printf("one BACK tap delivered twice: |%s|\n", get("q_txt"));
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "localcard")) {   /* a local zip of an installed plugin (#782): its card is INSTALLED and offers Reinstall/Remove */
    set("kind", "1"); printf("INSTRUMENTS, all:\n"); cards();
    set("tab", "1"); printf("INSTALLED:\n"); cards();
    press("r1_act"); press("r1_remove"); printf("Remove queued:\n"); cards();
    press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    printf("after APPLY:\n"); cards();
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "wheel")) {   /* #11: the data wheel's highlight, its press, and who owns the input */
    char hl[8];
#define HL() (snprintf(hl, sizeof hl, "%s%s%s%s%s", get("hl1"), get("hl2"), get("hl3"), get("hl4"), get("hl5")), hl)
    set("kind", "0"); press("home_all");   /* the data wheel works on the list, not on the shelf home */
    printf("start: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    /* wsel counts half cards (two Q-Link ticks per card) */
    set("wsel", "4"); printf("wsel 4: hl=%s wsel=%s\n", HL(), get("wsel"));
    set("wsel", "5"); printf("wsel 5: hl=%s wsel=%s\n", HL(), get("wsel"));
    set("wsel", "14"); printf("wsel 14: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    set("wsel", "9999"); printf("wsel 9999: wsel=%s page=%s\n", get("wsel"), get("page_txt"));
    set("wsel", "-3"); printf("wsel -3: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    set("wsel", "6"); page("page_next", 0); printf("page_next: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    set("qpage", "0"); printf("qpage 0: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    set("qpage", "1"); printf("qpage 1: hl=%s wsel=%s page=%s\n", HL(), get("wsel"), get("page_txt"));
    set("qpage", "4"); printf("qpage 4: hl=%s wsel=%s page=%s qpage=%s\n", HL(), get("wsel"), get("page_txt"), get("qpage"));
    set("wsel", "2"); set("wsel_open", "1"); set("wsel_open", "0"); printf("press: view=%s hl=%s\n", get("view"), HL());
    set("wsel", "8"); printf("in details: wsel=%s\n", get("wsel"));
    press("d_back"); printf("back: view=%s hl=%s\n", get("view"), HL());
    press("r4_open"); press("d_back"); printf("touch r4: hl=%s wsel=%s\n", HL(), get("wsel"));
    set("az_btn", "1"); set("az_btn", "0"); set("wsel", "0"); printf("menu open: wsel=%s\n", get("wsel")); set("menu_close", "1"); set("menu_close", "0");
    set("kind", "2"); printf("kind changed: hl=%s\n", HL());
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "twin")) { set("kind", "2"); set("tab", "1"); printf("INSTALLED effects:\n"); cards(); e->destroy(m); return 0; }   /* #22 */
  if (argc > 1 && !strcmp(argv[1], "hand")) { set("kind", "2"); set("tab", "1"); printf("INSTALLED effects:\n"); cards(); e->destroy(m); return 0; }   /* plugins put there by hand */
  if (argc > 1 && !strcmp(argv[1], "status")) { cards(); e->destroy(m); return 0; }   /* what the manager says on its own (the last apply) */
  if (argc > 2 && !strcmp(argv[1], "one")) {   /* queue the effect called argv[2] and APPLY: the prepare step's verdict */
    if (argc > 4) set("tab", argv[4]);
    set("kind", argc > 3 ? argv[3] : "2");
    for (int p = 0, done = 0; p < 4 && !done; p++) {   /* the effects run to three pages now */
    for (int r = 1; r <= 5; r++) {
      char k[32];
      snprintf(k, sizeof k, "card%d_1", r);
      if (!strcmp(get(k), argv[2])) { snprintf(k, sizeof k, "r%d_act", r); press(k); done = 1; break; }
    }
    if (!done) page("page_next", 0);
    }
    press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    cards();
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "arch")) {   /* the zip for the device (tests/fixture.py "Dual", "Armonly"): EFFECTS, install card 1 */
    set("kind", "2"); cards();
    http_get("/api/state");   /* the web page lists what the screen does */
    press(argc > 2 ? "r2_act" : "r1_act"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    cards();
    e->destroy(m); return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "links")) {   /* a package that needs a symbolic link (tests/fixture.py "Linky"): queue it and APPLY */
    set("kind", "1"); printf("INSTRUMENTS: install Linky (card 1)\n"); cards();
    press("r1_act"); press("apply");
    for (int i = 0; i < 60 && strcmp(get("apply_state"), "3") && strcmp(get("apply_state"), "4"); i++) sleep(1);
    cards();
    e->destroy(m); return 0;
  }
  printf("DISCOVER\n"); cards();
  printf("details: tap card 2, BACK, thumbnail of card 1, page arrows ignored, queue from the details, BACK\n");
  set("card2_1", "1"); details(); press("d_back"); printf("  view=%s\n", get("view"));
  press("r1_open"); page("page_next", 0); details(); press("d_act"); details(); press("d_act"); press("d_back"); cards();
  printf("tag search: details of card 1, its first tag, then clear\n");
  press("r1_open"); press("d_tag1"); printf("  view=%s hdr=%s chip=%s\n", get("view"), get("hdr"), get("tag_txt")); cards();
  press("tag_clear"); printf("  hdr=%s\n", get("hdr")); cards();
  printf("search: type C H O, match rows, DONE; the chip reopens it; back, clear; the chip's x clears it\n");
  press("search_btn"); printf("  kb=%s hdr=%s |%s| %s\n", get("kb"), get("hdr"), get("q_txt"), get("kb_count"));
  press("k_C"); press("k_H"); press("k_O");
  printf("  |%s| %s\n  row1 %s [%s] %s | %s | state=%s\n  row2 %s [%s] %s | state=%s\n", get("q_txt"), get("kb_count"), get("sr1_vis"), get("sr1_init"),
         get("sr1_name"), get("sr1_meta"), get("sr1_state"), get("sr2_vis"), get("sr2_init"), get("sr2_name"), get("sr2_state"));
  press("k_done"); printf("  kb=%s hdr=%s chip=%s\n", get("kb"), get("hdr"), get("q_chip")); cards();
  press("search_btn"); press("k_back"); printf("  kb=%s |%s|\n", get("kb"), get("q_txt")); press("k_clear"); printf("  |%s| %s\n", get("q_txt"), get("kb_count"));
  press("k_space"); press("k_D"); press("k_X"); press("k_7"); printf("  |%s| %s\n", get("q_txt"), get("kb_count"));
  press("sr1_open"); printf("  details of the match: view=%s kb=%s %s\n", get("view"), get("d_name"), get("kb")); press("d_back");
  press("q_clear"); printf("  hdr=%s chip=%s\n", get("hdr"), get("q_chip"));
  printf("sort menu: open, a tap outside closes it; open again, Most downloaded; then Name; filter menu: Effects, then All\n");
  press("sort_btn"); printf("  sort_open=%s hl=%s\n", get("sort_open"), get("sort_hl")); press("menu_close"); printf("  sort_open=%s\n", get("sort_open"));
  press("sort_btn"); press("sort_pick3"); printf("  sort=%s (%s) open=%s\n", get("sort"), get("sort_txt"), get("sort_open")); cards();
  press("sort_pick4"); printf("  sort_pick while closed: sort=%s\n", get("sort"));
  press("sort_btn"); press("sort_pick4"); printf("  sort=%s (%s)\n", get("sort"), get("sort_txt")); cards();
  press("kind_btn"); printf("  kind_open=%s hl=%s\n", get("kind_open"), get("kind_hl")); press("kind_pick3"); printf("  kind=%s (%s)\n", get("kind"), get("kind_txt")); cards();
  press("kind_btn"); press("kind_pick1"); press("sort_btn"); press("sort_pick1"); printf("  back to %s, %s\n", get("kind_txt"), get("sort_txt"));
  page("page_next", 0); cards(); page("page_next", 1); cards();
  set("tab", "2"); printf("UPDATES\n"); cards();
  set("tab", "1"); printf("INSTALLED\n"); cards(); updates_first();
  /* the skin tab, told by the names MPC asks for (tab_shown) */
  /* a DISCOVER name settles after 60 ms with no MANAGE name; a MANAGE name counts unless a DISCOVER name came within 150 ms (a listing) */
  set("tab", "0"); get("wsel_name"); usleep(100000); tab_is("0", "DISCOVER opened"); set("tab", "1"); get("qpage_name"); usleep(100000); tab_is("0", "DISCOVER has no switch: a restored choice goes");
  usleep(300000); get("mwsel_name"); if (strcmp(get("tab"), "1") && strcmp(get("tab"), "2")) { printf("FAIL: MANAGE shows tab %s\n", get("tab")); exit(1); }
  get("wsel_name"); press("m_inst"); tab_is("1", "MANAGE: Installed"); press("m_upd"); tab_is("2", "MANAGE: Updates");
  /* MPC lists every name again and again while MANAGE is up (a cycle starting with wsel, device 2026-12-21): MANAGE stays */
  for (int c = 0; c < 3; c++) { get("wsel_name"); get("mwsel_name"); get("mqpage_name"); get("qpage_name"); usleep(80000); tab_is("2", "a listing cycle while MANAGE is up changes nothing"); }
  usleep(250000); get("wsel_name"); usleep(100000); tab_is("0", "back to DISCOVER");
  get("mqpage_name"); tab_is("0", "a listing of every name (wsel, then mwsel at once) is no tab");
  /* each tab keeps its own filters: one set on DISCOVER does not hide what MANAGE lists */
  {
    #define KIND(want, what) do { if (strcmp(get("kind"), want)) { printf("FAIL: kind %s, want %s: %s\n", get("kind"), want, what); exit(1); } } while (0)
    set("kind", "2");
    usleep(300000); get("mwsel_name"); KIND("0", "DISCOVER's filter followed to MANAGE"); set("kind", "1");
    usleep(300000); get("wsel_name"); usleep(100000); KIND("2", "DISCOVER lost its own filter");
    usleep(300000); get("mwsel_name"); KIND("1", "MANAGE lost its own filter"); set("kind", "0");
    usleep(300000); get("wsel_name"); usleep(100000); set("kind", "0"); tab_is("0", "DISCOVER after the filter check");
    printf("filters: DISCOVER and MANAGE keep their own\n");
    #undef KIND
  }
  /* DISCOVER's shelf home: kind pads, New this week (a developer's plugins of the week as one tile), Picks; only what is not installed */
  {
    #define HFAIL(...) do { printf("FAIL: shelf home: " __VA_ARGS__); printf("\n"); exit(1); } while (0)
    set("tab", "0"); press("home_show");
    if (strcmp(get("home"), "1")) HFAIL("not up after home_show (home=%s)", get("home"));
    int k1 = atoi(get("hk_n1")), k2 = atoi(get("hk_n2")), k3 = atoi(get("hk_n3"));
    printf("SHELF HOME: kinds %d / %d / %d | %s\n", k1, k2, k3, get("hn_head"));
    if (k1 + k2 + k3 <= 0) HFAIL("no plugins counted under the kind pads");
    {   /* MIDI (role midi) and the STYLE menu */
      int k4 = atoi(get("hk_n4")), k5 = atoi(get("hk_n5"));
      printf("SHELF KINDS: midi %d, apps %d\n", k4, k5);
      if (k5 != 2) HFAIL("apps count %d (the fixture lists two MPC apps, one Force app, one unsafe id)", k5);
      if (strcmp(get("app_t1"), "Alpha app") || strcmp(get("app_t2"), "Beta app") || strcmp(get("app_t3"), "") || strcmp(get("app_s1"), "Alpha app summary") || strcmp(get("app_v2"), "1.0.0"))
        HFAIL("app rows: '%s' / '%s' / '%s'", get("app_t1"), get("app_t2"), get("app_t3"));
      {   /* the Apps list: pad 5, a tile each, one app's info page, and the way back */
        if (strcmp(get("apps"), "0")) HFAIL("apps list up on the shelf home (apps=%s)", get("apps"));
        press("hk_open5");
        if (strcmp(get("apps"), "1") || strcmp(get("kind"), "5") || strcmp(get("home"), "2") || strcmp(get("style_show"), "0") || strcmp(get("empty"), "0"))
          HFAIL("pad 5: apps %s kind %s home %s style_show %s empty %s", get("apps"), get("kind"), get("home"), get("style_show"), get("empty"));
        if (strcmp(get("r1_vis"), "1") || strcmp(get("r2_vis"), "1") || strcmp(get("r3_vis"), "0")) HFAIL("app rows shown: %s %s %s", get("r1_vis"), get("r2_vis"), get("r3_vis"));
        if (strcmp(get("card1_1"), "Alpha app") || strcmp(get("card2_1"), "Beta app") || strcmp(get("r1_state"), "0") || strcmp(get("r1_meta"), "by Fixture  \xc2\xb7  v1.0.0") || strcmp(get("r1_info"), "Alpha app summary"))
          HFAIL("app row: '%s' '%s' state %s meta '%s' info '%s'", get("card1_1"), get("card2_1"), get("r1_state"), get("r1_meta"), get("r1_info"));
        if (!strstr(get("summary"), "2 MPC apps")) HFAIL("apps summary '%s'", get("summary"));
        press("r3_open");   /* no third app: nothing opens */
        if (strcmp(get("apps"), "1")) HFAIL("a row with no app opened a page (apps=%s)", get("apps"));
        press("r2_act");    /* there is no action on an app */
        if (strcmp(get("apps"), "1") || strcmp(get("r2_state"), "0")) HFAIL("an app row acted (apps=%s)", get("apps"));
        press("r2_open");
        if (strcmp(get("apps"), "2") || strcmp(get("app_dt"), "Beta app") || strcmp(get("app_db"), "by Fixture") || strcmp(get("app_dv"), "Version 1.0.0") || strcmp(get("app_d1"), "Beta app summary") || strncmp(get("app_dl"), "https://", 8) || strcmp(get("r1_vis"), "0"))
          HFAIL("app page: apps %s '%s' '%s' '%s' '%s' '%s' rows %s", get("apps"), get("app_dt"), get("app_db"), get("app_dv"), get("app_d1"), get("app_dl"), get("r1_vis"));
        press("app_back");
        if (strcmp(get("apps"), "1") || strcmp(get("app_dt"), " ")) HFAIL("back from an app: apps %s, title '%s'", get("apps"), get("app_dt"));
        press("r1_open"); press("hk_open1");   /* another kind: the app page is gone */
        if (strcmp(get("apps"), "0")) HFAIL("apps still up under kind 1 (apps=%s)", get("apps"));
        press("hk_open5"); press("home_show");
        if (strcmp(get("apps"), "0") || strcmp(get("home"), "1")) HFAIL("home_show from the apps: apps %s home %s", get("apps"), get("home"));
        press("hk_open5");
        if (strcmp(get("apps"), "1")) HFAIL("the app page came back by itself (apps=%s)", get("apps"));
        press("home_show");
        printf("SHELF APPS OK\n");
      }
      if (strcmp(get("style_show"), "0")) HFAIL("STYLE offered on the shelf home (style_show='%s' kind=%s)", get("style_show"), get("kind"));
      press("hk_open1");
      if (strcmp(get("kind"), "1") || strcmp(get("style_show"), "1")) HFAIL("pad 1: kind %s, style_show %s", get("kind"), get("style_show"));
      int ns = atoi(get("style_n")), tot = atoi(get("style_cnt1")), sum = 0;
      if (ns < 2 || strcmp(get("style_name1"), "All styles") || tot <= 0) HFAIL("STYLE rows %d, first '%s' (%d)", ns, get("style_name1"), tot);
      for (int j = 2; j <= ns; j++) { char k[24]; snprintf(k, sizeof k, "style_cnt%d", j); sum += atoi(get(k)); }
      if (sum != tot) HFAIL("style counts add up to %d, All says %d", sum, tot);
      char want[60]; snprintf(want, sizeof want, "%s", get("style_name2")); int wc = atoi(get("style_cnt2"));
      printf("  STYLE: %d rows, All %d, then %s %d\n", ns, tot, want, wc);
      press("style_btn");
      if (strcmp(get("style_open"), "1")) HFAIL("STYLE menu did not open");
      press("style_pick2");
      if (strcmp(get("style_open"), "0") || strcasecmp(get("style_txt"), want)) HFAIL("picked %s, chip reads '%s'", want, get("style_txt"));
      {
        int nv = 0; char c[40]; snprintf(c, sizeof c, "%s", get("style_cnt2"));
        if (atoi(c) != wc) HFAIL("count of the chosen style changed to %s", c);
      }
      press("kind_btn"); press("kind_pick3");   /* effects: the style goes back to All */
      if (strcmp(get("kind"), "2") || strcmp(get("style_txt"), "STYLE")) HFAIL("kind change kept the style: kind %s chip '%s'", get("kind"), get("style_txt"));
      press("kind_btn"); press("kind_pick5");   /* MIDI */
      if (strcmp(get("kind"), "4")) HFAIL("MIDI row sets kind %s", get("kind"));
      press("home_show");
      if (strcmp(get("kind"), "0") || strcmp(get("home"), "1")) HFAIL("SHELVES left kind %s home %s", get("kind"), get("home"));
    }
    if (strncmp(get("hn_head"), "NEW THIS WEEK", 13)) HFAIL("heading: %s", get("hn_head"));
    int batch = 0, shown = 0;
    for (int t = 1; t <= 3; t++) {
      char k[24], v[200];
      snprintf(k, sizeof k, "hn%d_vis", t);
      if (strcmp(get(k), "1")) continue;
      shown++;
      snprintf(k, sizeof k, "hn%d_batch", t); int is_batch = !strcmp(get(k), "1"); batch += is_batch;
      snprintf(k, sizeof k, "hn%d_t", t); snprintf(v, sizeof v, "%s", get(k));
      char sub[200], bd[40]; snprintf(k, sizeof k, "hn%d_w", t); snprintf(sub, sizeof sub, "%s", get(k));
      snprintf(k, sizeof k, "hn%d_b", t); snprintf(bd, sizeof bd, "%s", get(k));
      printf("  new %d: %s%s | %s | %s\n", t, is_batch ? "[batch] " : "", v, sub, bd);
      if (!v[0] || v[0] == ' ' || !(strstr(sub, "added") || strstr(sub, "latest")) || !strstr(bd, "NEW")) HFAIL("tile %d reads '%s' / '%s' / '%s'", t, v, sub, bd);
      if (is_batch && atoi(bd) < 2) HFAIL("batch tile %d says %s", t, bd);
      snprintf(k, sizeof k, "hn%d_c", t);
      if (strcmp(get(k), is_batch ? "SEE THEM" : "OPEN")) HFAIL("tile %d button reads '%s'", t, get(k));
      snprintf(k, sizeof k, "hn%d_ns", t); snprintf(v, sizeof v, "hn%d_shot", t);
      if (strcmp(get(k), !strcmp(get(v), "0") ? "1" : "0")) HFAIL("tile %d: no-screenshot flag %s with shot %s", t, get(k), get(v));
      snprintf(k, sizeof k, "hn%d_state", t);
      if (strcmp(get(k), "1")) HFAIL("tile %d shows a plugin that is not offered for install (state %s)", t, get(k));
    }
    if (!shown) HFAIL("no New this week tile");
    int picks = 0;
    for (int t = 1; t <= 3; t++) {
      char k[24];
      snprintf(k, sizeof k, "hp%d_vis", t);
      if (strcmp(get(k), "1")) continue;
      picks++;
      { char nm[64], by[64], ok[64]; snprintf(k, sizeof k, "hp%d_t", t); snprintf(nm, sizeof nm, "%s", get(k)); snprintf(k, sizeof k, "hp%d_s", t); snprintf(by, sizeof by, "%s", get(k));
        snprintf(k, sizeof k, "hp%d_ok", t); snprintf(ok, sizeof ok, "%s", get(k)); printf("  pick %d: %s | %s | %s\n", t, nm, by, ok); }
      snprintf(k, sizeof k, "hp%d_state", t);
      if (strcmp(get(k), "1")) HFAIL("pick %d is not offered for install (state %s)", t, get(k));
    }
    if (!picks) HFAIL("no Picks");
    /* a kind pad opens that kind's list; the shelf home is gone, and home_show brings it back with nothing filtered */
    press("hk_open2");
    if (strcmp(get("home"), "2") || strcmp(get("kind"), "2")) HFAIL("a kind pad: home=%s kind=%s", get("home"), get("kind"));
    for (int t = 1; t <= 3; t++) {   /* nothing of the shelf's tiles is shown over a list: the skin draws a tile wherever its vis / state say so */
      char k[24];
      const char *pre[2] = {"hn", "hp"};
      for (int q = 0; q < 2; q++) {
        snprintf(k, sizeof k, "%s%d_vis", pre[q], t); if (strcmp(get(k), "0")) HFAIL("%s still shown over the list", k);
        snprintf(k, sizeof k, "%s%d_state", pre[q], t); if (strcmp(get(k), "0")) HFAIL("%s still set over the list", k);
        snprintf(k, sizeof k, "%s%d_ns", pre[q], t); if (strcmp(get(k), "0")) HFAIL("%s still set over the list", k);
      }
    }
    if (strcmp(get("hn_more"), "2") || strcmp(get("hn_less"), "2")) HFAIL("the pager arrows show over the list (%s / %s)", get("hn_more"), get("hn_less"));
    press("home_show");
    if (strcmp(get("home"), "1") || strcmp(get("kind"), "0")) HFAIL("home_show left home=%s kind=%s", get("home"), get("kind"));
    /* a batch tile opens that developer's plugins, the newest first; a single tile or a pick opens its page and BACK returns to the shelf home */
    for (int pg = 0; !batch && pg < 12; pg++) {   /* the batch tiles sit further down: page to the first */
      if (strcmp(get("hn_more"), "1")) break;
      press("hn_next"); usleep(300000);
      for (int t = 1; t <= 3; t++) { char k[24]; snprintf(k, sizeof k, "hn%d_batch", t); if (!strcmp(get(k), "1")) batch = 1; }
    }
    if (!batch) HFAIL("no batch tile among %s", get("hn_pg"));
    printf("  tiles page %s, hn_less=%s\n", get("hn_pg"), get("hn_less"));
    if (strncmp(get("hn_pg"), "1/", 2) && strcmp(get("hn_less"), "1")) HFAIL("previous is not offered on page %s", get("hn_pg"));   /* a developer's week is one tile: the first batch can be on page 1 */
    {
      int t = 1;
      for (; t <= 3; t++) { char k[24]; snprintf(k, sizeof k, "hn%d_batch", t); if (!strcmp(get(k), "1")) break; }
      char k[24], who[64]; snprintf(k, sizeof k, "hn%d_t", t); snprintf(who, sizeof who, "%s", get(k));
      snprintf(k, sizeof k, "hn_open%d", t); press(k);
      if (strcmp(get("home"), "2") || strcmp(get("sort"), "1") || strcmp(get("r1_vis"), "1")) HFAIL("a batch tile: home=%s sort=%s r1_vis=%s", get("home"), get("sort"), get("r1_vis"));
      printf("  batch tile opened %s's list: %s\n", who, get("summary"));
      press("home_show");
    }
    press("hp_open1");
    if (strcmp(get("view"), "1")) HFAIL("a pick did not open its page");
    press("d_back");
    if (strcmp(get("home"), "1")) HFAIL("BACK from a pick's page did not return to the shelf home");
    /* a search, the A-Z menu and the filters take the list; nothing hides the shelves again by itself */
    press("search_btn"); if (!strcmp(get("home"), "1")) HFAIL("search left the shelf home up");
    set("k_done", "1"); press("home_show");
    press("hn_all"); if (strcmp(get("home"), "2") || strcmp(get("sort"), "1")) HFAIL("see all new: home=%s sort=%s", get("home"), get("sort"));
    press("home_show"); set("sort", "0");
    /* MANAGE and back: the shelf home again */
    press("hk_open1"); set("tab", "1"); get("mwsel_name"); usleep(400000); get("wsel_name"); usleep(100000); set("tab", "0");
    printf("  shelf home: ok\n");
  }
  set("tab", "0"); set("kind", "2"); printf("EFFECTS\n"); cards(); set("kind", "0");
  printf("INSTALLED: menu on card 1 (if any), then DISCOVER (instruments): queue card 2 and UPDATE ALL\n");
  /* INSTRUMENTS only: on the live catalog card 2 of ALL can be an addin, which a device with no addin folder refuses (2026-11-13: a
     fresh addin release sorted first and every device run stopped at "has no install location") */
  set("tab", "1"); press("r1_more"); cards(); set("tab", "0"); press("r1_remove"); set("kind", "1"); press("r2_act"); set("kind", "0"); press("update_all"); cards();
  press("apply"); wait_for("apply_state", "3"); cards();
  printf("APPLY again: the restart prompt; CANCEL keeps it ready, a tab tap is ignored while it shows\n");
  press("apply"); prompt(); set("tab", "1"); printf("  tab=%s\n", get("tab")); press("confirm_cancel"); prompt();
  printf("  apply_state=%s\n", get("apply_state"));
  press("apply"); prompt(); press("confirm_go"); sleep(1); cards();
  e->destroy(m); return 0;
}
