/* ui_sg.inc : Mix et Suggestions (inclus par ui.c, apres ui_jm.inc). Les deux pesent des titres de la carte et du serveur
 * d'apres leurs styles (genre du fichier, fiche gardee de l'artiste, genres de Navidrome) et les ecoutes (listen.c). */

typedef struct { own_t o; float s; uint32_t who; char t[28]; } cand_t;        /* s : interet ; who : artiste principal ; t : style affiche */
typedef struct { cand_t *v; int n, cap; lib_t *ref[8]; int nref; } bag_t;     /* ref : bibliotheques gardees tant que le sac vit */
static void bag_free(bag_t *b)
{
    for (int i = 0; i < b->nref; i++) lib_unref(b->ref[i]);
    free(b->v);
    memset(b, 0, sizeof *b);
}
static int bag_ref(bag_t *b, lib_t *l)
{
    for (int i = 0; i < b->nref; i++) if (b->ref[i] == l) return 1;
    if (b->nref == (int)(sizeof b->ref / sizeof *b->ref)) return 0;
    b->ref[b->nref++] = l;
    lib_ref(l);
    return 1;
}
static cand_t *bag_add(bag_t *b, lib_t *l, int ti)
{
    if (!bag_ref(b, l)) return NULL;
    if (b->n == b->cap) {
        int cap = b->cap ? b->cap * 2 : 128;
        cand_t *v = realloc(b->v, sizeof *v * (size_t)cap);
        if (!v) return NULL;
        b->v = v; b->cap = cap;
    }
    cand_t *c = &b->v[b->n++];
    memset(c, 0, sizeof *c);
    c->o = (own_t){l, ti};
    return c;
}
static float rnd(void) { return (float)(rand() & 0xFFFF) / 65536.0f; }
static const char *who_of(const lib_t *l, const track_t *t)                   /* artiste de l'album d'abord : « Daft Punk », pas « Daft Punk, Pharrell Williams » */
{
    const char *aa = lib_is_online(LS(l, t->path)) ? "" : LS(l, t->aartist);
    return aa[0] && !is_various(aa) ? aa : LS(l, t->artist);
}
static void sty_mb(sty_t *s, const char *artist)
{
    char g[4][32];
    int k = artist[0] && !is_various(artist) && mb_stored(artist) ? mb_genres_of(artist, g) : 0;
    for (int i = 0; i < k; i++) sty_add(s, g[i]);
}
static void sty_track(sty_t *s, const lib_t *l, int ti)
{
    const track_t *t = &l->tr[ti];
    memset(s, 0, sizeof *s);
    sty_mb(s, who_of(l, t));
    sty_add(s, LS(l, trk_style(t, LS(l, t->path))));
}
static void cand_set(cand_t *c, const sty_t *s, uint32_t who, float v, int want)      /* want : famille a montrer, ou -1 */
{
    c->who = who; c->s = v;
    int k = 0;
    if (want >= 0) for (int i = s->n - 1; i >= 0; i--) if (sty_fam(s->t[i]) >> want & 1) k = i;
    if (s->n) snprintf(c->t, sizeof c->t, "%s", s->t[k]);
}
/* tous les titres de la carte que f juge dignes d'interet (> 0) */
static void cands_card(bag_t *b, int want, float (*f)(const sty_t *s, const track_t *t, const char *who))
{
    if (!lib) return;
    tags_load();                                                 /* tags des fiches gardees, relus seulement si elles changent */
    for (int r = 0; r < lib->narts; r++) {
        const char *name = LS(lib, lib->arts[r].name);
        sty_t base, s;
        uint32_t gen = 0, who = 0;
        int various = is_various(name), have = 0;
        memset(&base, 0, sizeof base);
        if (!various) {
            for (int j = 0; j < 4; j++) if (tg.of && tg.of[r * 4 + j] >= 0) sty_add(&base, tg.t[tg.of[r * 4 + j]].name);
            who = ls_key(name);
        }
        s = base;
        for (int a = lib->arts[r].a0; a < lib->arts[r].a0 + lib->arts[r].na; a++)
            for (int k = 0; k < lib->albs[a].nt; k++) {
                int ti = lib->alb_tracks[lib->albs[a].t0 + k];
                const track_t *t = &lib->tr[ti];
                if (!LS(lib, t->title)[0]) continue;
                if (various) sty_track(&s, lib, ti);
                else if (!have || t->genre != gen) { s = base; sty_add(&s, LS(lib, t->genre)); gen = t->genre; have = 1; }
                const char *w = various ? LS(lib, t->artist) : name;
                float v = f(&s, t, w);
                if (v <= 0) continue;
                cand_t *c = bag_add(b, lib, ti);
                if (!c) return;
                cand_set(c, &s, !various ? who : w[0] ? ls_key(w) : ls_key(LS(lib, t->path)), v, want);      /* sans artiste : chacun le sien, sinon un seul serait garde */
            }
    }
}
static int by_score(const void *a, const void *b) { float x = ((const cand_t *)a)->s, y = ((const cand_t *)b)->s; return x < y ? 1 : x > y ? -1 : 0; }
static int same_song(const cand_t *a, const cand_t *b)
{
    if (a->who != b->who) return 0;
    return find_song(a->o.l, &a->o.ti, 1, LS(b->o.l, b->o.l->tr[b->o.ti].title)) >= 0;
}
/* garde les max meilleurs, per au plus par artiste, sans deux fois le meme titre ni un titre de ref[] ; le reste est oublie */
static void bag_pick(bag_t *b, int max, int per, const cand_t *ref, int nref)
{
    int n = 0;
    if (b->n) qsort(b->v, (size_t)b->n, sizeof *b->v, by_score);
    for (int i = 0; i < b->n && n < max; i++) {
        cand_t c = b->v[i];
        int k = 0, bad = 0;
        for (int j = 0; j < n && !bad; j++) if (b->v[j].who == c.who) bad = ++k >= per || same_song(&b->v[j], &c);
        for (int j = 0; j < nref && !bad; j++) bad = same_song(&ref[j], &c);
        if (!bad) b->v[n++] = c;
    }
    b->n = n;
}
static void spread(cand_t *v, int n)                             /* pas deux fois de suite le meme artiste, tant que c'est possible */
{
    for (int i = 1; i < n; i++) {
        if (v[i].who != v[i - 1].who) continue;
        for (int j = i + 1; j < n; j++) if (v[j].who != v[i - 1].who) { cand_t c = v[i]; v[i] = v[j]; v[j] = c; break; }
    }
}
static int blend(const bag_t *const *b, int nb, cand_t *o)       /* les sacs meles a proportion de leur taille */
{
    int at[4] = {0}, n = 0;
    for (;;) {
        int best = -1;
        float p = 2;
        for (int k = 0; k < nb; k++) if (at[k] < b[k]->n) { float q = ((float)at[k] + 0.5f) / (float)b[k]->n; if (q < p) { p = q; best = k; } }
        if (best < 0) break;
        o[n++] = b[best]->v[at[best]++];
    }
    spread(o, n);
    return n;
}
/* une seule bibliotheque pour tous ces titres (une reference a rendre) et leurs indices, dans l'ordre */
static lib_t *cands_lib(const cand_t *v, int n, int **idx)
{
    int *ix = malloc(sizeof(int) * (size_t)(n + 1)), *g = malloc(sizeof(int) * (size_t)(n + 1)), *none = g, tot = 0;
    char *done = calloc((size_t)n + 1, 1);
    lib_t *acc = NULL;
    *idx = NULL;
    for (int i = 0; ix && g && done && i < n; i++) {
        if (done[i]) continue;
        int k = 0;
        for (int j = i; j < n; j++) if (!done[j] && v[j].o.l == v[i].o.l) { done[j] = 1; ix[j] = tot + k; g[k++] = v[j].o.ti; }
        int *all = acc ? malloc(sizeof(int) * (size_t)(tot + 1)) : none;
        for (int j = 0; acc && all && j < tot; j++) all[j] = j;
        lib_t *l = all ? lib_compose(acc ? acc : v[i].o.l, all, acc ? tot : 0, v[i].o.l, g, k) : NULL;
        if (acc) { free(all); lib_unref(acc); }
        acc = l;
        if (!acc) break;
        tot += k;
    }
    free(g); free(done);
    if (!acc) { free(ix); return NULL; }
    *idx = ix;
    return acc;
}
/* genres du serveur les plus proches, w() donnant leur interet ; renvoie leur nombre */
static int genres_pick(const jpage_t *p, float (*w)(const sty_t *s), char out[][JM_SEARCH_MAX + 1], int max)
{
    float sc[4] = {0};
    int n = 0;
    for (int i = 0; i < p->n; i++) {
        sty_t s;
        memset(&s, 0, sizeof s);
        if (strlen(p->it[i].name) > JM_SEARCH_MAX) continue;     /* la demande serait coupee */
        sty_add(&s, p->it[i].name);
        float v = w(&s) * (p->it[i].nt >= 5 ? 1.0f : 0.4f + 0.12f * (float)p->it[i].nt);
        if (v <= 0) continue;
        int at = n < max ? n++ : max - 1;
        if (at == max - 1 && n == max && sc[at] >= v) continue;
        while (at > 0 && sc[at - 1] < v) { sc[at] = sc[at - 1]; memcpy(out[at], out[at - 1], JM_SEARCH_MAX + 1); at--; }
        sc[at] = v;
        snprintf(out[at], JM_SEARCH_MAX + 1, "%s", p->it[i].name);
    }
    return n;
}
static int nv_usable(void) { return src_use(SRC_NV); }

