/* mb.c : voir mb.h. Verifie contre le service le 2026-12-29 : il repond souvent 503 (surcharge generale, « Retry-After: 1 »)
 * a une demande juste, d'ou les essais espaces ; un nom seul ne suffit pas (« Air », « Phoenix », « Colleen »). */
#define _GNU_SOURCE
#include "mb.h"
#include "web.h"
#include "json.h"
#include "i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <dirent.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#ifndef MB_DIR
#define MB_DIR DATA_DIR "/mb"
#endif
#define API "https://musicbrainz.org/ws/2/"
#define CHOICES MB_DIR "/choix"
#define F_DIR MB_DIR "/f"
#define SPARE (2 << 20)                  /* place laissee libre sur /data : au-dela, une page n'est plus gardee */
#define DOC_MAX (500 * 1024)
#define TRIES 7                          /* refus (503) : attendre 2, 4, puis 8 s ; 38 s en tout avant d'abandonner */
#ifndef GAP_MS
#define GAP_MS 1100
#endif
#define NPAGES 6
#define GROUPS_MAX 300                   /* albums d'un artiste : trois demandes de 100 */

typedef struct { int kind; char key[MB_KEY], album[96]; } job_t;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static job_t job;
static int job_pending, job_active, started, done_ready;
static unsigned gen;                     /* change a chaque nouvelle demande : l'ancienne s'arrete */
static mbpage_t done;
static webcancel_t cancel = {0, -1, 0};     /* documents annexes ; une demande a MusicBrainz n'est pas coupee : la connexion, longue a obtenir, sert a la suivante */
static webkeep_t keep;                   /* fil de travail seulement */

static int64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int wifi_down(void)
{
    char b[16] = "";
    FILE *f = fopen("/sys/class/net/wlan0/operstate", "r");
    if (!f) return 0;
    if (!fgets(b, sizeof b, f)) b[0] = 0;
    fclose(f);
    return !strncmp(b, "down", 4);
}
static int id_ok(const char *s) { return strlen(s) == 36 && strspn(s, "0123456789abcdef-") == 36; }

/* ------------------------------------------------------------------ textes */
/* le service ecrit les tirets et apostrophes typographiques ; en signes simples ils s'affichent et se comparent mieux */
static void plain(char *s)
{
    char *w = s;
    for (const char *r = s; *r;) {
        if (!strncmp(r, "\xe2\x80\x99", 3) || !strncmp(r, "\xe2\x80\x98", 3)) { *w++ = '\''; r += 3; }
        else if (!strncmp(r, "\xe2\x80\x90", 3) || !strncmp(r, "\xe2\x80\x91", 3)) { *w++ = '-'; r += 3; }
        else *w++ = *r++;
    }
    *w = 0;
}
static void text(const char *o, const char *key, char *out, size_t n) { js_str(o, key, out, n); plain(out); }
static void add(char *out, size_t n, const char *sep, const char *s)
{
    size_t l = strlen(out);
    if (*s && l + strlen(sep) + strlen(s) < n) snprintf(out + l, n - l, "%s%s", l ? sep : "", s);
}
/* « Artiste feat. Autre » : l'artiste principal */
static void main_artist(char *s)
{
    static const char *const CUT[] = {" feat. ", " feat ", " ft. ", " featuring ", ";", " / "};
    for (unsigned k = 0; k < sizeof CUT / sizeof *CUT; k++) {
        char *p = strcasestr(s, CUT[k]);
        if (p && p > s) *p = 0;
    }
    size_t l = strlen(s);
    while (l && s[l - 1] == ' ') s[--l] = 0;
}
/* champ:"texte" encode pour une adresse ; les guillemets et barres du texte sont proteges (syntaxe Lucene) */
static void term(char *u, size_t n, const char *field, const char *s)
{
    size_t l = strlen(u);
    l += (size_t)snprintf(u + l, n - l, "%s%s%%22", field, *field ? ":" : "");
    for (; *s && l + 12 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') l += (size_t)snprintf(u + l, n - l, "%%5C");
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) u[l++] = (char)c, u[l] = 0;
        else l += (size_t)snprintf(u + l, n - l, "%%%02X", c);
    }
    snprintf(u + l, n - l, "%%22");
}

