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

#ifndef MB_DIR
#define MB_DIR DATA_DIR "/mb"
#endif
#define API "https://musicbrainz.org/ws/2/"
#define CHOICES MB_DIR "/choix"
#define DOC_MAX (500 * 1024)
#define KEEP_MAX (96 * 1024)             /* reponse plus grosse : pas gardee */
#define CACHE_MAX (2 * 1024 * 1024)
#define CACHE_DAYS 30
#define TRIES 7
#ifndef GAP_MS
#define GAP_MS 1100
#endif
#define NPAGES 4
#define GROUPS_MAX 300                   /* albums d'un artiste : trois demandes de 100 */

typedef struct { int kind; char key[MB_KEY], album[96]; } job_t;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static job_t job;
static int job_pending, job_active, started, done_ready;
static unsigned gen;                     /* change a chaque nouvelle demande : l'ancienne s'arrete */
static mbpage_t done;
static webcancel_t cancel = {0, -1};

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

/* ------------------------------------------------------------------ reponses gardees */
static void doc_name(const char *url, char *out, size_t n)
{
    uint64_t h = 14695981039346656037ull;
    for (const char *p = url; *p; p++) h = (h ^ (unsigned char)*p) * 1099511628211ull;
    snprintf(out, n, MB_DIR "/%08x%08x.json", (unsigned)(h >> 32), (unsigned)h);
}
static char *doc_read(const char *file, int *fresh)
{
    FILE *f = fopen(file, "rb");
    struct stat st;
    char *b = NULL;
    if (!f) return NULL;
    if (!fstat(fileno(f), &st) && st.st_size > 0 && st.st_size <= KEEP_MAX && (b = malloc((size_t)st.st_size + 1))) {
        if (fread(b, 1, (size_t)st.st_size, f) == (size_t)st.st_size) {
            b[st.st_size] = 0;
            *fresh = time(NULL) - st.st_mtime < CACHE_DAYS * 86400;
        } else { free(b); b = NULL; }
    }
    fclose(f);
    return b;
}
/* efface les reponses les plus anciennes jusqu'a rester sous max octets */
static void cache_trim(long max)
{
    for (int guard = 0; guard < 400; guard++) {
        DIR *d = opendir(MB_DIR);
        struct dirent *e;
        char old[300] = "";
        time_t t = 0;
        long sum = 0;
        if (!d) return;
        while ((e = readdir(d))) {
            char p[300];
            struct stat st;
            size_t l = strlen(e->d_name);
            if (l < 5 || strcmp(e->d_name + l - 5, ".json")) continue;
            snprintf(p, sizeof p, MB_DIR "/%s", e->d_name);
            if (stat(p, &st)) continue;
            sum += st.st_size;
            if (!old[0] || st.st_mtime < t) { t = st.st_mtime; memcpy(old, p, sizeof old); }
        }
        closedir(d);
        if (sum <= max || !old[0] || unlink(old)) return;
    }
}
static void doc_write(const char *file, const char *b, size_t n)
{
    mkdir(MB_DIR, 0700);
    FILE *f = fopen(MB_DIR "/part", "wb");
    if (!f) return;
    int ok = fwrite(b, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (ok) rename(MB_DIR "/part", file); else unlink(MB_DIR "/part");
    cache_trim(CACHE_MAX);
}
void mb_cache_clear(void) { cache_trim(-1); }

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
/* reponse a une adresse (malloc) ; NULL et *st : MS_OFFLINE, MS_ERR */
static char *get(const char *url, unsigned g, int *st)
{
    static int64_t last;
    char file[96];
    int fresh = 0;
    doc_name(url, file, sizeof file);
    char *old = doc_read(file, &fresh);
    if (old && fresh) return old;
    *st = MS_ERR;
    for (int t = 0; t < TRIES; t++) {
        if (wifi_down()) { *st = MS_OFFLINE; break; }
        int64_t wait = (last ? last + GAP_MS - now_ms() : 0) + (t && GAP_MS ? 400 + 500 * t : 0);
        if (pause_ms(wait, g)) break;
        last = now_ms();
        size_t len = 0;
        char *doc = (char *)web_get(url, DOC_MAX, &len, &cancel);
        int code = web_last_status();
        last = now_ms();
        if (doc && *doc == '{' && js_skip(doc)) {
            if (len <= KEEP_MAX) doc_write(file, doc, len);
            free(old);
            return doc;
        }
        free(doc);
        if (code == 400 || code == 404) break;
        L("musicbrainz : essai %d manque (%d)", t + 1, code);
    }
    return old;                                          /* perimee, mais mieux que rien */
}

/* ------------------------------------------------------------------ construction des pages */
static mbrow_t *row(mbpage_t *p, int type)
{
    if (p->n >= MB_ROWS_MAX) return NULL;
    mbrow_t *r = &p->row[p->n++];
    memset(r, 0, sizeof *r);
    r->type = type;
    r->ord = p->n;
    return r;
}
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
    char file[96];
    int fresh = 0;
    size_t len = 0;
    doc_name(url, file, sizeof file);
    char *old = doc_read(file, &fresh);
    if ((old && fresh) || wifi_down()) return old;
    pthread_mutex_lock(&mx);
    int stop = g != gen;
    pthread_mutex_unlock(&mx);
    char *doc = stop ? NULL : (char *)web_get(url, 64 * 1024, &len, &cancel);
    if (doc && *doc == '{' && js_skip(doc)) { doc_write(file, doc, len); free(old); return doc; }
    free(doc);
    return old;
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
        snprintf(r->url, sizeof r->url, "https://coverartarchive.org/release-group/%s/front-250", v[i].id);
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

/* ------------------------------------------------------------------ fil de travail */
static void *worker(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&mx);
    for (;;) {
        while (!job_pending) pthread_cond_wait(&cv, &mx);
        job_t j = job;
        unsigned g = gen;
        job_pending = 0;
        job_active = 1;
        cancel.stop = 0;
        pthread_mutex_unlock(&mx);
        mbpage_t p;
        memset(&p, 0, sizeof p);
        p.kind = j.kind;
        memcpy(p.key, j.key, sizeof p.key);
        p.row = malloc(sizeof(mbrow_t) * MB_ROWS_MAX);
        int st = MS_ERR, r = -1;
        if (p.row)
            r = j.kind == MB_ARTIST ? build_artist(&p, j.key, g, &st) : j.kind == MB_ALBUM ? build_album(&p, j.key, g, &st) : j.kind == MB_OF ? build_of(&p, j.key, g, &st) : build_find(&p, &j, g, &st);
        p.state = r ? st : MS_OK;
        if (r) p.n = p.isartist = 0;
        if (p.n) { mbrow_t *s = realloc(p.row, sizeof(mbrow_t) * (size_t)p.n); if (s) p.row = s; }
        else { free(p.row); p.row = NULL; }
        pthread_mutex_lock(&mx);
        job_active = 0;
        if (g != gen) { free(p.row); continue; }
        if (done_ready) free(done.row);
        done = p;
        done_ready = 1;
        L("musicbrainz : page %d : %s, %d ligne(s)", j.kind, p.state == MS_OK ? "recue" : "sans reponse", p.n);
    }
    return NULL;
}

