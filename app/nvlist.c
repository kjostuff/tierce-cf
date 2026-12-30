/* nvlist.c : voir nvlist.h. Fichier : « TCN1 <longueur> <somme>\n » puis la reponse du serveur, telle quelle. */
#define _GNU_SOURCE
#include "app.h"
#include "nvlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#define KEEP 800                          /* fichiers gardes ; au-dela, les plus anciens partent */
#define MAX_LEN (3 * 1024 * 1024)
#define SPARE (20ull * 1024 * 1024)       /* place laissee sur la carte */
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static int nfiles = -1;

uint64_t nvl_sum(const char *b, size_t n)
{
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < n; i++) h = (h ^ (unsigned char)b[i]) * 1099511628211ull;
    return h ? h : 1;
}
static void f_name(uint32_t account, int kind, const char *tag, char *out, size_t n)
{
    char k[128];
    int l = snprintf(k, sizeof k, "%08x/%d/%s", (unsigned)account, kind, tag);
    uint64_t h = nvl_sum(k, l < (int)sizeof k ? (size_t)l : sizeof k - 1);
    snprintf(out, n, NVL_DIR "/%08x%08x", (unsigned)(h >> 32), (unsigned)h);
}
static int ours(const char *n) { return strlen(n) == 16 && strspn(n, "0123456789abcdef") == 16; }
typedef struct { char n[17]; long long t; } ent_t;
static int by_time(const void *a, const void *b) { long long x = ((const ent_t *)a)->t, y = ((const ent_t *)b)->t; return x < y ? -1 : x > y; }
static void prune(int keep)               /* mx tenu */
{
    DIR *d = opendir(NVL_DIR);
    ent_t *v = NULL;
    int n = 0, cap = 0;
    struct dirent *e;
    char p[300];
    nfiles = 0;
    if (!d) return;
    while ((e = readdir(d))) {
        struct stat st;
        if (!ours(e->d_name)) continue;
        snprintf(p, sizeof p, NVL_DIR "/%s", e->d_name);
        if (n == cap) {
            ent_t *w = realloc(v, sizeof *v * (size_t)(cap = cap ? cap * 2 : 128));
            if (!w) break;
            v = w;
        }
        memcpy(v[n].n, e->d_name, 17);
        v[n++].t = keep && !stat(p, &st) ? (long long)st.st_mtime : 0;
    }
    closedir(d);
    nfiles = n;
    if (n > keep) {
        qsort(v, (size_t)n, sizeof *v, by_time);
        for (int i = 0; i < n - keep; i++) { snprintf(p, sizeof p, NVL_DIR "/%s", v[i].n); if (!unlink(p)) nfiles--; }
    }
    free(v);
}
char *nvl_read(uint32_t account, int kind, const char *tag, size_t *len, uint64_t *sum)
{
    char p[200], h[64], *b = NULL;
    unsigned long n;
    unsigned long long s;
    if (!sd_mounted()) return NULL;
    f_name(account, kind, tag, p, sizeof p);
    pthread_mutex_lock(&mx);
    FILE *f = fopen(p, "rb");
    if (f) {
        if (fgets(h, sizeof h, f) && sscanf(h, "TCN1 %lu %llx", &n, &s) == 2 && n && n <= MAX_LEN && (b = malloc(n + 1))) {
            if (fread(b, 1, n, f) == n && nvl_sum(b, n) == s) { b[n] = 0; *len = n; *sum = s; }
            else { free(b); b = NULL; }
        }
        fclose(f);
        if (!b) unlink(p);                /* coupe par un retrait de la carte ou un arret */
    }
    pthread_mutex_unlock(&mx);
    return b;
}
void nvl_write(uint32_t account, int kind, const char *tag, const char *b, size_t n, uint64_t sum)
{
    char p[200];
    struct statvfs v;
    if (!sd_mounted() || !n || n > MAX_LEN) return;
    f_name(account, kind, tag, p, sizeof p);
    pthread_mutex_lock(&mx);
    char up[200] = NVL_DIR;
    *strrchr(up, '/') = 0;
    mkdir(up, 0755);
    mkdir(NVL_DIR, 0755);
    if (statvfs(NVL_DIR, &v) || (unsigned long long)v.f_bavail * v.f_frsize < SPARE) { pthread_mutex_unlock(&mx); return; }
    int fresh = access(p, F_OK) != 0;
    if (nfiles < 0 || (fresh && nfiles >= KEEP + 50)) prune(KEEP);
    FILE *f = fopen(NVL_DIR "/part", "wb");
    if (f) {
        fprintf(f, "TCN1 %lu %llx\n", (unsigned long)n, (unsigned long long)sum);
        int ok = fwrite(b, 1, n, f) == n;
        ok = fclose(f) == 0 && ok;
        if (ok && !rename(NVL_DIR "/part", p)) nfiles += fresh;
        else unlink(NVL_DIR "/part");
    }
    pthread_mutex_unlock(&mx);
}
void nvl_clear(void)
{
    if (!sd_mounted()) return;
    pthread_mutex_lock(&mx);
    prune(0);
    pthread_mutex_unlock(&mx);
}