/* ------------------------------------------------------------------ pages gardees */
static mbrow_t *row(mbpage_t *p, int type)
{
    if (p->n >= MB_ROWS_MAX) return NULL;
    mbrow_t *r = &p->row[p->n++];
    memset(r, 0, sizeof *r);
    r->type = type;
    r->ord = p->n;
    return r;
}
static unsigned g_rev = 1;               /* une fiche a ete gardee (sous mx) */
static void f_name(int kind, const char *key, char *out, size_t n)
{
    char k[MB_KEY];
    uint64_t h = 14695981039346656037ull ^ (unsigned)kind;
    snprintf(k, sizeof k, "%s", key);
    if (kind == MB_FIND) { plain(k); main_artist(k); }
    for (const char *p = k; *p; p++) h = (h ^ (unsigned char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p)) * 1099511628211ull;
    snprintf(out, n, F_DIR "/%08x%08x", (unsigned)(h >> 32), (unsigned)h);
}
#ifdef MB_TEST
void mb_test_name(int kind, const char *key, char *out, size_t n) { f_name(kind, key, out, n); }
#endif
static void put(FILE *f, const char *s, int end)         /* un champ : ni tabulation ni saut de ligne */
{
    for (; *s; s++) fputc((unsigned char)*s < 32 ? ' ' : *s, f);
    fputc(end, f);
}
#define F_HEAD "TCF1"
static void f_write(const mbpage_t *p)
{
    char file[200];
    struct statvfs v;
    mkdir(MB_DIR, 0700);
    mkdir(F_DIR, 0700);
    if (statvfs(F_DIR, &v) || (unsigned long long)v.f_bavail * v.f_frsize < SPARE) { L("musicbrainz : /data plein, page non gardee"); return; }
    f_name(p->kind, p->key, file, sizeof file);
    FILE *f = fopen(F_DIR "/part", "wb");
    if (!f) return;
    fprintf(f, F_HEAD "\t%d\t%d\t%d\n", p->kind, p->isartist, p->others);
    fputs("A\t", f); put(f, p->artist, '\n');
    for (int k = 0; k < 4 && p->genre[k][0]; k++) { fputs("G\t", f); put(f, p->genre[k], '\n'); }
    if (p->desc[0]) { fputs("D\t", f); put(f, p->desc, '\n'); }
    for (int k = 0; k < p->nlink; k++) { fprintf(f, "L\t%d\t", p->link[k].icon); put(f, p->link[k].url, '\n'); }
    if (p->rg[0]) { fputs("R\t", f); put(f, p->rg, '\t'); put(f, p->date, '\t'); put(f, p->label, '\n'); }
    for (int i = 0; i < p->n; i++) {
        const mbrow_t *r = &p->row[i];
        fprintf(f, "%d\t%u\t", r->type, r->ms);
        put(f, r->a, '\t'); put(f, r->b, '\t'); put(f, r->id, '\n');
    }
    fputs("E\n", f);                                     /* fin : un fichier coupe n'est pas repris */
    int ok = !ferror(f);
    ok = fclose(f) == 0 && ok;
    if (!ok || rename(F_DIR "/part", file)) { unlink(F_DIR "/part"); return; }
    if (p->kind != MB_FIND) return;
    pthread_mutex_lock(&mx);
    g_rev++;
    pthread_mutex_unlock(&mx);
}
/* champ suivant d'une ligne coupee aux tabulations ; jamais NULL */
static char *field(char **s) { char *t = strsep(s, "\t"); return t ? t : (char *)""; }
static void cover_of(mbrow_t *r) { snprintf(r->url, sizeof r->url, "https://coverartarchive.org/release-group/%s/front-250", r->id); }
/* lit une page gardee dans p (kind et key deja la) ; head : sans les lignes. Renvoie 1 si elle existe et est entiere */
static int f_read(mbpage_t *p, int head)
{
    char file[200], l[1200];
    int ok = 0, first = 1;
    f_name(p->kind, p->key, file, sizeof file);
    FILE *f = fopen(file, "rb");
    if (!f) return 0;
    mbrow_t *v = head ? NULL : malloc(sizeof *v * MB_ROWS_MAX);
    p->n = p->nlink = 0;
    p->row = v;
    while ((head || v) && !ok && fgets(l, sizeof l, f)) {
        char *s = l, *t;
        l[strcspn(l, "\n")] = 0;
        t = field(&s);
        if (first) {
            if (strcmp(t, F_HEAD) || atoi(field(&s)) != p->kind) break;
            p->isartist = atoi(field(&s)) != 0;
            p->others = atoi(field(&s)) != 0;
            first = 0;
        } else if (*t == 'A') snprintf(p->artist, sizeof p->artist, "%s", field(&s));
        else if (*t == 'G') { int k = 0; while (k < 4 && p->genre[k][0]) k++; if (k < 4) snprintf(p->genre[k], sizeof p->genre[k], "%s", field(&s)); }
        else if (*t == 'E' || (head && *t != 'D')) ok = 1;
        else if (*t == 'D') snprintf(p->desc, sizeof p->desc, "%s", field(&s));
        else if (*t == 'L') {
            int ic = atoi(field(&s));
            if (p->nlink >= MB_LINKS || ic < 0 || ic >= BI_CARD) continue;
            p->link[p->nlink].icon = ic;
            snprintf(p->link[p->nlink++].url, sizeof p->link[0].url, "%s", field(&s));
        } else if (*t == 'R') {
            snprintf(p->rg, sizeof p->rg, "%s", field(&s));
            snprintf(p->date, sizeof p->date, "%s", field(&s));
            snprintf(p->label, sizeof p->label, "%s", field(&s));
            if (!id_ok(p->rg)) p->rg[0] = 0;
        } else if (*t >= '0' && *t <= '9') {
            mbrow_t *r = atoi(t) <= MR_NAME ? row(p, atoi(t)) : NULL;
            if (!r) continue;
            r->ms = (uint32_t)strtoul(field(&s), NULL, 10);
            snprintf(r->a, sizeof r->a, "%s", field(&s));
            snprintf(r->b, sizeof r->b, "%s", field(&s));
            snprintf(r->id, sizeof r->id, "%s", field(&s));
            if (!id_ok(r->id)) { r->id[0] = 0; if (r->type == MR_ALBUM || r->type == MR_ARTIST) { p->n--; continue; } }
            if (r->type == MR_ALBUM) cover_of(r);
        }
    }
    fclose(f);
    if (!ok || !p->n) { free(v); p->row = NULL; p->n = 0; }
    else if ((v = realloc(p->row, sizeof *v * (size_t)p->n))) p->row = v;
    return ok;
}
int mb_stored(const char *artist)
{
    char file[200];
    f_name(MB_FIND, artist, file, sizeof file);
    return !access(file, R_OK);
}
int mb_genres_of(const char *artist, char g[4][32])
{
    mbpage_t p;
    int k = 0;
    memset(&p, 0, sizeof p);
    p.kind = MB_FIND;
    snprintf(p.key, sizeof p.key, "%s", artist);
    if (!f_read(&p, 1) || !p.isartist) return 0;
    for (; k < 4 && p.genre[k][0]; k++) memcpy(g[k], p.genre[k], sizeof p.genre[k]);
    return k;
}
unsigned mb_rev(void)
{
    pthread_mutex_lock(&mx);
    unsigned r = g_rev;
    pthread_mutex_unlock(&mx);
    return r;
}
/* reponses brutes des versions 3.10 et d'avant, remplacees par les pages gardees */
static void old_docs(void)
{
    DIR *d = opendir(MB_DIR);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        char p[400];
        size_t l = strlen(e->d_name);
        if (l != 21 || strcmp(e->d_name + 16, ".json")) continue;
        snprintf(p, sizeof p, MB_DIR "/%s", e->d_name);
        unlink(p);
    }
    if (d) closedir(d);
}

static int choice_get(const char *name, char *id, size_t n)
{
    FILE *f = fopen(CHOICES, "r");
    char l[200];
    int ok = 0;
    while (f && fgets(l, sizeof l, f)) {                 /* la derniere ligne d'un nom l'emporte */
        l[strcspn(l, "\n")] = 0;
        char *t = strchr(l, '\t');
        if (!t) continue;
        *t++ = 0;
        if (id_ok(l) && !fold_cmp(t, name)) { snprintf(id, n, "%s", l); ok = 1; }
    }
    if (f) fclose(f);
    return ok;
}
void mb_choose(const char *name, const char *mbid)
{
    char had[40] = "", nm[MB_KEY];
    snprintf(nm, sizeof nm, "%s", name);
    main_artist(nm);
    if (!id_ok(mbid) || strpbrk(nm, "\t\n")) return;
    pthread_mutex_lock(&mx);
    if (!choice_get(nm, had, sizeof had) || strcmp(had, mbid)) {
        mkdir(MB_DIR, 0700);
        FILE *f = fopen(CHOICES, "a");
        if (f) { fprintf(f, "%s\t%s\n", mbid, nm); fclose(f); }
    }
    pthread_mutex_unlock(&mx);
}

