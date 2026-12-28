/* What the screen gets for controller scripts with a helper (tests/run.sh, section devaddins): the pad's count, the rows' tags, the question.
 * Built like drive.c, with the engine included; the fixture is catalog-devices.json and controllers.json in vst/build/tests/devaddins. */
#define _GNU_SOURCE
#include "../src/manager.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
static mgr_t *M;
static nview_t V;
static const nrow_t *row(const char *id) { for (int i = 0; i < V.nrow; i++) if (!strcmp(V.row[i].id, id)) return &V.row[i]; return NULL; }
static void press(const char *k) { mgr_set_param(M, k, "1"); mgr_set_param(M, k, "0"); usleep(300000); }
int main(void) {
    M = mgr_create(NULL);
    CHECK(M != NULL, "engine");
    if (!M) return 1;
    for (int i = 0; i < 300 && !(M->nctl && M->loaded); i++) usleep(100000);
    M->home = 1; nview_fill(M, &V);
    CHECK(V.home && V.kind_n[6] == 5 && V.kind_n[3] == 2, "the pads: Controllers 5, Addins 2 (%d %d)", V.kind_n[6], V.kind_n[3]);
    for (int i = 0; i < V.nnews; i++) CHECK(!strstr(V.news[i].id, "pad"), "New this week offers %s", V.news[i].id);
    press("nv_kind6"); nview_fill(M, &V);
    const nrow_t *a = row("pad-one"), *b = row("lib-pad"), *c = row("lua-pad"), *o = row("old-pad");
    CHECK(V.total == V.kind_n[6] && a && b && c && o, "the shelf lists what its pad counted (%d vs %d)", V.total, V.kind_n[6]);
    if (a && b && c && o) {
        CHECK(a->devs == 1 && b->devs == 2 && c->devs == 0 && c->app, "tags: %d %d %d", a->devs, b->devs, c->devs);
        CHECK(a->state == S_INSTALL && o->state == S_UPDATE, "installed ones stay on the shelf (%d %d)", a->state, o->state);
        CHECK(!strncmp(c->meta, "Lua only", 8), "%s", c->meta);
    }
    CHECK(!row("step-thing") && !row("dupe-thing"), "the Controllers shelf has a script that maps no controller");
    press("nv_kind3"); nview_fill(M, &V);
    const nrow_t *s = row("step-thing"), *d = row("dupe-thing");
    CHECK(V.total == 2 && s && d, "Addins lists both scripts (%d)", V.total);
    if (s && d) CHECK(s->devs == 2 && d->app && d->state == S_INSTALL, "tags: %d %d %d", s->devs, d->app, d->state);
    for (int lib = 0; lib < 2; lib++) {
        snprintf(M->cwarn, sizeof M->cwarn, "%s", lib ? "lib-pad" : "pad-one"); nview_fill(M, &V);
        CHECK(V.modal == MODAL_CWARN && V.cw_lib == lib && !strcmp(V.cw_name, lib ? "Lib Pad" : "Pad One"), "the question for %s (%d)", V.cw_name, V.cw_lib);
        M->cwarn[0] = 0;
    }
    mgr_set_param(M, "tab", "1"); mgr_set_param(M, "kind", "6"); nview_fill(M, &V);
    CHECK(V.total == 1 && V.kind_n[6] == 1 && V.kind_n[0] == 1, "MANAGE counts the installed one (%d %d %d)", V.total, V.kind_n[6], V.kind_n[0]);
    if (!bad) printf("devaddins_view OK\n");
    return bad != 0;
}