/* ------------------------------------------------------------------ pages (fil de l'interface) */
static mbpage_t pages[NPAGES];
static unsigned clock_used;

static void start(mbpage_t *p, const char *album)
{
    pthread_mutex_lock(&mx);
    gen++;
    web_abort(&cancel);
    job.kind = p->kind;
    memcpy(job.key, p->key, sizeof job.key);
    snprintf(job.album, sizeof job.album, "%s", album ? album : "");
    if (!started) {
        pthread_t t;
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&at, 256 * 1024);
        started = pthread_create(&t, &at, worker, NULL) == 0;
        pthread_attr_destroy(&at);
    }
    free(p->row);
    p->row = NULL;
    p->n = p->isartist = 0;
    job_pending = started;
    p->state = started ? MS_LOADING : MS_ERR;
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
mbpage_t *mb_peek(int kind, const char *key)
{
    for (int i = 0; i < NPAGES; i++)
        if (pages[i].state && pages[i].kind == kind && !strcmp(pages[i].key, key)) { pages[i].used = ++clock_used; return &pages[i]; }
    return NULL;
}
mbpage_t *mb_page(int kind, const char *key0, const char *album)
{
    char key[MB_KEY];
    snprintf(key, sizeof key, "%s", key0);
    mbpage_t *p = mb_peek(kind, key);
    if (!p) {
        p = &pages[0];
        for (int i = 1; i < NPAGES; i++) if (pages[i].used < p->used) p = &pages[i];
        free(p->row);
        memset(p, 0, sizeof *p);
        p->kind = kind;
        memcpy(p->key, key, sizeof p->key);
        start(p, album);
    } else if (p->state == MS_LOADING && !in_progress(p)) start(p, album);      /* demande chassee par une autre page */
    p->used = ++clock_used;
    return p;
}
void mb_retry(int kind, const char *key)
{
    mbpage_t *p = mb_page(kind, key, NULL);
    if (p->state != MS_LOADING) start(p, NULL);
}
int mb_poll(void)
{
    pthread_mutex_lock(&mx);
    if (!done_ready) { pthread_mutex_unlock(&mx); return 0; }
    mbpage_t r = done;
    done_ready = 0;
    pthread_mutex_unlock(&mx);
    mbpage_t *p = mb_peek(r.kind, r.key);
    if (!p) { free(r.row); return 0; }
    free(p->row);
    r.used = p->used;
    *p = r;
    return 1;
}