/* ------------------------------------------------------------------ demandes */
/* attente que coupe une nouvelle demande : 1 si elle est arrivee */
static int pause_ms(int64_t ms, unsigned g)
{
    pthread_mutex_lock(&mx);
    if (ms > 0) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += ms / 1000;
        ts.tv_nsec += (ms % 1000) * 1000000;
        if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
        while (g == gen && pthread_cond_timedwait(&cv, &mx, &ts) == 0) {}
    }
    int r = g != gen;
    pthread_mutex_unlock(&mx);
    return r;
}
static struct { int why; int64_t at; } rt;                      /* nouvel essai attendu (sous mx) */
static void rt_set(int why, int64_t at) { pthread_mutex_lock(&mx); rt.why = why; rt.at = at; pthread_mutex_unlock(&mx); }
/* reponse a une adresse (malloc) ; NULL et *st : MS_OFFLINE, MS_ERR */
static char *get1(const char *url, unsigned g, int *st)
{
    static int64_t last;
    int why = 0;
    *st = MS_ERR;
    for (int t = 0; t < TRIES; t++) {
        if (wifi_down()) { *st = MS_OFFLINE; break; }
        int64_t gap = t && GAP_MS ? 1000 << (t < 3 ? t : 3) : GAP_MS, wait = last ? last + gap - now_ms() : 0;
        if (why) rt_set(why, now_ms() + wait);
        if (pause_ms(wait, g)) break;
        last = now_ms();
        size_t len = 0;
        char *doc = (char *)web_get_keep(&keep, url, DOC_MAX, &len);
        int code = web_last_status();
        last = now_ms();
        if (doc && *doc == '{' && js_skip(doc)) return doc;
        free(doc);
        if (code == 400 || code == 404) break;
        L("musicbrainz : essai %d manque (%d)", t + 1, code);
        why = code == 503 || code == 429 ? MW_BUSY : MW_MUTE;
    }
    return NULL;
}
static char *get(const char *url, unsigned g, int *st)
{
    char *d = get1(url, g, st);
    rt_set(0, 0);
    return d;
}