/* ---- Mix : le titre choisi joue, et la suite de la file est remplacee par des titres proches */
enum { MX_ARTISTS, MX_SIMILAR, MX_GENRES, MX_SONGS, MX_END };
static struct { int wait, step, k, ng, down, year, loose, wide, seen; unsigned rev; char path[400], id[44], gen[4][JM_SEARCH_MAX + 1]; uint32_t t0, who; sty_t st; cand_t self; bag_t srv; char artist[96]; } mix;
#define MIX_MAX 60
static int mix_can(const lib_t *l, int i)
{
    const char *p = LS(l, l->tr[i].path);
    return strncmp(p, "nv:", 3) ? p[0] != 0 : strlen(p) > 5;     /* de n'importe quelle source : la suite vient de la carte et du serveur */
}
static void mix_stop(void) { mix.wait = 0; bag_free(&mix.srv); if (mix.self.o.l) lib_unref(mix.self.o.l); mix.self.o.l = NULL; }
static void mix_start(const lib_t *l, int i)
{
    if (!mix_can(l, i)) return;
    mix_stop();
    const track_t *t = &l->tr[i];
    const char *who = who_of(l, t);
    int nv = !strncmp(LS(l, t->path), "nv:", 3);
    snprintf(mix.path, sizeof mix.path, "%s", LS(l, t->path));
    snprintf(mix.artist, sizeof mix.artist, "%s", who);
    snprintf(mix.id, sizeof mix.id, "%s", nv ? mix.path + 5 : "");
    sty_track(&mix.st, l, i);
    mix.year = t->year;
    mix.who = ls_key(who);
    mix.self.o = (own_t){(lib_t *)l, i};
    mix.self.who = mix.who;
    lib_ref((lib_t *)l);
    if (cur.radio || cur.state == AS_IDLE || strcmp(cur.path, mix.path)) audio_play_queue((lib_t *)l, &i, 1, 0);
    mix.wait = 1; mix.k = mix.ng = mix.down = mix.loose = mix.wide = mix.seen = 0;
    mix.t0 = lv_tick_get();
    mix.step = !nv_usable() ? MX_END : nv ? MX_SIMILAR : MX_ARTISTS;
    if (mix.step == MX_END) return;
    jm_pend.act = JA_NONE;                           /* une seule attente a la fois */
    jm_forget(JQ_NV_MIX); jm_forget(JQ_NV_SONGS);    /* toujours un nouveau tirage */
    ui_toast(tr("Un instant…"));
}
static float mix_card(const sty_t *s, const track_t *t, const char *who)
{
    float v = sty_sim(&mix.st, s);
    const char *p = LS(lib, t->path);
    if (!strcmp(p, mix.path)) return 0;
    if (mix.wide && v < 0.3f)                        /* trop peu de titres proches : le meme artiste, puis les titres sans style connu ; tout, si celui qui joue n'en a pas */
        v = who[0] && ls_key(who) == mix.who ? 0.3f : (!mix.st.fam && !mix.st.n) || (!s->fam && !s->n) ? 0.1f : 0;
    if (v <= 0 || (!mix.wide && v < 0.3f)) return 0;
    if (mix.year && t->year) { int d = abs(mix.year - t->year); v += d <= 5 ? 0.15f : d > 25 ? -0.15f : 0; }
    return v * (0.6f + 0.8f * rnd()) / (1 + 0.25f * (float)ls_track_n(who, LS(lib, t->title)));
}
static float mix_genre(const sty_t *s) { return sty_sim(&mix.st, s); }
static void mix_take(const jpage_t *p, int similar)              /* titres du serveur ; similar : deja choisis par lui */
{
    for (int k = 0; p->lib && k < p->n; k++) {
        int ti = p->idx[k];
        const track_t *t = &p->lib->tr[ti];
        sty_t s;
        if (!strcmp(LS(p->lib, t->path), mix.path)) continue;
        sty_track(&s, p->lib, ti);
        cand_t *c = bag_add(&mix.srv, p->lib, ti);
        if (!c) return;
        const char *w = who_of(p->lib, t);
        cand_set(c, &s, ls_key(w), (similar ? 1 : sty_sim(&mix.st, &s)) * (0.6f + 0.8f * rnd()) / (1 + 0.25f * (float)ls_track_n(w, LS(p->lib, t->title)) + 0.05f * (float)(t->size > 40 ? 40 : t->size)), -1);
    }
}
static void mix_end(void)
{
    if (!mix.st.fam && !mix.st.n)                                /* titre sans style connu : celui des titres que le serveur en rapproche */
        for (int k = 0; k < mix.srv.n && k < 12; k++) if (mix.srv.v[k].t[0] && mix.st.n < 3) sty_add(&mix.st, mix.srv.v[k].t);
    bag_t card;
    memset(&card, 0, sizeof card);
    cands_card(&card, -1, mix_card);
    if (card.n + mix.srv.n < 15) { bag_free(&card); mix.wide = 1; cands_card(&card, -1, mix_card); }
    bag_pick(&card, mix.srv.n ? MIX_MAX / 2 : MIX_MAX, 3, &mix.self, 1);
    cand_t *ref = malloc(sizeof *ref * (size_t)(card.n + 1)), *all = malloc(sizeof *all * MIX_MAX * 2);
    int n = 0, *idx = NULL;
    if (ref && all) {
        ref[0] = mix.self;
        if (card.n) memcpy(ref + 1, card.v, sizeof *ref * (size_t)card.n);
        /* un titre present des deux cotes : celui de la carte. Rapproches par le seul genre du serveur, souvent vague
         * (« Pop Rock ») : moins de titres, et moins du meme artiste */
        int room = MIX_MAX - card.n;
        if (mix.loose && card.n >= 10 && room > card.n * 2 / 3) room = card.n * 2 / 3;
        bag_pick(&mix.srv, room, mix.loose ? 2 : 3, ref, card.n + 1);
        const bag_t *b[2] = {&card, &mix.srv};
        n = blend(b, 2, all);
        for (int i = 1; i < n && all[0].who == mix.who; i++)               /* le premier : un autre artiste que celui qui joue */
            if (all[i].who != mix.who) { cand_t c = all[0]; all[0] = all[i]; all[i] = c; spread(all, n); }
    }
    lib_t *l = n ? cands_lib(all, n, &idx) : NULL;
    if (l) {
        char m[64];
        if (audio_queue_rev() == mix.rev) audio_queue_clear_next();        /* sinon : ajouts faits pendant l'attente, gardes devant */
        audio_queue_add(l, idx, n, 0);
        lib_unref(l);
        snprintf(m, sizeof m, trc(n, "Mix : %d titre à suivre", "Mix : %d titres à suivre"), n);
        ui_toast(m);
    } else ui_toast(mix.down == JS_OFFLINE ? tr("Hors ligne") : mix.down ? tr("Navidrome ne répond pas") : tr("Aucun titre proche trouvé"));
    free(idx); free(ref); free(all);
    bag_free(&card);
    mix_stop();
}
static void mix_tick(void)
{
    if (!mix.wait) return;
    const jpage_t *p;
    if (!mix.seen && !strcmp(cur.path, mix.path) && lv_tick_elaps(mix.t0) > 300) { mix.seen = 1; mix.rev = audio_queue_rev(); }
    if (mix.step != MX_END && lv_tick_elaps(mix.t0) > 20000) { mix.down = JS_ERR; mix.step = MX_END; }
    switch (mix.step) {
    case MX_ARTISTS: {
        int r = nl_step();
        if (!r) return;
        if (r < 0) { mix.down = -r; mix.step = MX_END; break; }
        const char *id = nl_find(mix.artist, "");
        if (id) snprintf(mix.id, sizeof mix.id, "%s", id);
        mix.step = id ? MX_SIMILAR : MX_GENRES;
        return;
    }
    case MX_SIMILAR:
        if (!(p = nv_page(JQ_NV_MIX, mix.id))) return;
        if (p->state == JS_OK) mix_take(p, 1); else mix.down = p->state;
        mix.step = mix.srv.n >= 15 || mix.down ? MX_END : MX_GENRES;      /* souvent deux ou trois titres seulement : complete par le genre */
        return;
    case MX_GENRES:
        if (!mix.st.fam && !mix.st.n) { mix.step = MX_END; return; }
        if (!(p = nv_page(JQ_NV_GENRES, ""))) return;
        if (p->state != JS_OK) { mix.down = p->state; mix.step = MX_END; return; }
        mix.ng = genres_pick(p, mix_genre, mix.gen, 4);
        mix.loose = 1;
        mix.step = mix.ng ? MX_SONGS : MX_END;
        return;
    case MX_SONGS:
        if (!(p = nv_page(JQ_NV_SONGS, mix.gen[mix.k]))) return;
        if (p->state == JS_OK) mix_take(p, 0); else mix.down = p->state;
        if (++mix.k >= mix.ng || mix.down || (mix.k >= 2 && mix.srv.n >= 60)) mix.step = MX_END;
        return;
    }
    if (!mix.seen && !cur.radio && !strcmp(cur.path, mix.path)) return;
    if (cur.radio || strcmp(cur.path, mix.path)) {   /* pas encore demarre, ou l'ecoute est passee a autre chose */
        if (lv_tick_elaps(mix.t0) > 28000 || (cur.path[0] && cur.state == AS_PLAYING && lv_tick_elaps(mix.t0) > 8000)) mix_stop();
        return;
    }
    mix_end();
}
static const track_t *np_track(void)                             /* titre affiche, de n'importe quelle source ; NULL si la file ne lui correspond pas */
{
    if (cur.radio || !cur.path[0]) return NULL;
    queue_sync(0);
    if (!q_lib || cur.qpos < 0 || cur.qpos >= q_n) return NULL;
    const track_t *t = &q_lib->tr[q_idx[cur.qpos]];
    return strcmp(LS(q_lib, t->path), cur.path) ? NULL : t;
}
static void np_mix(void) { if (np_track()) mix_start(q_lib, q_idx[cur.qpos]); }
static void np_mix_refresh(void) { vis(n_mix, !cur.radio && cur.path[0]); }

