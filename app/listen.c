/* listen.c : voir listen.h. Le fichier ne fait que s'allonger : une coupure de courant n'abime au pire que sa derniere ligne. */
#define _GNU_SOURCE
#include "listen.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ---- styles */
static const struct { const char *w; uint32_t f; } KEY[] = {
#define B(x) (1u << LF_##x)
    {"trip hop", B(ELECTRO) | B(CHILL)}, {"hip hop", B(HIPHOP)}, {"hiphop", B(HIPHOP)}, {"rap", B(HIPHOP)}, {"grime", B(HIPHOP)}, {"drill", B(HIPHOP)},
    {"r&b", B(RNB)}, {"rnb", B(RNB)}, {"rhythm and blues", B(RNB)}, {"soul", B(RNB)}, {"motown", B(RNB)},
    {"synthpop", B(POP) | B(ELECTRO)}, {"synth pop", B(POP) | B(ELECTRO)}, {"electropop", B(POP) | B(ELECTRO)}, {"pop", B(POP)}, {"chanson", B(POP)}, {"variete", B(POP)}, {"variety", B(POP)}, {"variété", B(POP)},
    {"indie", B(INDIE)}, {"indé", B(INDIE)}, {"alternat", B(INDIE)}, {"shoegaze", B(INDIE) | B(ROCK)}, {"lo fi", B(CHILL)}, {"lofi", B(CHILL)},
    {"rockabilly", B(ROCK) | B(COUNTRY)}, {"rock", B(ROCK)}, {"grunge", B(ROCK) | B(INDIE)}, {"psychedel", B(ROCK) | B(INDIE)}, {"new wave", B(ROCK) | B(POP)}, {"britpop", B(ROCK)},
    {"electro", B(ELECTRO)}, {"électro", B(ELECTRO)}, {"house", B(ELECTRO) | B(DANCE)}, {"techno", B(ELECTRO) | B(DANCE)}, {"trance", B(ELECTRO) | B(DANCE)},
    {"edm", B(ELECTRO) | B(DANCE)}, {"dubstep", B(ELECTRO)}, {"drum and bass", B(ELECTRO)}, {"drum & bass", B(ELECTRO)}, {"idm", B(ELECTRO)}, {"synthwave", B(ELECTRO)},
    {"electronica", B(ELECTRO)}, {"funktronica", B(ELECTRO) | B(FUNK)}, {"dancehall", B(REGGAE) | B(DANCE)}, {"dance", B(DANCE)}, {"disco", B(DANCE) | B(FUNK)},
    {"funk", B(FUNK)}, {"jazz", B(JAZZ)}, {"swing", B(JAZZ)}, {"bebop", B(JAZZ)}, {"blues", B(BLUES)},
    {"classical", B(CLASSICAL)}, {"classique", B(CLASSICAL)}, {"klassik", B(CLASSICAL)}, {"baroque", B(CLASSICAL)}, {"opera", B(CLASSICAL)}, {"orchestr", B(CLASSICAL)}, {"piano", B(CLASSICAL)}, {"arrangement", B(SOUNDTRACK) | B(CLASSICAL)},
    {"ambient", B(AMBIENT)}, {"new age", B(AMBIENT)}, {"drone", B(AMBIENT)}, {"chill", B(CHILL)}, {"downtempo", B(CHILL) | B(ELECTRO)}, {"lounge", B(CHILL)}, {"easy listening", B(CHILL)},
    {"folk", B(FOLK)}, {"singer songwriter", B(FOLK)}, {"americana", B(FOLK) | B(COUNTRY)}, {"acoustic", B(FOLK)}, {"bluegrass", B(COUNTRY)}, {"country", B(COUNTRY)},
    {"reggae", B(REGGAE)}, {"ragga", B(REGGAE)}, {"dub", B(REGGAE)}, {"ska", B(REGGAE)},
    {"metal", B(METAL)}, {"métal", B(METAL)}, {"djent", B(METAL)}, {"punk", B(PUNK)}, {"hardcore", B(PUNK)}, {"emo", B(PUNK) | B(INDIE)},
    {"latin", B(LATIN)}, {"salsa", B(LATIN)}, {"reggaeton", B(LATIN) | B(HIPHOP)}, {"bossa", B(LATIN) | B(JAZZ)}, {"samba", B(LATIN)}, {"flamenco", B(LATIN)}, {"cumbia", B(LATIN)},
    {"world", B(WORLD)}, {"monde", B(WORLD)}, {"celtic", B(WORLD) | B(FOLK)}, {"afro", B(WORLD)}, {"african", B(WORLD)}, {"raï", B(WORLD)},
    {"soundtrack", B(SOUNDTRACK)}, {"score", B(SOUNDTRACK)}, {"bande originale", B(SOUNDTRACK)}, {"video game", B(SOUNDTRACK)}, {"film", B(SOUNDTRACK)}, {"anime", B(SOUNDTRACK)},
#undef B
};
/* minuscules (A-Z et lettres accentuees de l'UTF-8 latin), tirets en espaces */
static void low(const char *s, size_t len, char *o, size_t n)
{
    size_t k = 0;
    while (len && isspace((unsigned char)*s)) { s++; len--; }
    while (len && isspace((unsigned char)s[len - 1])) len--;
    if (len >= n) { len = n - 1; while (len && ((unsigned char)s[len] & 0xC0) == 0x80) len--; }      /* pas de caractere coupe */
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i], b = i ? (unsigned char)s[i - 1] : 0;
        o[k++] = (char)(c == '-' || c == '_' ? ' ' : c < 0x80 ? tolower(c) : b == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97 ? c + 0x20 : c);
    }
    o[k] = 0;
}
static int is_word(const char *s, const char *at, size_t len)
{
    return (at == s || !isalpha((unsigned char)at[-1])) && !isalpha((unsigned char)at[len]);
}
static uint32_t fam_low(char *s)                                 /* les morceaux reconnus sont effaces : « trip hop » n'est pas « hip hop » */
{
    uint32_t f = 0;
    for (unsigned k = 0; k < sizeof KEY / sizeof *KEY; k++) {
        size_t len = strlen(KEY[k].w);
        char *at = strstr(s, KEY[k].w);
        if (!at || (len <= 3 && strcmp(KEY[k].w, "pop") && !is_word(s, at, len))) continue;      /* « ska », « dub », « rap » : mots entiers */
        f |= KEY[k].f;
        memset(at, '.', len);
    }
    if (strstr(s, "trap")) f |= 1u << LF_HIPHOP;
    return f;
}
uint32_t sty_fam(const char *name)
{
    char b[64];
    low(name, strlen(name), b, sizeof b);
    return fam_low(b);
}
void sty_add(sty_t *s, const char *names)
{
    while (*names) {
        size_t l = strcspn(names, ",;/|");
        char b[sizeof s->t[0]], c[64];
        low(names, l, b, sizeof b);
        low(names, l, c, sizeof c);
        s->fam |= fam_low(c);
        int in = !b[0];
        for (int i = 0; i < s->n && !in; i++) in = !strcmp(s->t[i], b);
        if (!in && s->n < STY_MAX) memcpy(s->t[s->n++], b, sizeof b);
        names += l;
        if (*names) names++;
    }
}
float sty_sim(const sty_t *a, const sty_t *b)
{
    uint32_t both = a->fam & b->fam, any = a->fam | b->fam;
    int same = 0;
    for (int i = 0; i < a->n; i++) for (int j = 0; j < b->n; j++) same += !strcmp(a->t[i], b->t[j]);
    if (same > 3) same = 3;
    return (any ? (float)__builtin_popcount(both) / (float)__builtin_popcount(any) : 0) + 0.5f * (float)same;
}