/* ------------------------------------------------------------------ construction des pages */
/* liens gardes, par ordre d'interet ; h : l'adresse doit contenir ce nom */
static void links(mbpage_t *p, const char *rel)
{
    static const struct { const char *type, *h; int icon; } T[] = {
        {"official homepage", "", BI_SITE}, {"bandcamp", "", BI_BANDCAMP}, {"soundcloud", "", BI_SOUNDCLOUD}, {"youtube", "", BI_YOUTUBE},
        {"social network", "instagram.com", BI_INSTAGRAM}, {"free streaming", "spotify.com", BI_SPOTIFY}, {"social network", "facebook.com", BI_FACEBOOK},
        {"wikipedia", "", BI_WIKIPEDIA}, {"discogs", "", BI_DISCOGS}, {"last.fm", "", BI_LASTFM}, {"social network", "tiktok.com", BI_TIKTOK},
        {"social network", "twitter.com", BI_X}, {"social network", "x.com", BI_X}};
    for (unsigned k = 0; k < sizeof T / sizeof *T; k++)
        for (const char *o = rel ? js_first(rel) : NULL; o && p->nlink < MB_LINKS; o = js_next(o)) {
            char ty[40], url[200] = "";
            const char *u = js_find(o, "url");
            if (!js_str(o, "type", ty, sizeof ty) || strcmp(ty, T[k].type) || js_int(o, "ended", 0) || !u) continue;
            js_str(u, "resource", url, sizeof url);
            if (strncmp(url, "http", 4) || strlen(url) >= sizeof p->link[0].url || !strstr(url, T[k].h)) continue;
            p->link[p->nlink].icon = T[k].icon;
            snprintf(p->link[p->nlink++].url, sizeof p->link[0].url, "%s", url);
            break;
        }
}
/* « (prononce ... [daeft]) » : la police n'a pas l'alphabet phonetique, et c'est hors sujet ici */
static void no_phonetics(char *s)
{
    for (char *o = strchr(s, '('); o; o = strchr(o, '(')) {
        int d = 0;
        char *e = o;
        do { d += *e == '('; d -= *e == ')'; } while (*e++ && d);
        if (d) return;
        char keep = *e;
        *e = 0;
        int ph = strchr(o, '[') || strchr(o, '/') || strstr(o, "\xc9") || strstr(o, "\xca");
        *e = keep;
        if (!ph) { o = e; continue; }
        while (o > s && o[-1] == ' ') o--;
        memmove(o, e, strlen(e) + 1);
    }
}
/* document annexe (Wikidata, Wikipedia) : un seul essai, la fiche s'en passe */
static char *extra(const char *url, unsigned g)
{
    size_t len = 0;
    if (wifi_down()) return NULL;
    pthread_mutex_lock(&mx);
    int stop = g != gen;
    pthread_mutex_unlock(&mx);
    char *doc = stop ? NULL : (char *)web_get(url, 64 * 1024, &len, &cancel);
    if (doc && *doc == '{' && js_skip(doc)) return doc;
    free(doc);
    return NULL;
}
static void wiki(mbpage_t *p, const char *rel, unsigned g)
{
    static const char *const CODE[LANG_N] = {[LANG_EN] = "en", [LANG_FR] = "fr", [LANG_DE] = "de", [LANG_ES] = "es", [LANG_IT] = "it", [LANG_NL] = "nl", [LANG_ZH] = "zh", [LANG_JA] = "ja"};
    char q[24] = "", url[700], ti[128] = "", key[12];
    const char *lg = CODE[i18n_lang()];
    for (const char *o = rel ? js_first(rel) : NULL; o && !q[0]; o = js_next(o)) {
        char ty[40], u[120] = "";
        const char *r = js_find(o, "url"), *w;
        if (!js_str(o, "type", ty, sizeof ty) || strcmp(ty, "wikidata") || !r) continue;
        js_str(r, "resource", u, sizeof u);
        if ((w = strstr(u, "/wiki/Q")) && strspn(w + 7, "0123456789") == strlen(w + 7)) snprintf(q, sizeof q, "%s", w + 6);
    }
    if (!q[0]) return;
    snprintf(url, sizeof url, "https://www.wikidata.org/w/api.php?action=wbgetentities&ids=%s&props=sitelinks&sitefilter=%swiki%%7Cenwiki&format=json", q, lg);
    char *doc = extra(url, g);
    const char *o = doc ? js_find(doc, "entities") : NULL;
    o = o ? js_find(o, q) : NULL;
    const char *sl = o ? js_find(o, "sitelinks") : NULL;
    for (int k = 0; sl && k < 2 && !ti[0]; k++) {
        if (k) lg = "en";
        snprintf(key, sizeof key, "%swiki", lg);
        if ((o = js_find(sl, key))) js_str(o, "title", ti, sizeof ti);
    }
    free(doc);
    if (!ti[0]) return;
    snprintf(url, sizeof url, "https://%s.wikipedia.org/w/api.php?action=query&prop=extracts&exintro=1&explaintext=1&exsentences=3&redirects=1&format=json&formatversion=2&titles=", lg);
    size_t l = strlen(url);
    for (const char *c = ti; *c && l + 4 < sizeof url; c++) l += (size_t)snprintf(url + l, sizeof url - l, "%%%02X", (unsigned char)*c);
    if (!(doc = extra(url, g))) return;
    o = js_find(doc, "query");
    o = o ? js_find(o, "pages") : NULL;
    o = o && *o == '[' ? js_first(o) : NULL;
    if (o) {
        char d[sizeof p->desc] = "";
        text(o, "extract", d, sizeof d);
        no_phonetics(d);
        if (strlen(d) > 20) memcpy(p->desc, d, sizeof d);
    }
    free(doc);
    for (int i = 0; i < p->nlink; i++) if (p->link[i].icon == BI_WIKIPEDIA) return;
    if (3 * strlen(ti) + 40 > sizeof p->link[0].url) return;
    int at = p->nlink;                                   /* article trouve : son lien, a la place des moins utiles */
    while (at > 0 && p->link[at - 1].icon > BI_WIKIPEDIA) at--;
    if (at >= MB_LINKS) return;
    if (p->nlink < MB_LINKS) p->nlink++;
    memmove(&p->link[at + 1], &p->link[at], sizeof p->link[0] * (size_t)(p->nlink - 1 - at));
    p->link[at].icon = BI_WIKIPEDIA;
    l = (size_t)snprintf(p->link[at].url, sizeof p->link[at].url, "https://%s.wikipedia.org/wiki/", lg);
    for (const char *c = ti; *c && l + 4 < sizeof p->link[at].url; c++) {
        unsigned char ch = (unsigned char)*c;
        if (ch == ' ') ch = '_';
        if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '_' || ch == '-' || ch == '.') p->link[at].url[l++] = (char)ch, p->link[at].url[l] = 0;
        else l += (size_t)snprintf(p->link[at].url + l, sizeof p->link[at].url - l, "%%%02X", ch);
    }
}
static void genres(mbpage_t *p, const char *arr)              /* les quatre plus votes */
{
    long under = 1L << 30;
    int k = 0;
    while (k < 4) {
        long best = -1;
        for (const char *o = arr ? js_first(arr) : NULL; o; o = js_next(o)) {
            long c = js_int(o, "count", 0);
            if (c < under && c > best) best = c;
        }
        if (best < 0) return;
        for (const char *o = js_first(arr); o && k < 4; o = js_next(o)) {
            if (js_int(o, "count", 0) != best) continue;
            text(o, "name", p->genre[k], sizeof p->genre[k]);
            if (p->genre[k][0]) k++;
        }
        under = best;
    }
}
typedef struct { char title[128], date[12], id[40], type[40]; int cat; } group_t;
static int by_group(const void *a, const void *b)
{
    const group_t *x = a, *y = b;
    if (x->cat != y->cat) return x->cat - y->cat;
    int d = strcmp(y->date, x->date);                    /* recents d'abord ; sans date a la fin */
    return d ? d : strcmp(x->title, y->title);
}
static void group_type(const char *o, group_t *g)
{
    static const struct { const char *k, *n; } S[] = {{"Live", N_("En concert")}, {"Compilation", N_("Compilation")}, {"Soundtrack", N_("Bande originale")}, {"Remix", "Remix"},
                                                      {"DJ-mix", "DJ mix"}, {"Mixtape/Street", "Mixtape"}, {"Demo", N_("Démo")}};
    char t[24] = "", s[32];
    js_str(o, "primary-type", t, sizeof t);
    const char *sec = js_find(o, "secondary-types");
    g->cat = !strcmp(t, "EP") ? 1 : 0;
    snprintf(g->type, sizeof g->type, "%s", !strcmp(t, "Album") ? tr("Album") : t);
    sec = sec ? js_first(sec) : NULL;
    if (!sec || *sec != '"') return;
    size_t l = strcspn(sec + 1, "\"");
    snprintf(s, sizeof s, "%.*s", (int)l, sec + 1);
    g->cat = 2;
    snprintf(g->type, sizeof g->type, "%s", s);
    for (unsigned k = 0; k < sizeof S / sizeof *S; k++) if (!strcmp(S[k].k, s)) snprintf(g->type, sizeof g->type, "%s", tr(S[k].n));
}
static int build_artist(mbpage_t *p, const char *id, unsigned g, int *st)
{
    char url[300];
    snprintf(url, sizeof url, API "artist/%s?inc=url-rels+genres&fmt=json", id);
    char *doc = get(url, g, st);
    if (!doc) return -1;
    const char *o;
    text(doc, "name", p->artist, sizeof p->artist);
    text(doc, "disambiguation", p->desc, sizeof p->desc);
    genres(p, js_find(doc, "genres"));
    links(p, js_find(doc, "relations"));
    wiki(p, js_find(doc, "relations"), g);               /* pendant l'attente imposee entre deux demandes a MusicBrainz */
    free(doc);

    group_t *v = malloc(sizeof *v * GROUPS_MAX);
    int n = 0;
    if (!v) { *st = MS_ERR; return -1; }
    for (int off = 0; off < GROUPS_MAX; off += 100) {
        snprintf(url, sizeof url, API "release-group?artist=%s&type=album%%7Cep&release-group-status=website-default&limit=100&offset=%d&fmt=json", id, off);
        doc = get(url, g, st);
        if (!doc) {
            if (!off) { free(v); return -1; }
            break;                                       /* la suite manque : les premiers suffisent */
        }
        const char *a = js_find(doc, "release-groups");
        long total = js_int(doc, "release-group-count", 0);
        for (o = a ? js_first(a) : NULL; o && n < GROUPS_MAX; o = js_next(o)) {
            group_t *x = &v[n];
            memset(x, 0, sizeof *x);
            text(o, "title", x->title, sizeof x->title);
            js_str(o, "first-release-date", x->date, sizeof x->date);
            js_str(o, "id", x->id, sizeof x->id);
            group_type(o, x);
            if (id_ok(x->id) && x->title[0]) n++;
        }
        free(doc);
        if (off + 100 >= total) break;
    }
    qsort(v, (size_t)n, sizeof *v, by_group);
    for (int i = 0; i < n; i++) {
        mbrow_t *r = row(p, MR_ALBUM);
        if (!r) break;
        snprintf(r->a, sizeof r->a, "%s", v[i].title);
        snprintf(r->b, sizeof r->b, "%.4s%s%s", v[i].date, v[i].date[0] ? " · " : "", v[i].type);
        snprintf(r->id, sizeof r->id, "%s", v[i].id);
        cover_of(r);
    }
    free(v);
    p->isartist = 1;
    return 0;
}
/* l'artiste d'un album connu : son identifiant si toutes les reponses exactes s'accordent */
static int by_album(const char *name, const char *album, char *id, size_t n, unsigned g)
{
    char url[1100];
    int st, ok = 0;
    snprintf(url, sizeof url, API "release-group?fmt=json&limit=10&query=");
    term(url, sizeof url, "releasegroup", album);
    strncat(url, "%20AND%20", sizeof url - strlen(url) - 1);
    term(url, sizeof url, "artist", name);
    char *doc = get(url, g, &st);
    const char *a = doc ? js_find(doc, "release-groups") : NULL;
    for (const char *o = a ? js_first(a) : NULL; o; o = js_next(o)) {
        char t[128], w[96], i[40];
        const char *c = js_find(o, "artist-credit");
        c = c ? js_first(c) : NULL;
        c = c ? js_find(c, "artist") : NULL;
        text(o, "title", t, sizeof t);
        if (!c || fold_cmp(t, album)) continue;
        text(c, "name", w, sizeof w);
        js_str(c, "id", i, sizeof i);
        if (fold_cmp(w, name) || !id_ok(i)) continue;
        if (ok && strcmp(i, id)) { ok = 0; break; }
        snprintf(id, n, "%s", i);
        ok = 1;
    }
    free(doc);
    return ok;
}
/* 2 : meme nom ; 1 : autre nom connu, ou nom de classement (« Kondo, Koji ») ; 0 : quelqu'un d'autre */
static int same_artist(const char *o, const char *name)
{
    char w[96], *q = w;
    text(o, "name", w, sizeof w);
    if (!fold_cmp(w, name)) return 2;
    text(o, "sort-name", w, sizeof w);
    for (const char *r = w; *r; r++) if (*r != ',') *q++ = *r;
    *q = 0;
    if (!fold_cmp(w, name)) return 1;
    const char *a = js_find(o, "aliases");
    for (a = a && *a == '[' ? js_first(a) : NULL; a; a = js_next(a)) {
        text(a, "name", w, sizeof w);
        if (!fold_cmp(w, name)) return 1;
    }
    return 0;
}
/* « A, B & C » inconnu comme groupe : une ligne par nom, cherche quand on la touche */
static int split_names(mbpage_t *p, const char *name)
{
    static const char *const SEP[] = {", ", " & ", " vs. ", " vs "};
    int n = 0;
    for (const char *s = name; *s;) {
        const char *e = s + strlen(s), *next = e;
        for (unsigned k = 0; k < sizeof SEP / sizeof *SEP; k++) {
            const char *f = strcasestr(s, SEP[k]);
            if (f && f < e) { e = f; next = f + strlen(SEP[k]); }
        }
        if (e == name + strlen(name) && s == name) return 0;     /* un seul nom */
        mbrow_t *r = e > s ? row(p, MR_NAME) : NULL;
        if (r) { snprintf(r->a, sizeof r->a, "%.*s", (int)(e - s), s); n++; }
        s = next;
    }
    return n;
}
static int build_find(mbpage_t *p, const job_t *j, unsigned g, int *st)
{
    char name[MB_KEY], album[96], url[700], id[40] = "", w[96], one[40] = "";
    snprintf(name, sizeof name, "%s", j->key);
    snprintf(album, sizeof album, "%s", j->album);
    plain(name); plain(album);
    main_artist(name);
    if (j->kind == MB_FIND) {
        pthread_mutex_lock(&mx);
        int c = choice_get(name, id, sizeof id);
        pthread_mutex_unlock(&mx);
        if (c) { p->others = 1; return build_artist(p, id, g, st); }
    }
    const char *a = NULL;
    char *doc = NULL;
    int exact = 0;
    for (int q = 0; q < 2 && !exact; q++) {              /* le nom tel quel, puis les autres noms et l'ordre inverse */
        free(doc);
        snprintf(url, sizeof url, API "artist?fmt=json&limit=15&query=");
        term(url, sizeof url, q ? "" : "artist", name);
        if (q && strchr(name, ' ')) strncat(url, "~3", sizeof url - strlen(url) - 1);
        doc = get(url, g, st);
        if (!doc) return -1;
        a = js_find(doc, "artists");
        for (int want = 2; want > 0 && !exact; want--)
            for (const char *o = a ? js_first(a) : NULL; o; o = js_next(o)) {
                js_str(o, "id", id, sizeof id);
                if (same_artist(o, name) == want && id_ok(id) && !exact++) snprintf(one, sizeof one, "%s", id);
            }
    }
    if (j->kind == MB_FIND && (exact == 1 || (exact > 1 && album[0] && by_album(name, album, one, sizeof one, g)))) {
        int near = 0;                                    /* ceux que montrerait « Autres artistes » */
        for (const char *o = a ? js_first(a) : NULL; o; o = js_next(o)) near += same_artist(o, name) || js_int(o, "score", 0) >= 60;
        p->others = near > 1;
        free(doc);
        return build_artist(p, one, g, st);
    }
    if (!exact && split_names(p, name)) { free(doc); return 0; }
    for (int pass = 0; pass < 2; pass++)                 /* noms identiques d'abord */
        for (const char *o = a ? js_first(a) : NULL; o; o = js_next(o)) {
            char d[80], c[8], y[12] = "";
            text(o, "name", w, sizeof w);
            js_str(o, "id", id, sizeof id);
            if (!id_ok(id) || (same_artist(o, name) > 0) != !pass || (pass && js_int(o, "score", 0) < 60)) continue;
            mbrow_t *r = row(p, MR_ARTIST);
            if (!r) break;
            const char *ls = js_find(o, "life-span");
            if (ls && *ls == '{') js_str(ls, "begin", y, sizeof y);
            y[4] = 0;
            js_str(o, "country", c, sizeof c);
            text(o, "disambiguation", d, sizeof d);
            snprintf(r->a, sizeof r->a, "%s", w);
            add(r->b, sizeof r->b, " · ", c);
            add(r->b, sizeof r->b, " · ", y);
            add(r->b, sizeof r->b, " · ", d);
            snprintf(r->id, sizeof r->id, "%s", id);
        }
    free(doc);
    return 0;
}
/* parution representative d'un album : officielle, la plus ancienne, plutot numerique ou CD (numeros de piste simples) */
static void pick_release(const char *arr, char *id, size_t n)
{
    char best[24] = "";
    for (const char *o = arr ? js_first(arr) : NULL; o; o = js_next(o)) {
        char s[16], d[12], f[24] = "", k[24], i[40];
        const char *m = js_find(o, "media");
        js_str(o, "status", s, sizeof s);
        js_str(o, "date", d, sizeof d);
        js_str(o, "id", i, sizeof i);
        m = m ? js_first(m) : NULL;
        if (m) js_str(m, "format", f, sizeof f);
        if (!id_ok(i)) continue;
        /* une date incomplete passe apres les dates completes de la meme annee */
        snprintf(k, sizeof k, "%d%s%s%d", strcmp(s, "Official") != 0, d[0] ? d : "9999", strlen(d) < 5 ? "-99-99" : strlen(d) < 8 ? "-99" : "",
                 !strcmp(f, "Digital Media") || !strcmp(f, "CD") ? 0 : 1);
        if (!best[0] || strcmp(k, best) < 0) { snprintf(best, sizeof best, "%s", k); snprintf(id, n, "%s", i); }
    }
}
static int build_album(mbpage_t *p, const char *rg, unsigned g, int *st)
{
    char url[300], id[40] = "", w[64];
    snprintf(p->rg, sizeof p->rg, "%s", rg);
    snprintf(url, sizeof url, API "release?release-group=%s&inc=media&limit=100&fmt=json", rg);
    char *doc = get(url, g, st);
    if (!doc) return -1;
    pick_release(js_find(doc, "releases"), id, sizeof id);
    free(doc);
    if (!id[0]) return 0;
    snprintf(url, sizeof url, API "release/%s?inc=recordings+labels+artist-credits&fmt=json", id);
    if (!(doc = get(url, g, st))) return -1;
    const char *o = js_find(doc, "artist-credit");
    for (o = o ? js_first(o) : NULL; o; o = js_next(o)) {
        text(o, "name", w, sizeof w);
        add(p->artist, sizeof p->artist, "", w);
        js_str(o, "joinphrase", w, sizeof w);
        add(p->artist, sizeof p->artist, "", w);
    }
    o = js_find(doc, "label-info");
    for (o = o ? js_first(o) : NULL; o; o = js_next(o)) {
        const char *l = js_find(o, "label");
        if (!l || *l != '{') continue;
        text(l, "name", w, sizeof w);
        if (w[0] != '[' && !strstr(p->label, w)) add(p->label, sizeof p->label, ", ", w);
    }
    js_str(doc, "date", p->date, sizeof p->date);
    const char *med = js_find(doc, "media");
    int multi = med && js_first(med) && js_next(js_first(med)), disc = 0;
    for (o = med ? js_first(med) : NULL; o; o = js_next(o)) {
        const char *t = js_find(o, "tracks");
        int k = 0;
        disc++;
        for (t = t ? js_first(t) : NULL; t; t = js_next(t)) {
            char ti[110];
            mbrow_t *r = row(p, MR_TRACK);
            if (!r) break;
            text(t, "title", ti, sizeof ti);
            k++;
            if (multi) snprintf(r->a, sizeof r->a, "%d-%02d  %s", disc, k, ti);
            else snprintf(r->a, sizeof r->a, "%02d  %s", k, ti);
            long ms = js_int(t, "length", 0);
            r->ms = ms > 0 ? (uint32_t)ms : 0;
        }
    }
    free(doc);
    return 0;
}

