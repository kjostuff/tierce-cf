/* test_nvlist.c : listes Navidrome gardees sur la carte (jamendo.c + nvlist.c) face a un faux serveur. Depuis app/ :
 * cc -g -fsanitize=address,undefined -DNVL_DIR='"/tmp/nvltest/navidrome"' -I. tools/test_nvlist.c jamendo.c nvlist.c json.c -lpthread -o /tmp/test_nvlist */
#define _GNU_SOURCE
#include "../jamendo.h"
#include "../nvlist.h"
#include "../web.h"
#include "../subsonic.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <time.h>
static int bad, card = 1;
#define OK(c) do { if (!(c)) { bad++; printf("ECHEC ligne %d : %s\n", __LINE__, #c); } } while (0)
double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
void L(const char *f, ...) { if (getenv("V")) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar('\n'); } }
int sd_mounted(void) { return card; }
const char *tr(const char *s) { return s; }
const char *trc(long n, const char *a, const char *b) { static __thread char o[64]; snprintf(o, sizeof o, n > 1 ? b : a, (int)n); return o; }
uint16_t *cover_decode(const uint8_t *i, size_t l, int p) { (void)i; (void)l; (void)p; return NULL; }
int lib_match(const char *q, const char *a, const char *b) { (void)q; (void)a; (void)b; return 0; }
lib_t *lib_online(const otrack_t *v, int n) { (void)v; lib_t *l = calloc(1, sizeof *l); l->refs = 1; l->ntr = n; return l; }
lib_t *lib_compose(const lib_t *a, const int *ia, int na, const lib_t *b, const int *ib, int nb) { (void)a; (void)ia; (void)b; (void)ib; lib_t *l = calloc(1, sizeof *l); l->refs = 1; l->ntr = na + nb; return l; }
void lib_unref(lib_t *l) { if (!--l->refs) free(l); }
static uint32_t who = 1;
uint32_t nv_account(void) { return who; }
int nv_configured(void) { return 1; }
int nv_id_ok(const char *i) { return i[0] != 0; }
void nv_encode(char *o, size_t n, const char *s) { snprintf(o, n, "%s", s); }
int nv_url(char *o, size_t n, const char *m, const char *p) { snprintf(o, n, "%s?%s", m, p); return 0; }
int nv_cover_url(const char *c, int p, char *o, size_t n) { (void)c; (void)p; (void)o; (void)n; return -1; }
int web_last_status(void) { return 0; }
void web_abort(webcancel_t *c) { c->stop = 1; }
/* faux serveur : « total » albums numerotes a partir de « first » ; down : muet ; refused : compte refuse */
static volatile int total = 5, first, down, refused, delay_ms, calls;
unsigned char *web_get(const char *url, size_t max, size_t *len, webcancel_t *c)
{
    (void)max;
    calls++;
    for (int k = 0; k < (down ? 60 : delay_ms); k += 5) { usleep(5000); if (c->stop) return NULL; }
    if (down) return NULL;
    char *o = malloc(200000);
    const char *q = strstr(url, "offset=");
    int off = q ? atoi(q + 7) : 0, l;
    if (refused) l = sprintf(o, "{\"subsonic-response\":{\"status\":\"failed\",\"error\":{\"code\":40}}}");
    else if (!strncmp(url, "getAlbum?", 9)) {
        l = sprintf(o, "{\"subsonic-response\":{\"status\":\"ok\",\"album\":{\"song\":[");
        for (int i = 0; i < total; i++) l += sprintf(o + l, "%s{\"id\":\"t%d\",\"title\":\"T%d\",\"suffix\":\"flac\",\"duration\":10}", i ? "," : "", i + first, i + first);
        l += sprintf(o + l, "]}}}");
    } else {
        l = sprintf(o, "{\"subsonic-response\":{\"status\":\"ok\",\"albumList2\":{\"album\":[");
        for (int i = off; i < total && i < off + 100; i++) l += sprintf(o + l, "%s{\"id\":\"a%d\",\"name\":\"A%d\",\"songCount\":3}", i > off ? "," : "", i + first, i + first);
        l += sprintf(o + l, "]}}}");
    }
    *len = (size_t)l;
    return (unsigned char *)o;
}
static int K = JQ_NV_NEW;
static jpage_t *cur(void) { return jm_peek(K, 0, K == JQ_NV_ALBUM ? "x" : ""); }
static jpage_t *open_page(void) { const char *t = K == JQ_NV_ALBUM ? "x" : ""; jm_touch(K, 0, t); return jm_page(K, 0, t); }
static double until(int (*f)(void), double max)       /* tourne comme l'interface, jusqu'a f() ; duree, ou -1 */
{
    double t = mono();
    for (;;) {
        jm_poll();
        if (f()) return mono() - t;
        jm_refresh_idle(cur());
        if (mono() - t > max) return -1;
        usleep(2000);
    }
}
static int shown(void) { jpage_t *p = cur(); return p && p->state == JS_OK && p->n; }
static int fresh(void) { return shown() && !cur()->stale; }
static int late(void) { return shown() && cur()->stale == 2; }
static int failed(void) { jpage_t *p = cur(); return p && p->state == JS_ERR; }
static int nokey(void) { jpage_t *p = cur(); return p && p->state == JS_NOKEY; }
static int more(void) { jpage_t *p = cur(); return p && p->n > 100; }
static int never(void) { return 0; }
int main(void)
{
    system("rm -rf /tmp/nvltest; mkdir -p /tmp/nvltest");
    /* premiere fois : rien sur la carte */
    delay_ms = 100;
    open_page(); OK(until(shown, 2) >= 0.09); OK(cur()->n == 5 && !cur()->stale);
    /* memoire oubliee (redemarrage) : la carte d'abord, le serveur ensuite, un album de plus en tete */
    jm_forget(-1); delay_ms = 400; total = 6; first = -1;
    open_page(); double t = until(shown, 2); OK(t >= 0 && t < 0.1); OK(cur()->n == 5 && cur()->stale == 1);
    OK(until(fresh, 2) > 0.2); OK(cur()->n == 6 && !strcmp(cur()->it[0].name, "A-1"));
    /* page en memoire rouverte : affichee, et le serveur est interroge quand meme ; contenu identique : meme version */
    int c = calls; unsigned rev = cur()->rev;
    open_page(); OK(shown() && cur()->stale == 1); OK(until(fresh, 2) > 0.2); OK(calls == c + 1 && cur()->rev == rev);
    until(never, 0.3); OK(calls == c + 1);                                      /* et une seule fois */
    /* autre page ouverte pendant la mise a jour : celle-ci reprend ensuite */
    total = 7; open_page(); until(never, 0.05); K = JQ_NV_ALBUM; open_page(); OK(until(shown, 2) >= 0);
    K = JQ_NV_NEW; OK(until(fresh, 2) >= 0 && cur()->n == 7);
    /* serveur muet : la liste reste, signalee, puis se remet a jour seule */
    down = 1; jm_forget(-1); open_page(); t = until(late, 5); OK(t >= 0 && t < 1); OK(cur()->n == 7);
    down = 0; total = 8; OK(until(fresh, 30) >= 0 && cur()->n == 8);
    /* serveur muet et rien de garde : echec ordinaire */
    down = 1; K = JQ_NV_PLAYED; open_page(); OK(until(failed, 12) >= 0); down = 0; K = JQ_NV_NEW;
    /* « Voir plus » pendant la mise a jour : la suite se raccorde a la liste neuve, sans doublon ni trou */
    total = 150; first = 0; open_page(); OK(until(fresh, 2) >= 0 && cur()->n == 100 && cur()->more);
    jm_forget(-1); total = 151; first = -1; open_page(); until(shown, 2); OK(cur()->stale == 1 && cur()->more);
    jm_more(K, 0, ""); OK(cur()->more == 2 && cur()->want_more); OK(until(more, 3) >= 0); OK(cur()->n == 151 && !cur()->more);
    for (int i = 0; i < cur()->n; i++) { char w[16]; snprintf(w, sizeof w, "A%d", i - 1); if (strcmp(cur()->it[i].name, w)) { OK(!"ordre"); break; } }
    /* titres d'un album */
    K = JQ_NV_ALBUM; total = 3; open_page(); OK(until(fresh, 3) >= 0 && cur()->n == 3 && cur()->lib);
    jm_forget(-1); total = 4; open_page(); OK(until(shown, 1) < 0.1 && cur()->n == 3); OK(until(fresh, 3) >= 0 && cur()->n == 4);
    /* compte refuse : la liste gardee disparait */
    refused = 1; jm_forget(-1); open_page(); OK(until(nokey, 3) >= 0 && !cur()->n); refused = 0;
    /* autre compte : rien de l'ancien */
    who = 2; jm_forget(-1); open_page(); until(never, 0.1); OK(!shown()); OK(until(fresh, 3) >= 0);
    /* fichier coupe : ignore */
    system("for f in /tmp/nvltest/navidrome/*; do truncate -s 60 $f; done");
    jm_forget(-1); open_page(); until(never, 0.1); OK(!shown()); OK(until(fresh, 3) >= 0);
    /* effacement ; sans carte */
    nvl_clear(); OK(system("[ -z \"$(ls /tmp/nvltest/navidrome)\" ]") == 0);
    card = 0; jm_forget(-1); open_page(); OK(until(fresh, 3) >= 0); OK(system("[ -z \"$(ls /tmp/nvltest/navidrome)\" ]") == 0); card = 1;
    /* tirage au sort et recherche : jamais gardes */
    K = JQ_NV_RANDOM; open_page(); OK(until(fresh, 3) >= 0); OK(system("[ -z \"$(ls /tmp/nvltest/navidrome)\" ]") == 0);
    jm_forget(-1);
    printf(bad ? "%d echec(s)\n" : "tout est bon\n", bad);
    return bad != 0;
}