/* ---- une ecoute vient d'etre comptee */
void ui_listened(const char *path)
{
    const track_t *t = np_track();
    const lib_t *l = q_lib;
    int ti = t ? q_idx[cur.qpos] : -1;
    if (!t || strcmp(LS(q_lib, t->path), path)) {
        if (!lib || (ti = lib_find_path(lib, path)) < 0) return;
        l = lib; t = &lib->tr[ti];
    }
    sty_t s;
    char g[200] = "";
    sty_track(&s, l, ti);
    for (int i = 0; i < s.n; i++) snprintf(g + strlen(g), sizeof g - strlen(g), "%s%s", i ? ", " : "", s.t[i]);
    ls_add(sd_mounted(), path, who_of(l, t), LS(l, t->title), LS(l, t->album), g);
}

/* ---- Suggestions : les styles ecoutes, et dans ces styles ce qui l'est le moins */
static const struct { const char *name, *jam; } FAM[LF_N] = {
    [LF_POP] = {"Pop", "pop"}, [LF_ROCK] = {"Rock", "rock"}, [LF_ELECTRO] = {N_("Électro"), "electronic"}, [LF_HIPHOP] = {"Hip-hop / Rap", "hiphop"}, [LF_RNB] = {"R&B / Soul", "soul"},
    [LF_INDIE] = {N_("Indé"), "indie"}, [LF_DANCE] = {"Dance", "dance"}, [LF_JAZZ] = {"Jazz", "jazz"}, [LF_BLUES] = {"Blues", "blues"}, [LF_CLASSICAL] = {N_("Classique"), "classical"},
    [LF_AMBIENT] = {"Ambient", "ambient"}, [LF_CHILL] = {"Chill", "chillout"}, [LF_FOLK] = {"Folk", "folk"}, [LF_FUNK] = {"Funk", "funk"}, [LF_REGGAE] = {"Reggae", "reggae"},
    [LF_METAL] = {"Metal", "metal"}, [LF_PUNK] = {"Punk", "punk"}, [LF_COUNTRY] = {"Country", "country"}, [LF_LATIN] = {N_("Latino"), "latin"}, [LF_WORLD] = {N_("Musiques du monde"), "world"},
    [LF_SOUNDTRACK] = {N_("Bandes originales"), "soundtrack"},
};
enum { SG_GENRES, SG_SONGS, SG_JAM, SG_DONE };
#define SG_TAGS 48
#define SG_CHIPS 8
static struct {
    lib_t *of;                                                   /* bibliotheque de la carte au moment du tirage */
    int on, step, k, ng, filter, total, x, wide;                       /* filter : famille choisie, -1 toutes ; x : defilement des styles */
    uint32_t t0;
    char gen[3][JM_SEARCH_MAX + 1];
    float wf[LF_N];                                              /* gout : poids des familles (1 : la plus ecoutee) et des styles precis */
    struct { char t[28]; float w; } tag[SG_TAGS]; int ntag;
    int fam[SG_CHIPS], nfam;
    bag_t card, srv, jam;
    cand_t *row; int n;
    uint32_t seen[64]; int nseen;                                /* artistes du tirage precedent : ils passent apres les autres */
} sg = {.filter = -1};
static void sg_seed(void)                                        /* base encore maigre : l'historique du R3 donne une premiere idee */
{
    if (!ls_fresh() || ls_total() >= 30) return;
    int *h = NULL, n = lib ? rec_resolve(lib, &h) : 0;
    for (int i = 0; h && i < n; i++) {
        sty_t s;
        char g[200] = "";
        sty_track(&s, lib, h[i]);
        for (int k = 0; k < s.n; k++) snprintf(g + strlen(g), sizeof g - strlen(g), "%s%s", k ? ", " : "", s.t[k]);
        ls_seed(who_of(lib, &lib->tr[h[i]]), LS(lib, lib->tr[h[i]].title), g);
    }
    free(h);
}
static void sg_taste(void)
{
    const ls_art_t *a;
    int n = ls_artists(&a);
    float top = 0, ttop = 0;
    memset(sg.wf, 0, sizeof sg.wf);
    sg.ntag = sg.nfam = 0;
    for (int i = 0; i < n; i++) {
        sty_t s;
        memset(&s, 0, sizeof s);
        if (a[i].styles) sty_add(&s, a[i].styles); else sty_mb(&s, a[i].name);
        float w = sqrtf(a[i].w);                                 /* deux artistes en boucle ne doivent pas ecraser le reste */
        for (int f = 0; f < LF_N; f++) if (s.fam >> f & 1) sg.wf[f] += w / (float)__builtin_popcount(s.fam);
        for (int k = 0; k < s.n; k++) {
            int at = 0;
            while (at < sg.ntag && strcmp(sg.tag[at].t, s.t[k])) at++;
            if (at == SG_TAGS) continue;
            if (at == sg.ntag) { memcpy(sg.tag[at].t, s.t[k], sizeof sg.tag[at].t); sg.tag[at].w = 0; sg.ntag++; }
            sg.tag[at].w += w;
        }
    }
    for (int f = 0; f < LF_N; f++) if (sg.wf[f] > top) top = sg.wf[f];
    for (int k = 0; k < sg.ntag; k++) if (sg.tag[k].w > ttop) ttop = sg.tag[k].w;
    for (int f = 0; f < LF_N; f++) sg.wf[f] = top > 0 ? sg.wf[f] / top : 0.5f;        /* rien d'ecoute : tout se vaut */
    for (int k = 0; k < sg.ntag; k++) sg.tag[k].w /= ttop;
    for (int k = 0; top > 0 && k < SG_CHIPS; k++) {
        int best = -1;
        for (int f = 0; f < LF_N; f++) {
            int in = 0;
            for (int j = 0; j < sg.nfam; j++) in |= sg.fam[j] == f;
            if (!in && sg.wf[f] > 0.04f && (best < 0 || sg.wf[f] > sg.wf[best])) best = f;
        }
        if (best < 0) break;
        sg.fam[sg.nfam++] = best;
    }
}
static float sg_like(const sty_t *s)                             /* a quel point ces styles sont ceux que l'on ecoute */
{
    if (sg.filter >= 0 && !(s->fam >> sg.filter & 1)) return 0;
    float v = 0, t = 0;
    for (int f = 0; f < LF_N; f++) if (s->fam >> f & 1) v += sg.wf[f];
    if (s->fam) v /= (float)__builtin_popcount(s->fam);
    for (int i = 0; i < s->n; i++) for (int k = 0; k < sg.ntag; k++) if (!strcmp(s->t[i], sg.tag[k].t)) t += sg.tag[k].w;
    return v + 0.4f * (t > 2 ? 2 : t) + (sg.filter >= 0 ? 0.3f : 0);
}
static char sg_last[96];                                         /* a vider avant chaque parcours : la base peut avoir bouge */
static float sg_new(const char *who, const char *title)          /* un tirage, qui baisse vite avec les ecoutes de l'artiste */
{
    static const ls_art_t *a;                                    /* les titres d'un artiste se suivent : cherche une seule fois */
    if (!sg_last[0] || strncmp(sg_last, who, sizeof sg_last - 1)) { snprintf(sg_last, sizeof sg_last, "%s", who); a = who[0] ? ls_artist(who) : NULL; }
    float v = (0.3f + 1.4f * rnd()) / ((1 + (a ? a->w : 0)) * (1 + 0.5f * (float)ls_track_n(who, title)));
    if (sg.nseen) { uint32_t k = ls_key(who); for (int i = 0; i < sg.nseen; i++) if (sg.seen[i] == k) return v * 0.3f; }
    return v;
}
static float sg_card(const sty_t *s, const track_t *t, const char *who)
{
    if (cur.path[0] && !strcmp(cur.path, LS(lib, t->path))) return 0;
    float v = sg_like(s);
    if (sg.filter < 0 && ((!s->fam && !s->n) || sg.wide) && v < 0.1f) v = 0.1f;       /* fichier sans genre : propose apres les autres, jamais oublie */
    return v < 0.08f ? 0 : v * sg_new(who, LS(lib, t->title));
}
static float sg_genre(const sty_t *s) { return sg_like(s) * (0.5f + rnd()); }
static void sg_mark(bag_t *b, const jpage_t *p, int jam)
{
    sg_last[0] = 0;
    for (int k = 0; p->lib && k < p->n; k++) {
        const track_t *t = &p->lib->tr[p->idx[k]];
        const char *w = who_of(p->lib, t);
        sty_t s;
        sty_track(&s, p->lib, p->idx[k]);
        float v = jam ? 1 : sg_like(&s);
        if (v <= 0) continue;
        cand_t *c = bag_add(b, p->lib, p->idx[k]);
        if (!c) return;
        cand_set(c, &s, ls_key(w), v * sg_new(w, LS(p->lib, t->title)) / (1 + 0.2f * (float)(jam ? 0 : t->size > 50 ? 50 : t->size)), sg.filter);
    }
}
static void sg_rows(int keep)                                    /* keep : la liste a ete parcourue, les nouveautes vont a la fin */
{
    int max = sg.card.n + sg.srv.n + sg.jam.n;
    cand_t *v = malloc(sizeof *v * (size_t)(max + 1));
    if (!v) return;
    const bag_t *b[3] = {&sg.card, &sg.srv, &sg.jam};
    int n = 0;
    if (keep && sg.n) {
        memcpy(v, sg.row, sizeof *v * (size_t)sg.n);
        n = sg.n;
        for (int k = 0; k < 3; k++) for (int i = 0; i < b[k]->n && n < max; i++) {
            int in = 0;
            for (int j = 0; j < sg.n && !in; j++) in = v[j].o.l == b[k]->v[i].o.l && v[j].o.ti == b[k]->v[i].o.ti;
            if (!in) v[n++] = b[k]->v[i];
        }
    } else n = blend(b, 3, v);
    free(sg.row);
    sg.row = v; sg.n = n;
}
static void sg_start(void)
{
    sg.nseen = 0;
    for (int i = 0; i < sg.n && i < (int)(sizeof sg.seen / sizeof *sg.seen); i++) sg.seen[sg.nseen++] = sg.row[i].who;
    bag_free(&sg.card); bag_free(&sg.srv); bag_free(&sg.jam);
    free(sg.row); sg.row = NULL; sg.n = 0;
    sg_seed();
    sg_taste();
    sg.on = 1; sg.of = lib; sg.total = ls_total(); sg.k = sg.ng = 0;
    sg.t0 = lv_tick_get();
    sg.wide = 0; sg_last[0] = 0;
    cands_card(&sg.card, sg.filter, sg_card);
    if (sg.filter < 0 && sg.card.n < 20) { bag_free(&sg.card); sg.wide = 1; cands_card(&sg.card, -1, sg_card); }      /* petite carte : tous les styles */
    bag_pick(&sg.card, 20, 1, NULL, 0);
    sg_rows(0);
    sg.step = nv_usable() ? SG_GENRES : SG_JAM;
    if (sg.step == SG_GENRES) jm_forget(JQ_NV_SONGS);
}
static void sg_reset(void) { sg.on = 0; }                         /* sources ou bibliotheque changees : nouveau tirage a la prochaine ouverture */
static void sg_enter(void)                                       /* ouverture de la page : meme liste qu'avant si elle est recente */
{
    if (sg.on && sg.of == lib && lv_tick_elaps(sg.t0) < 1800000 && ls_total() < sg.total + 3) return;
    sg.filter = -1; sg.x = 0;
    sg_start();
}
static int sg_view(const model_t *m) { return m->kind == M_MB_PAGE && m->arg == MB_SUGG; }
static void sg_tick(void)
{
    model_t *m = &stk[depth];
    const jpage_t *p;
    if (!sg.on || sg.step == SG_DONE || mix.wait || !sg_view(m) || lv_screen_active() != scr_lib || lv_obj_is_scrolling(vl.obj)) return;
    int was = sg.srv.n + sg.jam.n;
    if (sg.step == SG_GENRES) {
        if (!(p = nv_page(JQ_NV_GENRES, ""))) return;
        sg.ng = p->state == JS_OK ? genres_pick(p, sg_genre, sg.gen, 3) : 0;
        sg.step = sg.ng ? SG_SONGS : SG_JAM;
        return;
    }
    if (sg.step == SG_SONGS) {
        if (!(p = nv_page(JQ_NV_SONGS, sg.gen[sg.k]))) return;
        if (p->state == JS_OK) sg_mark(&sg.srv, p, 0); else sg.k = sg.ng;
        if (++sg.k < sg.ng) return;                              /* les trois genres ensemble : un seul changement a l'ecran */
        bag_pick(&sg.srv, 20, 1, sg.card.v, sg.card.n);
        sg.step = SG_JAM;
    } else if (sg.step == SG_JAM) {
        int f = sg.filter;
        if (!src_use(SRC_JAM)) { sg.step = SG_DONE; jm_message(); return; }
        if (f < 0) f = sg.nfam ? sg.fam[sg.t0 / 1000 % (uint32_t)(sg.nfam < 3 ? sg.nfam : 3)] : LF_POP;      /* un des trois styles preferes, le meme jusqu'au bout */
        if (!(p = nv_page(JQ_GENRE, FAM[f].jam))) return;
        if (p->state == JS_OK) { sg_mark(&sg.jam, p, 1); bag_pick(&sg.jam, 8, 1, NULL, 0); }
        sg.step = SG_DONE;
    }
    if (sg.srv.n + sg.jam.n == was) { if (!sg.n) jm_message(); return; }
    m->scroll = lv_obj_get_scroll_y(vl.obj);
    sg_rows(m->scroll > 8);
    model_show();
}
static int sg_stale(void) { return !sg.on || sg.of != lib; }
static int sg_n(void) { return sg.n; }
static int sg_wait(void) { return sg.on && sg.step != SG_DONE; }
static const cand_t *sg_row(int i) { return i >= 0 && i < sg.n ? &sg.row[i] : NULL; }
static int sg_head(void)                                         /* styles ecoutes, et nouveau tirage */
{
    int x = 0;
    lv_obj_t *row = hd_chips(SW - 24 - (sg.n ? 94 : 48));
    for (int k = -1; k < sg.nfam; k++) {
        int f = k < 0 ? -1 : sg.fam[k];
        lv_obj_t *c = hd_chip(row, &x, k < 0 ? tr("Tout") : tr(FAM[f].name), 0, HD_SUG0 + f + 1);
        if (f == sg.filter) { theme_fill(c, F_ACC, 0); theme_text(lv_obj_get_child(c, 0), T_ON); }
    }
    lv_obj_update_layout(row);
    lv_obj_scroll_to_x(row, sg.x, LV_ANIM_OFF);
    hd_round(SW - 12 - 40, 0, BI_REFRESH, HD_SUGR, 0);
    if (sg.n) hd_tap(play_all_btn(mb_hd, SW - 12 - 86, 0), HD_SUGP);
    return 40 + 6;
}
static void sg_play(int i);
static void sg_head_do(int a)
{
    if (a == HD_SUGP) { if (sg.n) { sg_play(0); toast_n(TN_PLAY, sg.n); } return; }
    lv_obj_t *row = lv_obj_get_child(mb_hd, 0);
    if (row) sg.x = lv_obj_get_scroll_x(row);
    if (a != HD_SUGR) sg.filter = a - HD_SUG0 - 1;
    sg_start();
    stk[depth].scroll = 0;
    model_show();
}
static void sg_fill(vlist_t *v, int slot, int i)
{
    const cand_t *c = sg_row(i);
    if (!c) return;
    const track_t *t = &c->o.l->tr[c->o.ti];
    const char *path = LS(c->o.l, t->path);
    char b[200];
    snprintf(b, sizeof b, "%s%s%s", nm(LS(c->o.l, t->artist)), c->t[0] ? " · " : "", c->t);
    row_set(v->row[slot], LS(c->o.l, t->title), b, "", cur.path[0] && !strcmp(cur.path, path));
    row_mark(v, slot, path[0] == '/' ? BI_CARD : path[0] == 'n' ? BI_NAVI : BI_SITE, MARK_X);
}
static int sg_thumb(int i, const char **p, const char **al, const char **ar)
{
    const cand_t *c = sg_row(i);
    return c ? tr_thumb(c->o.l, &c->o.l->tr[c->o.ti], p, al, ar) : 0;
}
static void sg_play(int i)
{
    int *idx = NULL;
    lib_t *l = sg.n ? cands_lib(sg.row, sg.n, &idx) : NULL;
    if (!l) return;
    jm_hint_set(NULL, "", "");
    audio_play_queue(l, idx, sg.n, i);
    lib_unref(l);
    free(idx);
}
static void sg_act(int i, int which)
{
    const cand_t *c = sg_row(i);
    if (!c) return;
    if (which == RA_HOLD) { own_sheet(c->o); return; }
    audio_queue_add(c->o.l, &c->o.ti, 1, 0);
    toast_n(TN_END, 1);
}