/* album designe par ses noms (ceux d'un fichier) : meme titre, meme artiste ; l'album passe avant le single du meme nom */
static int find_group(const char *artist, const char *album, char *id, size_t n, unsigned g, int *st)
{
    char url[1100];
    int best = 99;
    snprintf(url, sizeof url, API "release-group?fmt=json&limit=15&query=");
    term(url, sizeof url, "releasegroup", album);
    strncat(url, "%20AND%20", sizeof url - strlen(url) - 1);
    term(url, sizeof url, "artist", artist);
    char *doc = get(url, g, st);
    if (!doc) return -1;
    const char *a = js_find(doc, "release-groups");
    for (const char *o = a ? js_first(a) : NULL; o; o = js_next(o)) {
        char t[128], w[96], i[40], ty[24];
        int ok = 0;
        text(o, "title", t, sizeof t);
        js_str(o, "id", i, sizeof i);
        if (fold_cmp(t, album) || !id_ok(i)) continue;
        const char *c = js_find(o, "artist-credit");
        for (c = c ? js_first(c) : NULL; c && !ok; c = js_next(c)) {
            const char *x = js_find(c, "artist");
            text(c, "name", w, sizeof w);
            ok = !fold_cmp(w, artist) || (x && *x == '{' && same_artist(x, artist));
        }
        if (!ok) continue;
        js_str(o, "primary-type", ty, sizeof ty);
        const char *sec = js_find(o, "secondary-types");
        int r = (!strcmp(ty, "Album") ? 0 : !strcmp(ty, "EP") ? 1 : 2) + (sec && js_first(sec) ? 3 : 0);
        if (r < best) { best = r; snprintf(id, n, "%s", i); }
    }
    free(doc);
    return best < 99;
}
static int build_of(mbpage_t *p, const char *key, unsigned g, int *st)
{
    char artist[MB_KEY], album[MB_KEY], id[40] = "";
    snprintf(artist, sizeof artist, "%s", key);
    char *t = strchr(artist, '\t');
    if (!t) return 0;
    *t = 0;
    snprintf(album, sizeof album, "%s", t + 1);
    plain(artist); plain(album);
    main_artist(artist);
    int r = find_group(artist, album, id, sizeof id, g, st);
    if (!r) {                                            /* « Discovery (Deluxe) » : a defaut, l'album lui-meme */
        char *c = strstr(album, " ("), *d = strstr(album, " [");
        if (!c || (d && d < c)) c = d;
        if (!c || c == album) return 0;
        *c = 0;
        r = find_group(artist, album, id, sizeof id, g, st);
    }
    return r < 0 ? -1 : r ? build_album(p, id, g, st) : 0;
}

