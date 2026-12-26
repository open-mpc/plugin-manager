/* Launcher apps from the Apps shelf (catalog kind "tool"), against the fixture's tool zips over file:// (tests/fixture.py device_tools.json):
 * INSTALL, UPDATE and REMOVE through the row keys, and what must be refused. Built like drive.c, with the engine included. */
#define _GNU_SOURCE
#include "../src/manager.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
#define L "/tmp/pm-launchers-test"
#define C "/tmp/pm-devices-test"
static mgr_t *M;
static void settle(void) {   /* the job thread has taken the job and finished it */
    usleep(300000);
    for (int i = 0; i < 200; i++) {
        pthread_mutex_lock(&M->mu);
        int idle = !M->busy && !M->job;
        pthread_mutex_unlock(&M->mu);
        if (idle) return;
        usleep(100000);
    }
}
static int state(int row) { char k[16], b[16]; snprintf(k, sizeof k, "r%d_state", row); mgr_get_param(M, k, b, sizeof b); return atoi(b); }
static void tap(int row) { char k[16]; snprintf(k, sizeof k, "r%d_act", row); mgr_set_param(M, k, "1"); mgr_set_param(M, k, "0"); settle(); usleep(300000); }
static int exists(const char *p) { return access(p, F_OK) == 0; }
static void status(char *b, size_t n) { mgr_get_param(M, "status", b, (int)n); }
int main(void) {
    system("rm -rf " L " " C " /tmp/pm-ctl-escaped.txt /tmp/pm-addins-test /tmp/pm-tool-escaped.txt /tmp/pm-tool-uninstall-ran; mkdir -p /tmp/openmpc-pm /tmp/pm-addins-test/fx-old-addin");
    setenv("PM_ADDINS", "/tmp/pm-addins-test", 1);
    setenv("PM_LAUNCHERS", L, 1);
    setenv("PM_DEVICES", C, 1);
    setenv("PM_TILES_RAM", "1", 1);
    M = mgr_create(NULL);
    CHECK(M != NULL, "engine");
    if (!M) return 1;
    for (int i = 0; i < 300 && !(M->napp && M->loaded); i++) usleep(100000);
    CHECK(M->napp == 6, "six listed apps (%d)", M->napp);
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    CHECK(state(1) == S_INSTALL && state(2) == S_INSTALL && state(3) == S_INSTALL && state(4) == S_INSTALL, "four launcher apps offer INSTALL (%d %d %d %d)", state(1), state(2), state(3), state(4));
    CHECK(state(5) == S_INSTALL, "the fifth offers INSTALL (%d)", state(5));
    CHECK(M->app[5].tool == 0 && M->app[0].tool == 1 && M->app[4].tool == 1, "an app over plain http is listed only (the sixth, on the next page)");
    /* refused: a name that climbs out, the wrong folder, a wrong sha256: nothing is installed, nothing escapes */
    tap(2);
    CHECK(!exists(L "/tool-evil") && !exists("/tmp/pm-tool-escaped.txt") && state(2) == S_INSTALL, "a zip with a name that climbs out is refused");
    tap(3);
    CHECK(!exists(L "/tool-wrong") && !exists(L "/other") && state(3) == S_INSTALL, "a zip of another folder is refused");
    tap(4);
    CHECK(!exists(L "/tool-nosha") && state(4) == S_INSTALL, "a zip that does not match its sha256 is refused");
    char st[300];
    status(st, sizeof st);
    CHECK(st[0], "a status line says so");
    /* an add-in it replaces is still there: refused, with the reason; gone: installed */
    tap(5);
    status(st, sizeof st);
    CHECK(!exists(L "/tool-conf") && state(5) == S_INSTALL && strstr(st, "fx-old-addin"), "refused while the old add-in is installed (%s)", st);
    system("rmdir /tmp/pm-addins-test/fx-old-addin");
    tap(5);
    CHECK(exists(L "/tool-conf/launcher.json") && state(5) == S_INSTALLED, "installed once the add-in is gone");
    system("rm -rf " L "/tool-conf");
    CHECK(!exists(L "/tool-http"), "nothing from the plain http app");
    /* install */
    tap(1);
    CHECK(exists(L "/tool-good/launcher.json") && exists(L "/tool-good/start.sh") && exists(L "/tool-good/sub/data.txt"), "installed: its files");
    char v[64] = "";
    FILE *f = fopen(L "/tool-good/.pm-installed", "r");
    if (f) { if (!fgets(v, sizeof v, f)) v[0] = 0; fclose(f); }
    CHECK(!strncmp(v, "1.2.0", 5), "the marker names the version (%s)", v);
    CHECK(state(1) == S_INSTALLED, "INSTALLED (%d)", state(1));
    CHECK(!exists(L "/.pm-new-tool-good") && !exists(L "/.pm-old-tool-good"), "no staging folders left");
    /* update: an older marker, a stray file the new folder must not keep */
    system("echo 1.0.0 > " L "/tool-good/.pm-installed; echo old > " L "/tool-good/stray.txt");
    M->rev++;   /* changed behind the engine: it looks again at the next change */
    CHECK(state(1) == S_UPDATE, "an older version offers UPDATE (%d)", state(1));
    tap(1);
    CHECK(state(1) == S_INSTALLED && !exists(L "/tool-good/stray.txt") && exists(L "/tool-good/launcher.json"), "updated: the folder is the new one");
    /* remove: the first tap only asks, the second removes and runs the folder's uninstall.sh */
    tap(1);
    CHECK(exists(L "/tool-good/launcher.json") && state(1) == S_INSTALLED, "the first tap on INSTALLED does not remove");
    status(st, sizeof st);
    CHECK(strstr(st, "again") != NULL, "it says to tap again (%s)", st);
    tap(1);
    CHECK(!exists(L "/tool-good") && exists("/tmp/pm-tool-uninstall-ran") && state(1) == S_INSTALL, "removed, its uninstall.sh ran");
    /* a folder put there by hand counts as installed, version unknown */
    system("mkdir -p " L "/tool-good && echo '{}' > " L "/tool-good/launcher.json");
    M->rev++;
    CHECK(state(1) == S_INSTALLED, "a hand-made folder is INSTALLED (%d)", state(1));
    /* an MPC OS older than the entry needs (min_os 3.11): no button, and the install is refused; a newer or unknown one is fine */
    setenv("PM_MPC_OS", "3.10.1", 1);
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    system("rm -rf " L "/tool-good");
    CHECK(state(1) == S_NONE, "no INSTALL on MPC OS 3.10.1 (%d)", state(1));
    M->tool_a = 0; M->tool_ctl = 0; M->tool_op = 1; do_tool(M);
    status(st, sizeof st);
    CHECK(!exists(L "/tool-good") && strstr(st, "needs MPC OS 3.11"), "the install is refused (%s)", st);
    setenv("PM_MPC_OS", "3.11.0.12", 1);
    M->rev++;
    CHECK(state(1) == S_INSTALL, "INSTALL on MPC OS 3.11.0.12 (%d)", state(1));
    unsetenv("PM_MPC_OS");
    /* the Controllers shelf: kind 6, its own list, installed into Devices (PM_DEVICES) */
    mgr_set_param(M, "nv_kind6", "1"); mgr_set_param(M, "nv_kind6", "0");
    CHECK(M->nctl == 5 && M->ctl[0].tool && M->ctl[0].script[0], "five controller scripts listed (%d)", M->nctl);
    CHECK(strstr(M->ctl[0].works, "Pad One") && strstr(M->ctl[0].works, "Pad Two"), "works_with kept (%s)", M->ctl[0].works);
    CHECK(M->kindf == 6 && state(1) == S_INSTALL && state(2) == S_INSTALL, "the shelf shows the controllers (%d %d)", state(1), state(2));
    tap(2);
    CHECK(!exists(C "/CtlNoLua") && state(2) == S_INSTALL, "a zip without the named .lua is refused");
    tap(3);
    CHECK(!exists(C "/CtlNoIni") && state(3) == S_INSTALL, "a zip without a .ini is refused");
    tap(4);
    CHECK(!exists(C "/CtlEvil") && !exists("/tmp/pm-ctl-escaped.txt"), "a zip that climbs out is refused");
    tap(5);
    CHECK(!exists(C "/CtlBad") && state(5) == S_INSTALL, "a wrong sha256 is refused");
    tap(1);
    CHECK(exists(C "/CtlGood/pad.ini") && exists(C "/CtlGood/pad.lua") && state(1) == S_INSTALLED, "installed into Devices");
    status(st, sizeof st);
    CHECK(strstr(st, "UNVERIFIED CONTROLLER SCRIPTS") != NULL, "it says what MPC needs (%s)", st);
    CHECK(!exists(L "/CtlGood") && !exists(C "/.pm-new-CtlGood"), "nothing in Launchers, no staging folder");
    tap(1);
    CHECK(exists(C "/CtlGood/pad.ini"), "the first tap on INSTALLED does not remove");
    tap(1);
    CHECK(!exists(C "/CtlGood") && state(1) == S_INSTALL, "removed");
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    CHECK(M->kindf == 5 && state(1) == S_INSTALL, "the Apps shelf is the Apps shelf again");
    /* MANAGE: what is installed, launcher apps and controllers too, under their own kind and under All; removed from the row, update or not */
    system("rm -rf " L "/tool-good " C "/CtlGood"); M->rev++;
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    tap(1);
    mgr_set_param(M, "nv_kind6", "1"); mgr_set_param(M, "nv_kind6", "0");
    tap(1);
    CHECK(exists(L "/tool-good/launcher.json") && exists(C "/CtlGood/pad.ini"), "installed again for MANAGE");
    mgr_set_param(M, "tab", "1");
    mgr_set_param(M, "nv_kind0", "1"); mgr_set_param(M, "nv_kind0", "0");
    static nview_t sn;
    nview_fill(M, &sn);
    int napps = 0;
    for (int i = 0; i < sn.nrow; i++) napps += sn.row[i].app;
    CHECK(sn.manage == 1 && napps == 2 && sn.kind_n[5] == 1 && sn.kind_n[6] == 1 && sn.kind_n[0] >= 2 && sn.installed >= 2, "All lists them: %d rows, kinds %d %d (all %d)", napps, sn.kind_n[5], sn.kind_n[6], sn.kind_n[0]);
    CHECK(sn.nrow >= 2 && strstr(sn.row[sn.nrow - 2].meta, "Launcher app") && strstr(sn.row[sn.nrow - 1].meta, "Controller"), "each says what it is");
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    nview_fill(M, &sn);
    CHECK(sn.nrow == 1 && !strcmp(sn.row[0].name, "tl-good title") && sn.row[0].state == S_INSTALLED, "Apps: the installed one (%d rows, %s)", sn.nrow, sn.row[0].name);
    mgr_set_param(M, "tab", "2");
    nview_fill(M, &sn);
    CHECK(sn.nrow == 0 && sn.updates == 0, "no update waiting: UPDATES is empty (%d, %d)", sn.nrow, sn.updates);
    system("echo 1.0.0 > " L "/tool-good/.pm-installed"); M->rev++;
    nview_fill(M, &sn);
    CHECK(sn.nrow == 1 && sn.row[0].state == S_UPDATE && sn.updates == 1 && sn.kind_n[5] == 1, "the update is listed and counted (%d rows, %d updates)", sn.nrow, sn.updates);
    /* its page offers both; the first REMOVE only asks */
    mgr_set_param(M, "row1_open", "1"); mgr_set_param(M, "row1_open", "0");
    nview_fill(M, &sn);
    CHECK(sn.app.n && sn.app.state == S_UPDATE && !strcmp(sn.app.title, "tl-good title"), "its page (%d %d %s)", sn.app.n, sn.app.state, sn.app.title);
    mgr_set_param(M, "app_back", "1"); mgr_set_param(M, "app_back", "0");
    /* UPDATE ALL takes it with the plugins */
    mgr_set_param(M, "update_all", "1"); mgr_set_param(M, "update_all", "0"); settle(); usleep(300000);
    nview_fill(M, &sn);
    CHECK(sn.updates == 0 && sn.nrow == 0, "UPDATE ALL updated it (%d)", sn.updates);
    system("echo 1.0.0 > " L "/tool-good/.pm-installed"); M->rev++;
    mgr_set_param(M, "row1_remove", "1"); mgr_set_param(M, "row1_remove", "0"); settle(); usleep(300000);
    CHECK(exists(L "/tool-good/launcher.json"), "the first REMOVE does not remove");
    mgr_set_param(M, "row1_remove", "1"); mgr_set_param(M, "row1_remove", "0"); settle(); usleep(300000);
    CHECK(!exists(L "/tool-good"), "removed with an update waiting");
    system("rm -rf " C "/CtlGood"); M->rev++;
    mgr_set_param(M, "tab", "0");
    mgr_set_param(M, "nv_kind5", "1"); mgr_set_param(M, "nv_kind5", "0");
    /* the Manager removing its own folder: its uninstall.sh stops the daemon's unit, so the removal is handed to a unit of its own. The engine
     * runs commands with a fixed PATH, so the stand-in systemd-run (records what it is given, then runs it) goes to /usr/bin: the test's
     * container has none */
    CHECK(!exists("/usr/bin/systemd-run"), "run this in the test container: a real systemd-run is here");
    if (!exists("/usr/bin/systemd-run")) {
        tap(1);
        CHECK(exists(L "/tool-good/launcher.json"), "installed again");
        system("mkdir -p /data/mpc-addins/pm-app && echo " L "/tool-good > /data/mpc-addins/pm-app/app.dir && rm -f /tmp/pm-tool-uninstall-ran && "
               "printf '#!/bin/sh\\nshift 2\\necho \"$@\" > /tmp/pm-handed-off\\nexec \"$@\"\\n' > /usr/bin/systemd-run && chmod +x /usr/bin/systemd-run");
        setenv("PM_APP_SERVER", "1", 1);
        /* its own folder is the version that runs, with or without a marker (a copy by hand was never offered an update), and on any drive */
        int me = -1; char v[48];
        for (int a = 0; a < M->napp; a++) if (!strcmp(M->app[a].folder, "tool-good")) me = a;
        system("rm -f " L "/tool-good/.pm-installed");
        CHECK(me >= 0 && tool_ver(M, 0, me, v, sizeof v) && !strcmp(v, PM_VERSION), "its own version without a marker (%d %s)", me, me >= 0 ? v : "");
        system("mkdir -p /tmp/pm-card && cp -a " L "/tool-good /tmp/pm-card/ && echo /tmp/pm-card/tool-good > /data/mpc-addins/pm-app/app.dir");
        CHECK(me >= 0 && tool_ver(M, 0, me, v, sizeof v) && !strcmp(v, PM_VERSION), "its own folder on another drive (%s)", me >= 0 ? v : "");
        system("rm -rf /tmp/pm-card && echo " L "/tool-good > /data/mpc-addins/pm-app/app.dir");
        tap(1);
        tap(1);
        for (int i = 0; i < 80 && exists(L "/tool-good"); i++) usleep(100000);
        CHECK(exists("/tmp/pm-handed-off"), "handed to systemd-run");
        CHECK(!exists(L "/tool-good") && exists("/tmp/pm-tool-uninstall-ran"), "its uninstall.sh ran and the folder is gone");
        system("rm -f /usr/bin/systemd-run /tmp/pm-handed-off /data/mpc-addins/pm-app/app.dir");
    }
    mgr_destroy(M);
    system("rm -rf " L " " C " /tmp/pm-addins-test /tmp/pm-tool-uninstall-ran");
    printf(bad ? "tools_engine_test: %d FAILED\n" : "tools_engine_test OK\n", bad);
    return bad != 0;
}