/* ---- ecoutes en memoire */
#define DAY 86400.0f
static ls_art_t *arts; static int nart, capart;
static struct { uint32_t h; int n; } *trks; static int ntrk, captrk;         /* table a adressage ouvert, h = 0 : libre */
static int total, loaded, fresh = 1;
static struct { char *line; } wait_[64]; static int nwait;                  /* pas encore ecrites : carte absente */

static uint32_t hash(uint32_t h, const char *s)                              /* casse et accents latins ignores */
{
    char b[200];
    low(s, strlen(s), b, sizeof b);
    for (const char *p = b; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    return h;
}
static void main_artist(const char *s, char *o, size_t n)                    /* « Daft Punk; Pharrell Williams » : le premier nom */
{
    static const char *const CUT[] = {";", " & ", " feat", " · ", " • ", " x "};
    snprintf(o, n, "%s", s);
    for (unsigned c = 0; c < sizeof CUT / sizeof *CUT; c++) { char *f = strstr(o, CUT[c]); if (f && f > o) *f = 0; }
}
static uint32_t trk_hash(const char *artist, const char *title)
{
    char a[128];
    main_artist(artist, a, sizeof a);
    uint32_t h = hash(hash(2166136261u, a) * 31 + 7, title);
    return h ? h : 1;
}
static int *trk_at(uint32_t h, int add)
{
    if (add && (ntrk + 1) * 4 > captrk * 3) {
        int cap = captrk ? captrk * 2 : 256;
        void *v = calloc((size_t)cap, sizeof *trks);
        if (!v) return NULL;
        __typeof__(trks) old = trks;
        int n = captrk;
        trks = v; captrk = cap;
        for (int i = 0; i < n; i++) if (old[i].h) {
            int k = (int)(old[i].h & (uint32_t)(cap - 1));
            while (trks[k].h) k = (k + 1) & (cap - 1);
            trks[k] = old[i];
        }
        free(old);
    }
    if (!captrk) return NULL;
    int k = (int)(h & (uint32_t)(captrk - 1));
    while (trks[k].h && trks[k].h != h) k = (k + 1) & (captrk - 1);
    if (!trks[k].h) { if (!add) return NULL; trks[k].h = h; ntrk++; }
    return &trks[k].n;
}
static ls_art_t *art_at(const char *name, int add)
{
    char a[128], b[128], c[128];
    low(name, strlen(name), a, sizeof a);
    if (!a[0]) return NULL;
    main_artist(name, c, sizeof c);
    low(c, strlen(c), b, sizeof b);
    for (int pass = 0; pass < 2; pass++)                                     /* le nom entier d'abord */
        for (int i = 0; i < nart; i++) {
            char d[128];
            low(arts[i].name, strlen(arts[i].name), d, sizeof d);
            if (!strcmp(d, pass ? b : a)) return &arts[i];
        }
    if (!add) return NULL;
    if (nart == capart) {
        void *v = realloc(arts, sizeof *arts * (size_t)(capart + 64));
        if (!v) return NULL;
        arts = v; capart += 64;
    }
    char *n = strdup(c);
    if (!n) return NULL;
    memset(&arts[nart], 0, sizeof *arts);
    arts[nart].name = n;
    arts[nart].styles = NULL;
    return &arts[nart++];
}
static void count(uint32_t when, const char *artist, const char *title, const char *styles, float w)
{
    int *t = trk_at(trk_hash(artist, title), 1);
    if (t) ++*t;
    ls_art_t *a = art_at(artist, 1);
    if (!a) return;
    float age = ((float)time(NULL) - (float)when) / DAY;
    if (when && age > 0) w /= 1 + age / 90;                                  /* trois mois : moitie */
    a->w += w; a->n++;
    if (when > a->last) a->last = when;
    if (styles[0] && (!a->styles || strcmp(a->styles, styles))) {
        char *s = strdup(styles);
        if (s) { free((char *)a->styles); a->styles = s; }
    }
}
static void clear(void)
{
    for (int i = 0; i < nart; i++) { free((char *)arts[i].name); free((char *)arts[i].styles); }
    free(arts); free(trks);
    arts = NULL; trks = NULL; nart = capart = ntrk = captrk = total = 0;
}
static void line_in(char *l)
{
    char *f[6], *p = l;
    int n = 0;
    l[strcspn(l, "\r\n")] = 0;
    while (n < 6 && p) { f[n++] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
    if (n < 4 || !f[2][0] || !f[3][0]) return;                               /* ligne coupee, ou vide */
    char *e;
    unsigned long long when = strtoull(f[0], &e, 10);
    if (e == f[0] || *e) return;
    count(when > 0xFFFFFFFFull ? 0 : (uint32_t)when, f[2], f[3], n > 5 ? f[5] : "", 1);
    total++;
}
void ls_load(int card)
{
    clear();
    loaded = card;
    fresh = 1;
    FILE *f = card ? fopen(LS_FILE, "r") : NULL;
    char l[1200];
    int skip = 0;
    while (f && fgets(l, sizeof l, f)) {
        int whole = strchr(l, '\n') != NULL;
        if (!skip) line_in(l);                                               /* une ligne trop longue perd sa fin */
        skip = !whole;
    }
    if (f) fclose(f);
    for (int i = 0; i < nwait; i++) { snprintf(l, sizeof l, "%s", wait_[i].line); line_in(l); }
    ls_flush(card);
}
void ls_flush(int card)
{
    if (!card || !nwait) return;
    mkdir(LS_DIR, 0755);
    FILE *f = fopen(LS_FILE, "a+");
    if (!f) return;
    if (!fseek(f, -1, SEEK_END) && fgetc(f) != '\n') fseek(f, 0, SEEK_END), fputc('\n', f);      /* derniere ligne coupee */
    fseek(f, 0, SEEK_END);
    for (int i = 0; i < nwait; i++) fputs(wait_[i].line, f);
    int bad = fflush(f) || ferror(f) || fsync(fileno(f));
    if (fclose(f) || bad) return;                                            /* carte pleine ou retiree : nouvel essai a la prochaine ecoute */
    for (int i = 0; i < nwait; i++) free(wait_[i].line);
    nwait = 0;
}
static void field(char *o, size_t n, const char *s)
{
    size_t k = strlen(o);
    for (; *s && k + 2 < n; s++) o[k++] = (unsigned char)*s < 0x20 ? ' ' : *s;
    while (k && ((unsigned char)o[k - 1] & 0xC0) == 0x80 && *s && ((unsigned char)*s & 0xC0) == 0x80) k--;
    o[k] = 0;
}
void ls_add(int card, const char *path, const char *artist, const char *title, const char *album, const char *styles)
{
    if (!artist[0] || !title[0]) return;
    if (card && !loaded) ls_load(1);
    char l[1200];
    uint32_t now = (uint32_t)time(NULL);
    const char *v[5] = {path, artist, title, album, styles};
    static const size_t LIM[5] = {420, 560, 720, 880, 1100};                 /* chaque champ garde sa place */
    snprintf(l, sizeof l, "%u", now);
    for (int i = 0; i < 5; i++) { strcat(l, "\t"); field(l, LIM[i], v[i]); }
    strcat(l, "\n");
    if (nwait == (int)(sizeof wait_ / sizeof *wait_)) { free(wait_[0].line); memmove(wait_, wait_ + 1, sizeof wait_ - sizeof *wait_); nwait--; }
    if ((wait_[nwait].line = strdup(l))) nwait++;
    line_in(l);
    ls_flush(card);
}
void ls_seed(const char *artist, const char *title, const char *styles) { if (artist[0] && title[0]) count(0, artist, title, styles, 0.5f); }
uint32_t ls_key(const char *artist)
{
    char a[128];
    main_artist(artist, a, sizeof a);
    return hash(2166136261u, a);
}
int ls_fresh(void) { int r = fresh; fresh = 0; return r; }
int ls_total(void) { return total; }
int ls_track_n(const char *artist, const char *title) { int *n = trk_at(trk_hash(artist, title), 0); return n ? *n : 0; }
const ls_art_t *ls_artist(const char *name) { return art_at(name, 0); }
int ls_artists(const ls_art_t **v) { *v = arts; return nart; }

int ls_tick(const char *path, int playing, uint32_t pos_ms, uint32_t dur_ms)
{
    static char id[400];
    static uint32_t last_pos;
    static long long heard;
    static int counted;
    static double last_t;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    double t = (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
    int r = 0;
    if (strcmp(path, id) || (counted && pos_ms < 5000 && last_pos > pos_ms + 5000)) {      /* autre titre, ou le meme repris du debut */
        snprintf(id, sizeof id, "%s", path);
        heard = 0; counted = 0;
        last_pos = pos_ms;
    }
    if (id[0] && playing) {
        long long d = (long long)pos_ms - last_pos;
        if (d > 0 && d <= (long long)((t - last_t) * 1000) + 3000) heard += d;             /* un saut dans le titre ne compte pas */
        if (!counted && heard >= (dur_ms && dur_ms / 2 < 240000 ? dur_ms / 2 : 240000)) counted = r = 1;
    }
    last_pos = pos_ms;
    last_t = t;
    return r;
}