/* artistes qui portent ce tag, les plus votes d'abord (le score du service favorise la notoriete, pas le style) */
#define TAG_ROWS 40
static int build_tag(mbpage_t *p, const char *tag, unsigned g, int *st)
{
    char url[600];
    snprintf(url, sizeof url, API "artist?fmt=json&limit=100&query=");
    term(url, sizeof url, "tag", tag);
    char *doc = get(url, g, st);
    if (!doc) return -1;
    const char *a = js_find(doc, "artists");
    long under = 1L << 30;
    while (p->n < TAG_ROWS) {
        long best = 0;
        for (int pass = 0; pass < 2; pass++) {           /* le plus grand nombre de votes restant, puis ceux qui l'ont */
            for (const char *o = a ? js_first(a) : NULL; o && p->n < TAG_ROWS; o = js_next(o)) {
                long c = 0;
                char w[96], id[40];
                const char *t = js_find(o, "tags");
                for (t = t && *t == '[' ? js_first(t) : NULL; t; t = js_next(t)) {
                    text(t, "name", w, sizeof w);
                    if (!strcasecmp(w, tag)) c = js_int(t, "count", 0);
                }
                if (!pass) { if (c < under && c > best) best = c; continue; }
                js_str(o, "id", id, sizeof id);
                if (c != best || !id_ok(id)) continue;
                mbrow_t *r = row(p, MR_ARTIST);
                if (!r) break;
                char d[80], y[12] = "", cc[8];
                const char *ls = js_find(o, "life-span");
                if (ls && *ls == '{') js_str(ls, "begin", y, sizeof y);
                y[4] = 0;
                text(o, "name", r->a, sizeof r->a);
                js_str(o, "country", cc, sizeof cc);
                text(o, "disambiguation", d, sizeof d);
                add(r->b, sizeof r->b, " · ", cc);
                add(r->b, sizeof r->b, " · ", y);
                add(r->b, sizeof r->b, " · ", d);
                snprintf(r->id, sizeof r->id, "%s", id);
            }
            if (!pass && best <= 0) { free(doc); return 0; }
        }
        under = best;
    }
    free(doc);
    return 0;
}

/* ------------------------------------------------------------------ fil de travail */
/* recuperation a la suite (sous mx) */
typedef struct { const char *s; int tries; } name_t;
#define SCAN_GIVEUP 8
#define SCAN_TRIES 3                     /* une fiche manquee (service charge) repasse a la fin */
static struct { char *names; name_t *q; int on, n, i, nq, got, miss, row, ended; } sc;      /* row : echecs de suite */
/* construit la page demandee ; 0 : complete et gardee */
static int build(mbpage_t *p, const job_t *j, unsigned g)
{
    memset(p, 0, sizeof *p);
    p->kind = j->kind;
    memcpy(p->key, j->key, sizeof p->key);
    p->row = malloc(sizeof(mbrow_t) * MB_ROWS_MAX);
    int st = MS_ERR, r = -1;
    if (p->row)
        switch (j->kind) {
        case MB_ARTIST: r = build_artist(p, j->key, g, &st); break;
        case MB_ALBUM: r = build_album(p, j->key, g, &st); break;
        case MB_OF: r = build_of(p, j->key, g, &st); break;
        case MB_TAG: r = build_tag(p, j->key, g, &st); break;
        default: r = build_find(p, j, g, &st);
        }
    p->state = r ? st : MS_OK;
    if (r) p->n = p->isartist = 0;
    if (p->n) { mbrow_t *s = realloc(p->row, sizeof(mbrow_t) * (size_t)p->n); if (s) p->row = s; }
    else { free(p->row); p->row = NULL; }
    if (!r && j->kind != MB_LIST && j->kind != MB_TAG) f_write(p);
    return r;
}
static void *worker(void *arg)
{
    (void)arg;
    old_docs();
    pthread_mutex_lock(&mx);
    for (;;) {
        while (!job_pending && !sc.on) {
            if (!keep.w) { pthread_cond_wait(&cv, &mx); continue; }
            struct timespec ts;                                  /* plus rien a demander : la connexion (memoire TLS) est rendue */
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_sec += 13;
            if (pthread_cond_timedwait(&cv, &mx, &ts)) web_keep_close(&keep, 0);
        }
        int fg = job_pending;
        job_t j = job;
        unsigned g = gen;
        if (fg) { job_pending = 0; job_active = 1; }
        else {
            const char *at = sc.q[sc.i].s, *t = strchr(at, '\t');
            memset(&j, 0, sizeof j);
            j.kind = MB_FIND;
            snprintf(j.key, sizeof j.key, "%.*s", t ? (int)(t - at) : (int)strlen(at), at);
            snprintf(j.album, sizeof j.album, "%s", t ? t + 1 : "");
        }
        cancel.stop = 0;
        pthread_mutex_unlock(&mx);
        mbpage_t p;
        int r = build(&p, &j, g);
        pthread_mutex_lock(&mx);
        if (!fg) {                                       /* recuperation a la suite ; interrompue par l'interface : ce nom repasse */
            free(p.row);
            if (!sc.on || g != gen) continue;
            if (r && p.state == MS_OFFLINE) { sc.on = 0; sc.ended = MS_OFFLINE; continue; }
            name_t *q = &sc.q[sc.i++];
            if (r && ++q->tries < SCAN_TRIES) sc.q[sc.nq++] = *q;
            else if (r || !p.isartist) sc.miss++;
            else sc.got++;
            sc.row = r ? sc.row + 1 : 0;
            if (sc.i >= sc.nq) { sc.on = 0; sc.ended = MS_OK; }
            else if (sc.row >= SCAN_GIVEUP) { sc.on = 0; sc.ended = MS_ERR; }      /* service sature : inutile d'insister */
            L("musicbrainz : fiche %d/%d : %s", sc.got + sc.miss, sc.n, r ? "sans reponse" : p.isartist ? "recue" : "inconnu ou a choisir");
            continue;
        }
        job_active = 0;
        if (g != gen) { free(p.row); continue; }
        if (done_ready) free(done.row);
        done = p;
        done_ready = 1;
        L("musicbrainz : page %d : %s, %d ligne(s)", j.kind, p.state == MS_OK ? "recue" : "sans reponse", p.n);
    }
    return NULL;
}
static void spawn(void)                                  /* sous mx */
{
    if (started) return;
    pthread_t t;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 256 * 1024);
    started = pthread_create(&t, &at, worker, NULL) == 0;
    pthread_attr_destroy(&at);
}
void mb_scan_start(char *names, int n)
{
    pthread_mutex_lock(&mx);
    if (sc.on || n <= 0) { pthread_mutex_unlock(&mx); free(names); return; }
    free(sc.names); free(sc.q);
    memset(&sc, 0, sizeof sc);
    sc.names = names;
    sc.q = calloc((size_t)n * SCAN_TRIES, sizeof *sc.q);
    for (const char *s = names; sc.q && sc.nq < n; s += strlen(s) + 1) sc.q[sc.nq++].s = s;
    sc.n = n;
    spawn();
    sc.on = started && sc.q;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
}
void mb_scan_stop(void)
{
    pthread_mutex_lock(&mx);
    if (sc.on) {
        sc.on = 0;
        sc.ended = MS_NONE;
        if (!job_pending && !job_active) { gen++; web_abort(&cancel); pthread_cond_broadcast(&cv); }
    }
    pthread_mutex_unlock(&mx);
}
int mb_scan_state(int *done, int *total)
{
    pthread_mutex_lock(&mx);
    int on = sc.on;
    *done = sc.got + sc.miss; *total = sc.n;
    pthread_mutex_unlock(&mx);
    return on;
}
int mb_scan_ended(int *got, int *miss)
{
    pthread_mutex_lock(&mx);
    int e = sc.ended;
    sc.ended = 0;
    *got = sc.got; *miss = sc.miss;
    pthread_mutex_unlock(&mx);
    return e;
}

/* ------------------------------------------------------------------ pages (fil de l'interface) */
static mbpage_t pages[NPAGES];
static unsigned clock_used;

static unsigned g_seq;
static int g_failed;

static void start(mbpage_t *p, const char *album, int keep)
{
    pthread_mutex_lock(&mx);
    gen++;
    web_abort(&cancel);
    job.kind = p->kind;
    memcpy(job.key, p->key, sizeof job.key);
    snprintf(job.album, sizeof job.album, "%s", album ? album : "");
    spawn();
    if (!keep) {
        free(p->row);
        p->row = NULL;
        p->n = p->isartist = 0;
        p->state = started ? MS_LOADING : MS_ERR;
    }
    p->busy = keep && started;
    job_pending = started;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
}
static int in_progress(const mbpage_t *p)
{
    pthread_mutex_lock(&mx);
    int r = ((job_pending || job_active) && job.kind == p->kind && !strcmp(job.key, p->key)) ||
            (done_ready && done.kind == p->kind && !strcmp(done.key, p->key));
    pthread_mutex_unlock(&mx);
    return r;
}
int mb_retrying(const mbpage_t *p, int *secs)
{
    pthread_mutex_lock(&mx);
    int mine = p ? job_active && !job_pending && job.kind == p->kind && !strcmp(job.key, p->key) : sc.on && !job_active && !job_pending;
    int64_t ms = rt.at - now_ms();
    int why = mine ? rt.why : 0;
    pthread_mutex_unlock(&mx);
    *secs = ms > 0 ? (int)((ms + 999) / 1000) : 0;
    return why;
}
static int stored_page(mbpage_t *p)                      /* remplit une page vide depuis le disque */
{
    if (p->kind == MB_LIST || p->kind == MB_TAG || !f_read(p, 0)) return 0;
    p->state = MS_OK;
    p->rev = ++g_seq;
    return 1;
}
mbpage_t *mb_peek(int kind, const char *key)
{
    for (int i = 0; i < NPAGES; i++)
        if (pages[i].state && pages[i].kind == kind && !strcmp(pages[i].key, key)) { pages[i].used = ++clock_used; return &pages[i]; }
    return NULL;
}
static void blank(mbpage_t *p, int kind, const char *key)
{
    free(p->row);
    memset(p, 0, sizeof *p);
    p->kind = kind;
    memcpy(p->key, key, sizeof p->key);
    p->state = MS_NONE;
}
mbpage_t *mb_page(int kind, const char *key0, const char *album, int net)
{
    char key[MB_KEY] = "";
    snprintf(key, sizeof key, "%s", key0);
    mbpage_t *p = mb_peek(kind, key);
    if (!p) {
        p = &pages[0];
        for (int i = 1; i < NPAGES; i++) if (pages[i].used < p->used) p = &pages[i];
        blank(p, kind, key);
        if (!stored_page(p)) { blank(p, kind, key); if (net) start(p, album, 0); }
    } else if ((p->state == MS_NONE && net) || (p->state == MS_LOADING && !in_progress(p))) start(p, album, 0);      /* demande chassee par une autre page */
    p->used = ++clock_used;
    return p;
}
void mb_retry(int kind, const char *key, const char *album)
{
    mbpage_t *p = mb_page(kind, key, album, 0);
    if (p->state != MS_LOADING) start(p, album, 0);
}
void mb_refresh(int kind, const char *key, const char *album)
{
    mbpage_t *p = mb_page(kind, key, album, 0);
    if (p->state != MS_LOADING && !p->busy) start(p, album, p->state == MS_OK);
}
int mb_refresh_failed(void) { int f = g_failed; g_failed = 0; return f; }
int mb_poll(void)
{
    static unsigned seen;
    int changed = 0;
    pthread_mutex_lock(&mx);
    mbpage_t r;
    int ready = done_ready;
    if (ready) { r = done; done_ready = 0; }
    unsigned rev = g_rev;
    pthread_mutex_unlock(&mx);
    if (ready) {
        mbpage_t *p = mb_peek(r.kind, r.key);
        if (p && p->busy && r.state != MS_OK) {          /* rafraichissement manque : l'ancien contenu reste */
            g_failed = r.state;
            p->busy = 0;
            changed = 1;
            free(r.row);
        } else if (p) {
            free(p->row);
            r.used = p->used;
            r.rev = ++g_seq;
            r.busy = 0;
            *p = r;
            changed = 1;
        } else free(r.row);
    }
    for (int i = 0; i < NPAGES; i++) {
        mbpage_t *p = &pages[i];
        if (p->busy && !in_progress(p)) { p->busy = 0; changed = 1; }        /* chasse par une autre demande */
        if (rev != seen && p->state == MS_NONE && p->kind == MB_FIND) {      /* la recuperation a pu apporter cette fiche */
            char key[MB_KEY];
            memcpy(key, p->key, sizeof key);
            unsigned used = p->used;
            if (stored_page(p)) changed = 1; else blank(p, MB_FIND, key);
            p->used = used;
        }
    }
    seen = rev;
    return changed;
}
