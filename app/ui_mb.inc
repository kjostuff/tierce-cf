/* ui_mb.inc : fiches d'artistes et d'albums (inclus par ui.c, avant ui_jm.inc) : memes listes que la Bibliotheque.
 * Les donnees viennent de mb.c. Un lien (site, Bandcamp...) s'ouvre sur le telephone, par un QR code.
 * En-tete de page (texte, genres, liens ; pochette d'un album) : il defile avec la liste (vlist_t.y0). */

static int mb_view(int kind) { return kind == M_MB_PAGE; }
static const char *mb_key(const model_t *m) { return m->jtag[0] ? m->jtag : m->title; }      /* identifiant, sinon le nom */
/* ui_sg.inc */
static void mix_tick(void);
static void sg_tick(void);
static int sg_view(const model_t *m);
static int sg_stale(void);
static int sg_n(void);
static int sg_wait(void);
static void sg_start(void);
static int sg_head(void);
static void sg_head_do(int a);
static void sg_play(int i);
static void sg_act(int i, int which);
static void sg_fill(vlist_t *v, int slot, int i);
static int sg_thumb(int i, const char **p, const char **al, const char **ar);
static mbpage_t *mb_cur(void) { return mb_view(stk[depth].kind) ? mb_peek(stk[depth].arg, mb_key(&stk[depth])) : NULL; }

static void mb_push(int kind, const char *id, const char *title, const char *album, int net)      /* net : le service peut etre interroge */
{
    if (!stk_room()) return;
    stk[depth].scroll = lv_obj_get_scroll_y(vl.obj);
    if (depth == 0) tab_scroll[0] = stk[0].scroll;
    depth++;
    model_t *m = &stk[depth];
    memset(m, 0, sizeof *m);
    m->kind = M_MB_PAGE; m->arg = kind; m->jid = (uint32_t)net;
    snprintf(m->jtag, sizeof m->jtag, "%s", id);
    snprintf(m->title, sizeof m->title, "%s", title);
    snprintf(m->oid, sizeof m->oid, "%s", album);               /* l'album aide a departager les homonymes */
    model_show();
}
/* ouvre la fiche d'un artiste, d'ou que l'on soit ; le retour ramene a l'ecran de depart */
static void mb_open(const char *artist0, const char *album0)
{
    char artist[96], album[96];
    snprintf(artist, sizeof artist, "%s", artist0);             /* copies : la source peut etre liberee */
    snprintf(album, sizeof album, "%s", album0);
    if (!artist[0]) { ui_toast(tr("Artiste inconnu")); return; }
    lv_obj_t *from = lv_screen_active();
    if (from != scr_lib) go(scr_lib);
    if (!stk_room()) set_root(0);
    if (from != scr_lib) { mb_ret = from; mb_depth = depth + 1; }
    mb_push(MB_FIND, "", artist, album, 1);
}
/* artiste de la bibliotheque : sa page, remplie si sa fiche est gardee ; rien n'est demande au service */
static void artist_open(int ri)
{
    const art_t *a = &lib->arts[ri];
    const char *n = LS(lib, a->name);
    if (!n[0]) { push(M_ALBUMS_OF, ri, nm(n)); return; }
    char t[96], al[96];
    snprintf(t, sizeof t, "%s", n);
    snprintf(al, sizeof al, "%s", a->na ? LS(lib, lib->albs[a->a0].name) : "");
    mb_push(MB_FIND, "", t, al, 0);
}
static int is_various(const char *n)                             /* « artiste » des compilations : pas de fiche */
{
    static const char *const V[] = {"Various Artists", "Various", "VA", "V.A.", "Artistes divers", "Divers", "Divers artistes", "[unknown]", "Unknown", "Unknown Artist", "Artiste inconnu"};
    for (unsigned k = 0; k < sizeof V / sizeof *V; k++) if (!fold_cmp(n, V[k])) return 1;
    return !n[0];
}
static void mb_sel_set(const char *artist, const char *album)
{
    snprintf(mb_sel.artist, sizeof mb_sel.artist, "%s", artist);
    snprintf(mb_sel.album, sizeof mb_sel.album, "%s", album);
}
static gc_t mb_cell(void) { return (gc_t){"i", tr("Fiche artiste"), S_MB, 0, !mb_sel.artist[0]}; }
static void np_mb_refresh(void) { vis(n_info, cur.radio ? like_artist()[0] : cur.artist[0]); }
static void np_mb(void)                                          /* toucher le nom de l'artiste sur l'ecran de lecture */
{
    if (cur.radio) { if (like_artist()[0]) mb_open(like_artist(), ""); }
    else if (cur.artist[0]) mb_open(cur.artist, !strncmp(cur.path, "au:", 3) ? "" : cur.album);      /* Audius : « album » porte le genre */
}

/* 2 : meme titre d'album ; 1 : le notre porte en plus une mention d'edition (« (Vinyl) », « [Deluxe] ») ; 0 : autre disque.
 * Jamais dans l'autre sens : « (Drumless Edition) » sur une fiche designe un disque a part. */
static void plain(const char *s, char *o, size_t n)              /* ponctuation typographique ramenee a celle du clavier */
{
    size_t k = 0;
    for (; *s && k + 4 < n; s++) {
        if ((unsigned char)s[0] == 0xE2 && (unsigned char)s[1] == 0x80 && s[2]) {
            unsigned char c = (unsigned char)s[2];
            const char *r = c == 0x98 || c == 0x99 ? "'" : c == 0x9C || c == 0x9D ? "\"" : c == 0x90 || c == 0x91 || c == 0x93 ? "-" : c == 0xA6 ? "..." : NULL;
            if (r) { while (*r) o[k++] = *r++; s += 2; continue; }
        }
        o[k++] = *s;
    }
    o[k] = 0;
}
static int same_album(const char *mine0, const char *title0)
{
    char mine[128], title[128];
    plain(mine0, mine, sizeof mine);
    plain(title0, title, sizeof title);
    static const char *const NOT[] = {"live", "remix", "demo", "instrumental", "karaoke", "acoustic", "unplugged", "drumless"};
    char x[128];
    if (!fold_cmp(mine, title)) return 2;
    snprintf(x, sizeof x, "%s", mine);
    char *c = strstr(x, " ("), *d = strstr(x, " [");
    if (!c || (d && d < c)) c = d;
    if (!c || c == x) return 0;
    for (unsigned i = 0; i < sizeof NOT / sizeof *NOT; i++) if (strcasestr(c, NOT[i])) return 0;
    *c = 0;
    return !fold_cmp(x, title);
}
/* album de la carte qui porte ce nom, ou -1 ; alt : nom demande (« Kondo Koji » pour 近藤浩治) */
static int mb_local(const char *artist, const char *alt, const char *title)
{
    int best = 0, at = -1;
    for (int i = 0; lib && i < lib->nalbs && best < 2; i++) {
        const char *who = LS(lib, lib->albs[i].artist);
        if (fold_cmp(who, artist) && fold_cmp(who, alt)) continue;
        int k = same_album(LS(lib, lib->albs[i].name), title);
        if (k > best) { best = k; at = i; }
    }
    return at;
}
static int mb_album_local(const mbpage_t *p) { return p && p->kind == MB_ALBUM && p->n ? mb_local(p->artist, stk[depth - 1].title, stk[depth].title) : -1; }
static int mb_row_h(const model_t *m) { return !mb_view(m->kind) ? 0 : m->arg == MB_ALBUM ? 0 : m->arg == MB_TAGS || m->arg == MB_SUGG ? 56 : 64; }
static int mb_artist_page(const model_t *m) { return mb_view(m->kind) && (m->arg == MB_FIND || m->arg == MB_ARTIST); }

/* ---- tags des fiches gardees : relus quand une fiche arrive ou que la bibliotheque change */
typedef struct { char name[32]; int n, art; } tag_t;             /* art : un de ses artistes, pour la vignette */
static struct { tag_t *t; int n; short *of; lib_t *lib; unsigned rev, gen; int have, want; } tg;      /* of : quatre tags par artiste, ou -1 ; have/want : fiches gardees / artistes */
static int by_tag(const void *a, const void *b)
{
    const tag_t *x = &tg.t[*(const short *)a], *y = &tg.t[*(const short *)b];
    return x->n != y->n ? y->n - x->n : strcmp(x->name, y->name);
}
static short *tg_order;
static void tags_load(void)
{
    unsigned rev = mb_rev();
    if (tg.lib == lib && tg.gen == lib_gen && tg.rev == rev) return;
    free(tg.t); free(tg.of); free(tg_order);
    tg_order = NULL;
    memset(&tg, 0, sizeof tg);
    tg.lib = lib; tg.rev = rev; tg.gen = lib_gen;
    int na = lib ? lib->narts : 0, cap = 0;
    if (!na || !(tg.of = malloc(sizeof(short) * 4 * (size_t)na))) return;
    for (int i = 0; i < na * 4; i++) tg.of[i] = -1;
    for (int i = 0; i < na; i++) {
        const char *nm0 = LS(lib, lib->arts[i].name);
        char g[4][32];
        if (is_various(nm0)) continue;
        tg.want++;
        if (!mb_stored(nm0)) continue;
        tg.have++;
        int k = mb_genres_of(nm0, g);
        for (int j = 0; j < k; j++) {
            int at = 0;
            while (at < tg.n && strcmp(tg.t[at].name, g[j])) at++;
            if (at == tg.n) {
                if (tg.n == cap) {
                    tag_t *v = tg.n < 4000 ? realloc(tg.t, sizeof *v * (size_t)(cap + 64)) : NULL;
                    if (!v) break;
                    tg.t = v; cap += 64;
                }
                memset(&tg.t[at], 0, sizeof tg.t[at]);
                snprintf(tg.t[at].name, sizeof tg.t[at].name, "%s", g[j]);
                tg.t[at].art = i;
                tg.n++;
            }
            tg.t[at].n++;
            tg.of[i * 4 + j] = (short)at;
        }
    }
    if (tg.n && (tg_order = malloc(sizeof(short) * (size_t)tg.n))) {
        for (int i = 0; i < tg.n; i++) tg_order[i] = (short)i;
        qsort(tg_order, (size_t)tg.n, sizeof *tg_order, by_tag);
        unsigned char *use = calloc((size_t)na, 1);              /* une vignette differente par tag, tant qu'il reste des artistes */
        for (int k = 0; use && k < tg.n; k++) {
            tag_t *t = &tg.t[tg_order[k]];
            for (int i = 0; i < na; i++) {
                int has = 0;
                for (int j = 0; j < 4; j++) has |= tg.of[i * 4 + j] == tg_order[k];
                if (has && use[i] < use[t->art]) t->art = i;
            }
            if (use[t->art] < 255) use[t->art]++;
        }
        free(use);
    }
}
static int art_has_tag(int ri, const char *name)
{
    for (int k = 0; k < 4; k++) { int t = tg.of ? tg.of[ri * 4 + k] : -1; if (t >= 0 && !strcasecmp(tg.t[t].name, name)) return 1; }
    return 0;
}
static void mb_scan_all(int force)                               /* recupere les fiches des artistes de la bibliotheque */
{
    size_t l = 1;
    int n = 0;
    if (!lib) return;
    for (int i = 0; i < lib->narts; i++) l += strlen(LS(lib, lib->arts[i].name)) + 98;
    char *v = malloc(l), *w = v;
    for (int i = 0; v && i < lib->narts; i++) {
        const art_t *a = &lib->arts[i];
        const char *who = LS(lib, a->name);
        if (is_various(who) || strpbrk(who, "\t\n") || (!force && mb_stored(who))) continue;
        w += sprintf(w, "%s\t%.90s", who, a->na ? LS(lib, lib->albs[a->a0].name) : "") + 1;
        n++;
    }
    if (n) { mb_scan_start(v, n); ui_toast(trc(n, "%d fiche à récupérer", "%d fiches à récupérer")); }
    else free(v);
}
/* « essai dans 4 s », apres un refus du service ; 0 : rien a dire */
static int mb_again(const mbpage_t *p, char *o, size_t n)
{
    int s, why = mb_retrying(p, &s);
    if (!why) o[0] = 0;
    else if (s) snprintf(o, n, tr("essai dans %d s"), s);
    else snprintf(o, n, "%s", tr("nouvel essai…"));
    return why;
}
static void mb_scan_ask(void)                                    /* ligne des Reglages */
{
    int d, t;
    char b[64];
    cx_clear();
    if (mb_scan_state(&d, &t)) {
        gc_t it[1] = {{IC_RM, tr("Arrêter"), S_MB_STOP, 1, 0}};
        snprintf(b, sizeof b, tr("%d sur %d"), d, t);
        sheet_open(tr("Fiches artistes"), b, it, 1);
        return;
    }
    tags_load();
    if (!tg.want) return;
    if (tg.have < tg.want) { mb_scan_all(0); return; }
    static char rf[3] = {3, 'A' + BI_REFRESH, 0};
    gc_t it[1] = {{rf, tr("Rafraîchir"), S_MB_FORCE, 0, 0}};
    snprintf(b, sizeof b, tr("%d sur %d"), tg.have, tg.want);
    sheet_open(tr("Fiches artistes"), b, it, 1);
}
static void mb_scan_text(char *o, size_t n)
{
    int d, t;
    if (mb_scan_state(&d, &t)) {
        char a[64];
        snprintf(o, n, tr("En cours : %d sur %d"), d, t);
        if (mb_again(NULL, a, sizeof a)) { size_t l = strlen(o); snprintf(o + l, n - l, " · %s", a); }
        return;
    }
    tags_load();
    snprintf(o, n, tr("%d sur %d"), tg.have, tg.want);
}
static void mb_fill_ask(void)                                    /* toucher une fiche vide */
{
    static char one[3] = {3, 'A' + BI_REFRESH, 0}, all[3] = {3, 'A' + BI_OTHERS, 0};
    int d, t;
    if (mb_scan_state(&d, &t)) { mb_scan_ask(); return; }
    tags_load();
    gc_t it[2] = {{one, tr("Cet artiste"), S_MB_ONE, 0, 0}, {all, tr("Tous"), S_MB_ALL, 0, 0}};
    char b[64];
    snprintf(b, sizeof b, tr("%d sur %d"), tg.have, tg.want);
    cx_clear();
    sheet_open(tr("Récupérer la fiche"), b, it, 2);
}
static void mb_fill_act(int id)
{
    model_t *m = &stk[depth];
    if (id == S_MB_STOP) mb_scan_stop();
    else if (id == S_MB_ONE) { if (mb_artist_page(m)) { m->jid = 1; mb_retry(m->arg, mb_key(m), m->oid); model_show(); } }
    else mb_scan_all(id == S_MB_FORCE);
}

/* ---- albums de l'artiste affiche qui sont sur le serveur Navidrome : liste des artistes (gardee une heure), puis ses albums */
typedef struct { char name[96], img[128], sid[44]; short nt, year; } nalb_t;
static struct { char *s; int n; uint32_t t0; unsigned rev; } nl;               /* « nom\0identifiant\0 »... */
static struct { char key[96], sid[44]; int step, bad, n, asked; uint32_t t0; unsigned rev; nalb_t *v; } na;        /* step : 0 chercher l'artiste, 1 lire ses albums, 2 fini */
static int same_name(const char *who, const char *a);
static void na_reset(void) { free(na.v); memset(&na, 0, sizeof na); }
static void na_forget(void) { na_reset(); free(nl.s); memset(&nl, 0, sizeof nl); jm_forget(JQ_NV_ARTISTS); jm_forget(JQ_NV_ARTIST); }
static const jpage_t *nv_page(int kind, const char *tag)         /* page prete (ou en echec), sinon NULL ; ne chasse pas une autre demande */
{
    jpage_t *p = jm_peek(kind, 0, tag);
    if ((!p || p->state == JS_LOADING) && !jm_busy()) p = jm_page(kind, 0, tag);
    return p && p->state != JS_LOADING ? p : NULL;
}
static int by_year(const void *a, const void *b)
{
    const nalb_t *x = a, *y = b;
    return x->year != y->year ? y->year - x->year : strcasecmp(x->name, y->name);
}
/* artistes du serveur, gardes une heure : 1 prets, 0 pas encore, sinon -JS_* */
static int nl_step(void)
{
    const jpage_t *u = nl.s ? jm_peek(JQ_NV_ARTISTS, 0, "") : NULL;
    if (u && u->state == JS_OK && u->rev != nl.rev) { free(nl.s); memset(&nl, 0, sizeof nl); }      /* la liste a ete mise a jour */
    if (nl.s && lv_tick_elaps(nl.t0) > 3600000) { free(nl.s); memset(&nl, 0, sizeof nl); jm_forget(JQ_NV_ARTISTS); }
    if (nl.s) return 1;
    const jpage_t *r = nv_page(JQ_NV_ARTISTS, "");
    if (!r) return 0;
    if (r->state != JS_OK) return -r->state;
    size_t l = 1;
    for (int i = 0; i < r->n; i++) l += strlen(r->it[i].name) + strlen(r->it[i].sid) + 2;
    char *w = nl.s = malloc(l);
    if (!w) return -JS_ERR;
    for (int i = 0; i < r->n; i++) { w = stpcpy(w, r->it[i].name) + 1; w = stpcpy(w, r->it[i].sid) + 1; }
    nl.n = r->n; nl.t0 = lv_tick_get(); nl.rev = r->rev;
    return 1;
}
static const char *nl_find(const char *name, const char *alt)    /* identifiant d'un artiste du serveur, ou NULL ; alt : autre ecriture, a defaut */
{
    const char *w = nl.s, *r = NULL;
    for (int i = 0; i < nl.n; i++) {
        const char *id = w + strlen(w) + 1;
        if (!fold_cmp(w, name)) return id;
        if (alt[0] && !r && !fold_cmp(w, alt)) r = id;
        w = id + strlen(id) + 1;
    }
    return r;
}
static int na_step(void)                                         /* 1 : des albums viennent d'arriver */
{
    const model_t *m = &stk[depth];
    const jpage_t *r;
    if (!mb_artist_page(m) || !src_use(SRC_NV) || is_various(m->title)) { if (na.key[0]) na_reset(); return 0; }
    if (strcmp(na.key, m->title)) { na_reset(); snprintf(na.key, sizeof na.key, "%s", m->title); }
    if (na.step == 2) {
        if (!na.bad) {                                           /* affiche d'apres la carte, puis le serveur a repondu autre chose */
            const jpage_t *u = na.sid[0] ? jm_peek(JQ_NV_ARTIST, 0, na.sid) : jm_peek(JQ_NV_ARTISTS, 0, "");
            if (!u || u->state != JS_OK || u->rev == na.rev) return 0;
            na.step = na.sid[0] ? 1 : 0;                         /* na.v reste valable jusqu'au remplacement : des lignes affichees y renvoient */
        } else {
            if (lv_tick_elaps(na.t0) < 20000) return 0;
            na_forget();                                         /* serveur muet : nouvel essai */
            snprintf(na.key, sizeof na.key, "%s", m->title);
        }
    }
    if (!na.step) {
        int k = nl_step();
        if (!k) return 0;
        if (k < 0) goto bad;
        mbpage_t *p = mb_cur();
        const char *id = nl_find(m->title, p && p->isartist ? p->artist : "");
        if (id) snprintf(na.sid, sizeof na.sid, "%s", id);
        na.step = na.sid[0] ? 1 : 2;
        na.rev = nl.rev;
        if (na.sid[0]) jm_touch(JQ_NV_ARTIST, 0, na.sid);
        else {                                                   /* peut-etre ajoute depuis : une seule demande par fiche (la reponse du serveur varie d'une fois a l'autre) */
            if (!na.asked) { na.asked = 1; jm_touch(JQ_NV_ARTISTS, 0, ""); }
            return 0;
        }
    }
    if (!(r = nv_page(JQ_NV_ARTIST, na.sid))) return 0;
    if (r->state != JS_OK) goto bad;
    nalb_t *v = malloc(sizeof *v * (size_t)(r->n + 1));
    if (!v) return 0;
    int had = na.n;
    free(na.v);
    na.v = v; na.n = 0; na.step = 2; na.rev = r->rev;
    for (int i = 0; i < r->n; i++) {
        const jitem_t *it = &r->it[i];
        nalb_t *a = &na.v[na.n];
        mbpage_t *p = mb_cur();
        char who[72];
        snprintf(who, sizeof who, "%s", it->sub);
        char *e = strstr(who, " · ");
        if (e) *e = 0;
        if (!same_name(who, m->title) && !(p && same_name(who, p->artist))) continue;      /* simple participation */
        memcpy(a->name, it->name, sizeof a->name); memcpy(a->img, it->img, sizeof a->img); memcpy(a->sid, it->sid, sizeof a->sid);
        a->nt = it->nt; a->year = it->year;
        na.n++;
    }
    qsort(na.v, (size_t)na.n, sizeof *na.v, by_year);
    return na.n > 0 || had > 0;
bad:
    na.step = 2; na.bad = 1; na.t0 = lv_tick_get();
    return 0;
}

/* ---- lignes de la page affichee : ce que l'on a (carte) d'abord, puis le reste */
enum { V_ALB, V_ART, V_NV, V_ROW, V_TAG, V_SUG, V_WAIT };
static struct { struct { int kind, i; } *e; int n, cap, nalb, nart, nnv, ntr, nvtr; } av;      /* nnv, nvtr : albums et titres du serveur */
static void av_add(int kind, int i)
{
    if (av.n == av.cap) {
        void *p = realloc(av.e, sizeof *av.e * (size_t)(av.cap + 64));
        if (!p) return;
        av.e = p; av.cap += 64;
    }
    av.e[av.n].kind = kind; av.e[av.n++].i = i;
}
static void av_build(void)
{
    const model_t *m = &stk[depth];
    av.n = av.nalb = av.nart = av.ntr = av.nnv = av.nvtr = 0;
    if (m->arg == MB_SUGG) { if (sg_stale()) sg_start(); for (int i = 0; i < sg_n(); i++) av_add(V_SUG, i); return; }
    if (m->arg == MB_TAGS) { tags_load(); for (int i = 0; tg_order && i < tg.n; i++) av_add(V_TAG, tg_order[i]); return; }
    mbpage_t *p = mb_page(m->arg, mb_key(m), m->oid, (int)m->jid);
    if (m->arg == MB_TAG) {
        tags_load();
        for (int i = 0; lib && i < lib->narts; i++) if (art_has_tag(i, m->title)) { av_add(V_ART, i); av.nart++; av.ntr += lib->arts[i].ntr; }
        for (int i = 0; i < p->n; i++) {
            int in = 0;
            for (int k = 0; k < av.nart && !in; k++) in = !fold_cmp(LS(lib, lib->arts[av.e[k].i].name), p->row[i].a);
            if (!in) av_add(V_ROW, i);
        }
        if (p->state != MS_OK) av_add(V_WAIT, 0);
        return;
    }
    if (mb_artist_page(m))
        for (int i = 0; lib && i < lib->nalbs; i++) {
            const char *who = LS(lib, lib->albs[i].artist);
            if (fold_cmp(who, m->title) && (!p->artist[0] || fold_cmp(who, p->artist))) continue;
            av_add(V_ALB, i);
            av.nalb++; av.ntr += lib->albs[i].nt;
        }
    if (mb_artist_page(m)) {
        na_step();
        for (int i = 0; i < na.n; i++) {                         /* le meme nom sur la carte : sa page ajoute deja les titres du serveur */
            int in = 0;
            for (int k = 0; k < av.nalb && !in; k++) in = same_album(LS(lib, lib->albs[av.e[k].i].name), na.v[i].name) == 2;
            if (!in) { av_add(V_NV, i); av.nnv++; av.nvtr += na.v[i].nt; }
        }
    }
    int own = av.nalb + av.nnv;
    char *hide = p->n ? calloc(1, (size_t)p->n) : NULL;
    for (int k = 0; hide && p->isartist && k < own; k++) {       /* « 1989 (Taylor's Version) » ne cache « 1989 » que si le service n'a pas mieux */
        const char *mine = av.e[k].kind == V_ALB ? LS(lib, lib->albs[av.e[k].i].name) : na.v[av.e[k].i].name;
        int best = 0;
        for (int i = 0; i < p->n; i++) { int e = same_album(mine, p->row[i].a); if (e > best) best = e; }
        for (int i = 0; best && i < p->n; i++) if (same_album(mine, p->row[i].a) == best) hide[i] = 1;
    }
    for (int i = 0; i < p->n; i++)
        if (p->isartist ? !(hide && hide[i]) : !(mb_artist_page(m) && own)) av_add(V_ROW, i);
    free(hide);
}
static const nalb_t *av_nv(int i) { return i >= 0 && i < av.n && av.e[i].kind == V_NV && av.e[i].i < na.n ? &na.v[av.e[i].i] : NULL; }
static int mb_count(void) { return av.n; }
static int av_kind(int i) { return i >= 0 && i < av.n ? av.e[i].kind : V_WAIT; }
static const mbrow_t *av_row(int i)
{
    mbpage_t *p = av_kind(i) == V_ROW ? mb_cur() : NULL;
    return p && av.e[i].i < p->n ? &p->row[av.e[i].i] : NULL;
}
static int mb_own(int i, int *art)                               /* ligne de la bibliotheque : son album ou son artiste ; -1 sinon */
{
    int k = av_kind(i);
    *art = k == V_ART;
    return lib && (k == V_ALB || k == V_ART) ? av.e[i].i : -1;
}
static int mb_rz(int i)
{
    int k = av_kind(i);
    const mbrow_t *r = av_row(i);
    return k == V_ALB || k == V_ART || k == V_NV || k == V_SUG || (r && r->type == MR_TRACK && r->local) ? RZ_PLUS : RZ_NONE;
}
static int mb_playall(const model_t *m) { return m->arg != MB_SUGG && m->arg != MB_ALBUM && av.nalb + av.nart + av.nnv > 0; }      /* celui d'un album est dans son en-tete */
/* ---- titres d'un album que l'on possede : carte d'abord, sinon le meme album sur Navidrome */
static struct { char key[MB_KEY]; int step; char sid[44]; lib_t *lib; int n; } mb_nv;        /* step : 0 chercher, 1 ouvrir l'album, 2 trouve, 3 absent */
static void song_name(const char *s, char *o, size_t n)          /* sans « (feat. ...) », apostrophes droites */
{
    static const char *const CUT[] = {" (feat", " [feat", " (ft.", " feat. ", " ft. ", " (with "};
    size_t k = 0;
    for (; *s && k + 1 < n; s++) {
        if (!strncmp(s, "\xe2\x80\x99", 3)) { o[k++] = '\''; s += 2; }
        else o[k++] = *s;
    }
    o[k] = 0;
    for (unsigned c = 0; c < sizeof CUT / sizeof *CUT; c++) { char *f = strcasestr(o, CUT[c]); if (f && f > o) *f = 0; }
}
static void song_key(const char *s, char *o, size_t n)           /* pour comparer : sans espaces ni ponctuation */
{
    char t[128], *w = t;
    song_name(s, t, sizeof t);
    for (const char *r = t; *r; r++) if ((unsigned char)r[0] == 0xC5 && ((unsigned char)r[1] | 1) == 0x93) { *w++ = 'o'; *w++ = 'e'; r++; }   /* œ */
        else if ((unsigned char)r[0] == 0xC3 && ((unsigned char)r[1] | 0x20) == 0xA6) { *w++ = 'a'; *w++ = 'e'; r++; }                         /* æ */
        else if ((unsigned char)*r >= 0x80 || (*r >= '0' && *r <= '9') || ((*r | 32) >= 'a' && (*r | 32) <= 'z')) *w++ = *r;
    *w = 0;
    if (t[0]) snprintf(o, n, "%s", t); else song_name(s, o, n);  /* « ??? » */
}
static int same_name(const char *who, const char *a)             /* « Daft Punk; Pharrell Williams » : l'artiste principal compte */
{
    char w[96];
    if (!a[0] || !fold_cmp(who, a)) return a[0] != 0;
    snprintf(w, sizeof w, "%s", who);
    static const char *const CUT[] = {";", ", ", " & ", " feat", " · "};
    for (unsigned c = 0; c < sizeof CUT / sizeof *CUT; c++) { char *f = strstr(w, CUT[c]); if (f) *f = 0; }
    return !fold_cmp(w, a);
}
static const char *mb_song(const mbrow_t *r) { const char *t = strstr(r->a, "  "); return t ? t + 2 : r->a; }      /* apres « 01  » */
static int find_song(lib_t *l, const int *set, int n, const char *title)
{
    char a[128], b[128];
    song_key(title, a, sizeof a);
    for (int i = 0; i < n; i++) {
        song_key(LS(l, l->tr[set[i]].title), b, sizeof b);
        if (!fold_cmp(a, b)) return set[i];
    }
    return -1;
}
/* titre ecrit autrement : meme numero (un seul disque) et meme duree a 3 s pres */
static int same_place(const mbrow_t *r, const track_t *t)
{
    char *e;
    long no = strtol(r->a, &e, 10);
    return no > 0 && *e == ' ' && t->trackno == no && t->disc <= 1 && t->dur_ms && r->ms && t->dur_ms + 3000 > r->ms && r->ms + 3000 > t->dur_ms;
}
/* piste possedee pour ce titre : renvoie 1 (carte) ou 2 (Navidrome), 0 sinon ; ai : album de la carte ou -1 ; key : page */
static int mb_have(const mbrow_t *r, const char *artist, const char *alt, int ai, const char *key, lib_t **l, int *ti)
{
    const char *t = mb_song(r);
    if (ai >= 0 && (*ti = find_song(lib, lib->alb_tracks + lib->albs[ai].t0, lib->albs[ai].nt, t)) >= 0) { *l = lib; return 1; }
    for (int k = 0; lib && k < lib->ntr; k++) {                   /* titre isole : meme artiste, et meme duree (sinon autre version) */
        const track_t *x = &lib->tr[k];
        const char *who = LS(lib, x->artist);
        if (r->ms && x->dur_ms && (r->ms > x->dur_ms ? r->ms - x->dur_ms : x->dur_ms - r->ms) > 6000) continue;
        if (!same_name(who, artist) && !same_name(who, alt)) continue;
        if (find_song(lib, &k, 1, t) >= 0) { *l = lib; *ti = k; return 1; }
    }
    if (mb_nv.step != 2 || strcmp(mb_nv.key, key)) return 0;
    for (int k = 0; k < mb_nv.n; k++) if (find_song(mb_nv.lib, &k, 1, t) >= 0) { *l = mb_nv.lib; *ti = k; return 2; }
    for (int k = 0; k < mb_nv.n; k++) if (same_place(r, &mb_nv.lib->tr[k])) { *l = mb_nv.lib; *ti = k; return 2; }
    return 0;
}
typedef struct { lib_t *l; int ti; } own_t;                      /* l NULL : pas possede */
/* joue une liste depuis la ligne i ; carte et Navidrome s'enchainent. Les titres d'avant restent en file tant qu'ils viennent
 * sans trou de la meme source (audio_play_queue n'en prend qu'une). Renvoie le nombre de titres. */
static int play_mixed(const own_t *h, int nh, int i)
{
    if (i < 0 || i >= nh || !h[i].l) return 0;
    int *a = malloc(sizeof(int) * (size_t)nh), n = 0, start = 0, total = 0, k = i;
    if (!a) return 0;
    for (int j = i - 1; j >= 0 && (!h[j].l || h[j].l == h[i].l); j--) if (h[j].l) k = j;
    jm_hint_set(NULL, "", "");
    for (lib_t *l = NULL; k <= nh; k++) {
        if (k < nh && !h[k].l) continue;
        if (n && (k == nh || h[k].l != l)) {                     /* fin d'une suite de meme source */
            if (!total) audio_play_queue(l, a, n, start); else audio_queue_add(l, a, n, 0);
            total += n;
            n = 0;
        }
        if (k == nh) break;
        l = h[k].l;
        if (k == i) start = n;
        a[n++] = h[k].ti;
    }
    free(a);
    return total;
}
static int mb_play_from(int i)
{
    mbpage_t *p = mb_cur();
    if (!p || i >= p->n) return 0;
    int ai = mb_album_local(p), n = 0;
    own_t *h = calloc((size_t)p->n, sizeof *h);
    for (int k = 0; h && k < p->n; k++) mb_have(&p->row[k], p->artist, stk[depth - 1].title, ai, p->key, &h[k].l, &h[k].ti);
    if (h) n = play_mixed(h, p->n, i);
    free(h);
    return n;
}
/* « Tout lire » d'un artiste ou d'un tag : la carte, puis les albums du serveur, lus un a un avant de lancer la file.
 * Quitter la page abandonne l'attente. */
static struct { int on, i; uint32_t t0; char key[96]; own_t *h; int n, cap; lib_t *lib; } pa;      /* lib : bibliotheque de la carte au depart */
static void pa_free(void)
{
    for (int k = 0; k < pa.n; k++) if (pa.h[k].l != pa.lib && (!k || pa.h[k].l != pa.h[k - 1].l)) lib_unref(pa.h[k].l);
    free(pa.h);
    memset(&pa, 0, sizeof pa);
}
static int pa_add(lib_t *l, int ti)
{
    if (pa.n == pa.cap) {
        own_t *v = realloc(pa.h, sizeof *v * (size_t)(pa.cap + 256));
        if (!v) return 0;
        pa.h = v; pa.cap += 256;
    }
    pa.h[pa.n++] = (own_t){l, ti};
    return 1;
}
static void pa_tick(void)
{
    if (!pa.on) return;
    if (!mb_artist_page(&stk[depth]) || strcmp(pa.key, na.key) || pa.lib != lib || lv_screen_active() != scr_lib) { pa_free(); return; }
    while (pa.i < na.n) {
        const nalb_t *a = &na.v[pa.i];
        int in = 0;
        for (int k = 0; k < av.n && !in; k++) in = av.e[k].kind == V_NV && av.e[k].i == pa.i;
        if (in && lv_tick_elaps(pa.t0) < 30000) {
            const jpage_t *r = nv_page(JQ_NV_ALBUM, a->sid);
            if (!r) return;
            if (r->state == JS_OK && r->lib && r->n) {
                int was = pa.n;
                for (int k = 0; k < r->n; k++) if (!pa_add(r->lib, r->idx[k])) break;
                if (pa.n > was) lib_ref(r->lib);
            }
        }
        pa.i++;
    }
    int n = play_mixed(pa.h, pa.n, 0);
    if (n) toast_n(TN_PLAY, n); else ui_toast(tr("Navidrome ne répond pas"));
    pa_free();
}
static void pa_start(void)
{
    if (pa.on) return;
    pa.lib = lib;
    for (int i = 0; i < av.nalb + av.nart; i++) {
        int art, x = mb_own(i, &art), c = 0;
        int *t = x < 0 ? NULL : art ? collect_artist(x, &c) : collect_album(x, &c);
        for (int j = 0; t && j < c; j++) pa_add(lib, t[j]);
        free(t);
    }
    if (av.nnv) {
        pa.on = 1; pa.t0 = lv_tick_get();
        snprintf(pa.key, sizeof pa.key, "%s", na.key);
        ui_toast(tr("Un instant…"));
        return;
    }
    int n = play_mixed(pa.h, pa.n, 0);
    if (n) toast_n(TN_PLAY, n);
    pa_free();
}
static void mb_play_all(void)
{
    mbpage_t *p = mb_cur();
    int i = 0;
    if (stk[depth].arg != MB_ALBUM) { pa_start(); return; }
    while (p && i < p->n && !p->row[i].local) i++;
    int n = mb_play_from(i);
    if (n) toast_n(TN_PLAY, n);
}
/* cet album est-il sur le serveur ? une recherche, puis la liste de ses titres. Renvoie 1 quand elle vient d'arriver */
static int mb_nv_find(const char *key, const char *title, const char *artist, const char *alt, int skip)
{
    if (!src_use(SRC_NV)) return 0;
    if (strcmp(mb_nv.key, key)) {
        if (mb_nv.lib) lib_unref(mb_nv.lib);
        memset(&mb_nv, 0, sizeof mb_nv);
        snprintf(mb_nv.key, sizeof mb_nv.key, "%s", key);
        if (skip) mb_nv.step = 3;
    }
    if (mb_nv.step >= 2) return 0;
    char q[JM_SEARCH_MAX + 1];
    snprintf(q, sizeof q, "%s", title);
    char *ed = mb_nv.step ? NULL : strstr(q, " (");              /* « Discovery (Deluxe) » : cherche aussi les autres editions */
    if (ed && ed > q) *ed = 0;
    else if (strlen(title) > JM_SEARCH_MAX) { char *sp = strrchr(q, ' '); if (!sp) { mb_nv.step = 3; return 0; } *sp = 0; }
    jpage_t *r = mb_nv.step ? jm_page(JQ_NV_ALBUM, 0, mb_nv.sid) : jm_page(JQ_NV_SEARCH, 0, q);
    if (r->state == JS_LOADING) return 0;
    if (r->state != JS_OK) { mb_nv.step = 3; return 0; }
    if (!mb_nv.step) {
        mb_nv.step = 3;
        for (int k = r->nart, best = 0; r->it && k < r->nit; k++) {
            int e = same_album(r->it[k].name, title);
            if (e <= best || (!same_name(r->it[k].sub, artist) && !same_name(r->it[k].sub, alt))) continue;
            snprintf(mb_nv.sid, sizeof mb_nv.sid, "%s", r->it[k].sid);
            mb_nv.step = 1;
            best = e;
        }
        return 0;
    }
    mb_nv.step = 3;
    if (!r->lib || !r->n) return 0;
    mb_nv.lib = r->lib; mb_nv.n = r->n; mb_nv.step = 2;
    lib_ref(mb_nv.lib);
    return 1;
}

/* ---- le reste d'un album de la bibliotheque : sous les titres de la carte, ceux de Navidrome ou a chercher */
typedef struct { char a[128]; uint32_t ms; own_t o; } xrow_t;
static struct { lib_t *lib; int ai, n, sig; uint32_t t0; xrow_t *r; } xa;
static void xa_clear(void) { free(xa.r); memset(&xa, 0, sizeof xa); }
static void mb_nv_reset(void) { if (mb_nv.lib) lib_unref(mb_nv.lib); memset(&mb_nv, 0, sizeof mb_nv); }
static int xa_n(const model_t *m) { return m->kind == M_TRACKS_ALBUM && xa.lib == lib && xa.ai == m->arg ? xa.n : 0; }
static void xa_key(int ai, char *k, size_t n) { snprintf(k, n, "%s\t%s", LS(lib, lib->albs[ai].artist), LS(lib, lib->albs[ai].name)); }
static void xa_build(const mbpage_t *p, const char *key)
{
    const alb_t *al = &lib->albs[xa.ai];
    const int *set = lib->alb_tracks + al->t0;
    const char *who = LS(lib, al->artist);
    int np = p && p->state == MS_OK ? p->n : 0, nv = mb_nv.step == 2 && !strcmp(mb_nv.key, key) ? mb_nv.n : 0;
    free(xa.r);
    xa.n = 0;
    xa.r = np + nv ? malloc(sizeof *xa.r * (size_t)(np + nv)) : NULL;
    if (!xa.r) return;
    for (int i = 0; i < np; i++) {
        const mbrow_t *r = &p->row[i];
        int in = find_song(lib, set, al->nt, mb_song(r)) >= 0;
        for (int k = 0; k < al->nt && !in; k++) in = !al->multi && same_place(r, &lib->tr[set[k]]);
        if (in) continue;
        xrow_t *x = &xa.r[xa.n++];
        memset(x, 0, sizeof *x);
        snprintf(x->a, sizeof x->a, "%s", r->a);
        x->ms = r->ms;
        mb_have(r, p->artist, who, -1, key, &x->o.l, &x->o.ti);
    }
    int nx = xa.n;
    for (int k = 0; k < nv; k++) {                               /* sur le serveur, mais pas dans la liste de MusicBrainz */
        const track_t *t = &mb_nv.lib->tr[k];
        const char *ti = LS(mb_nv.lib, t->title);
        int in = find_song(lib, set, al->nt, ti) >= 0;
        for (int i = 0; i < np && !in; i++) in = find_song(mb_nv.lib, &k, 1, mb_song(&p->row[i])) >= 0;
        for (int i = 0; i < al->nt && !in; i++) {
            const track_t *c = &lib->tr[set[i]];
            in = c->trackno && c->trackno == t->trackno && c->disc == t->disc && c->dur_ms + 3000 > t->dur_ms && t->dur_ms + 3000 > c->dur_ms;
        }
        for (int i = 0; i < nx && !in; i++) in = xa.r[i].o.l == mb_nv.lib && xa.r[i].o.ti == k;
        if (in) continue;
        xrow_t *x = &xa.r[xa.n++];
        memset(x, 0, sizeof *x);
        if (t->trackno) snprintf(x->a, sizeof x->a, "%02d  %s", t->trackno, ti); else snprintf(x->a, sizeof x->a, "%s", ti);
        x->ms = t->dur_ms;
        mbrow_t r;                                               /* la carte d'abord : il peut y etre sous un autre nom d'album */
        memset(&r, 0, sizeof r);
        snprintf(r.a, sizeof r.a, "%s", x->a);
        r.ms = t->dur_ms;
        if (mb_have(&r, who, who, -1, key, &x->o.l, &x->o.ti) != 1) { x->o.l = mb_nv.lib; x->o.ti = k; }
    }
}
static void xa_tick(void)
{
    model_t *m = &stk[depth];
    if (m->kind != M_TRACKS_ALBUM || !lib || lv_screen_active() != scr_lib || !app_screen_on()) return;
    const alb_t *al = &lib->albs[m->arg];
    if (!LS(lib, al->name)[0] || !LS(lib, al->artist)[0]) return;
    char key[MB_KEY];
    xa_key(m->arg, key, sizeof key);
    int fresh = xa.lib != lib || xa.ai != m->arg || !xa.t0;
    if (fresh) { xa_clear(); xa.lib = lib; xa.ai = m->arg; xa.t0 = lv_tick_get() | 1; }
    if (lv_tick_elaps(xa.t0) < 400) return;                      /* page seulement traversee : aucune demande */
    mbpage_t *p = mb_peek(MB_OF, key);
    if (!p || p->state != MS_OK) p = mb_page(MB_OF, key, "", 1);
    mb_nv_find(key, LS(lib, al->name), LS(lib, al->artist), p->artist, 0);
    int sig = 1 + (int)p->rev * 64 + p->busy * 32 + p->state * 2 + (mb_nv.step == 2 && !strcmp(mb_nv.key, key));
    if (sig == xa.sig) return;
    xa.sig = sig;
    xa_build(p, key);
    m->scroll = lv_obj_get_scroll_y(vl.obj);
    model_show();
}
/* toute la page : titres de la carte puis le reste */
static int xa_play(const model_t *m, int i)
{
    const alb_t *al = &lib->albs[m->arg];
    int nx = xa_n(m), n = 0;
    own_t *h = calloc((size_t)(al->nt + nx), sizeof *h);
    if (!h) return 0;
    for (int k = 0; k < al->nt; k++) h[k] = (own_t){lib, lib->alb_tracks[al->t0 + k]};
    for (int k = 0; k < nx; k++) h[al->nt + k] = xa.r[k].o;
    n = play_mixed(h, al->nt + nx, i);
    free(h);
    return n;
}
static int xa_has(int i) { return xa.r[i].o.l != NULL; }
static int xa_mark(const own_t *o) { return !o->l ? -1 : o->l == lib ? BI_CARD : BI_NAVI; }
static uint32_t xa_ms(const model_t *m) { uint32_t s = 0; for (int i = 0; i < xa_n(m); i++) s += xa.r[i].ms; return s; }
static void mb_nv_tick(void)
{
    xa_tick();
    if (mb_artist_page(&stk[depth]) && lv_screen_active() == scr_lib && app_screen_on() && na_step()) {
        stk[depth].scroll = lv_obj_get_scroll_y(vl.obj);
        model_show();
    }
    pa_tick();
    mbpage_t *p = mb_view(stk[depth].kind) && stk[depth].arg == MB_ALBUM && lv_screen_active() == scr_lib && app_screen_on() ? mb_cur() : NULL;
    if (!p || p->state != MS_OK || !p->n) return;
    int miss = 0;
    for (int i = 0; i < p->n; i++) miss += !p->row[i].local;
    if (!mb_nv_find(p->key, stk[depth].title, p->artist, stk[depth - 1].title, !miss)) return;
    stk[depth].scroll = lv_obj_get_scroll_y(vl.obj);
    model_show();
}

/* ---- titre que l'on n'a pas : le chercher en ligne, ou le garder dans les Reperes */
static struct { char artist[96], title[112]; } mb_trk;
static void mb_track_menu(const char *title, const char *artist, const char *alt)
{
    song_name(title, mb_trk.title, sizeof mb_trk.title);
    const char *ar = (unsigned char)artist[0] >= 0xE0 && alt[0] ? alt : artist;      /* 近藤浩治 : le nom demande cherche mieux */
    snprintf(mb_trk.artist, sizeof mb_trk.artist, "%s", ar);
    int liked = radio_is_liked(mb_trk.artist, mb_trk.title), n = 0;
    gc_t it[3];
    static char g[3] = {3, 'A' + BI_SITE, 0}, w[3] = {3, 'A' + BI_WAVE, 0};
    if (src_use(SRC_JAM)) it[n++] = (gc_t){g, "Jamendo", S_MB_JAM, 0, 0};
    if (src_use(SRC_AU)) it[n++] = (gc_t){w, "Audius", S_MB_AU, 0, 0};
    it[n++] = (gc_t){liked ? IC_RM : IC_ADD, liked ? tr("Retirer") : tr("Repérer"), S_MB_ADD, 0, 0};
    cx_clear();
    sheet_open(mb_trk.title, mb_trk.artist, it, n);
}
static void mb_track_act(int id)
{
    if (id == S_MB_ADD) {
        int r = radio_like_toggle(-1, mb_trk.artist, mb_trk.title);
        if (r >= 0) ui_toast(r ? tr("Ajouté aux Repérés") : tr("Retiré des Repérés"));
        return;
    }
    char q[220];
    snprintf(q, sizeof q, "%s %s", mb_trk.title, strcasestr(mb_trk.title, mb_trk.artist) ? "" : mb_trk.artist);
    search_for(q, id == S_MB_JAM ? SF_JAM : SF_AU);
}
static int mb_own_alb(int i) { int art; return mb_own(i, &art) >= 0; }
static void own_sheet(own_t o)                                   /* appui long sur un titre possede */
{
    const track_t *t = &o.l->tr[o.ti];
    if (lib_is_online(LS(o.l, t->path))) { jm_track_sheet(o.l, o.ti); return; }
    track_sheet(o.l, o.ti, LS(o.l, t->artist), -1);
}
static void mb_act(int i, int which)
{
    int art;
    if (av_kind(i) == V_SUG) { sg_act(av.e[i].i, which); return; }
    if (mb_own(i, &art) >= 0) {
        if (which == RA_HOLD) { lib_sheet(i); return; }
        int n;
        char name[96], sub[96];
        int *a = lib_collect(i, &n, name, sizeof name, sub, sizeof sub);
        if (a) { audio_queue_add(lib, a, n, 0); toast_n(TN_END, n); }
        free(a);
        return;
    }
    const nalb_t *nv = av_nv(i);
    if (nv && which == RA_HOLD) {
        char y[12] = "";
        if (nv->year) snprintf(y, sizeof y, "%d", nv->year);
        jm_album_sheet(0, nv->sid, nv->name, y);
        return;
    }
    if (nv) { jm_with_tracks(JA_END, JQ_NV_ALBUM, 0, nv->sid); return; }
    mbpage_t *p = mb_cur();
    const mbrow_t *r = av_row(i);
    own_t o = {NULL, 0};
    if (!r || r->type != MR_TRACK) return;
    int have = mb_have(r, p->artist, stk[depth - 1].title, mb_album_local(p), p->key, &o.l, &o.ti);
    if (have && which == RA_HOLD) own_sheet(o);
    else if (have) { audio_queue_add(o.l, &o.ti, 1, 0); toast_n(TN_END, 1); }
    else mb_track_menu(mb_song(r), p->artist, stk[depth - 1].title);
}
/* lignes ajoutees a un album de la bibliotheque ; i : rang parmi elles */
static const char *xa_song(int i) { const char *t = strstr(xa.r[i].a, "  "); return t ? t + 2 : xa.r[i].a; }
static void xa_menu(int i) { const char *w = LS(lib, lib->albs[xa.ai].artist); mb_track_menu(xa_song(i), w, w); }
static void xa_act(int i, int which)
{
    own_t o = xa.r[i].o;
    if (!o.l) xa_menu(i);
    else if (which == RA_HOLD) own_sheet(o);
    else { audio_queue_add(o.l, &o.ti, 1, 0); toast_n(TN_END, 1); }
}
static const char *mb_crumb(int i)                               /* niveau i du fil d'Ariane */
{
    const model_t *m = &stk[i];
    return mb_view(m->kind) && m->arg == MB_LIST ? tr("Autres artistes") : m->title;
}
static void mb_sub(char *o, size_t n)
{
    const model_t *m = &stk[depth];
    mbpage_t *p = mb_cur();
    o[0] = 0;
    if (m->arg == MB_SUGG) return;
    char a[64];
    int why = p && page_named(m) ? mb_again(p, a, sizeof a) : 0;
    if (why) { snprintf(o, n, "%s · %s", why == MW_BUSY ? tr("MusicBrainz débordé") : tr("MusicBrainz ne répond pas"), a); return; }
    if (m->arg == MB_TAGS) { if (av.n) snprintf(o, n, "%s", trc(av.n, "%d tag", "%d tags")); }
    else if (m->arg == MB_TAG) { int k = av.n - (av.n && av.e[av.n - 1].kind == V_WAIT); if (k) snprintf(o, n, "%s", trc(k, "%d artiste", "%d artistes")); }
    else if (av.nalb + av.nnv) snprintf(o, n, "%s · %s", trc(av.nalb + av.nnv, "%d album", "%d albums"), trc(av.ntr + av.nvtr, "%d titre", "%d titres"));
    else if (p && p->isartist) snprintf(o, n, "%s", trc(av.n, "%d album", "%d albums"));
    else if (p && p->n && p->kind != MB_ALBUM) snprintf(o, n, "%s", tr("Quel artiste ?"));
}
static const char *mb_why(int s)                                 /* premiere ligne du message d'erreur */
{
    static char b[96];
    snprintf(b, sizeof b, "%s", s == MS_OFFLINE ? tr("Hors ligne") : tr("MusicBrainz est débordé\nToucher pour réessayer"));
    b[strcspn(b, "\n")] = 0;
    return b;
}
static void mb_message(const char **t, int *wait)
{
    const model_t *m = &stk[depth];
    if (m->arg == MB_SUGG) { *wait = !av.n && sg_wait(); *t = av.n || *wait ? "" : tr("Rien à afficher"); return; }
    if (m->arg == MB_TAGS) { int d, n; *wait = 0; *t = av.n || mb_scan_state(&d, &n) ? "" : tr("?\nRécupérer les fiches artistes"); return; }
    mbpage_t *p = mb_cur();
    if (lv_screen_active() == scr_lib && (!p || p->state == MS_LOADING)) p = mb_page(m->arg, mb_key(m), m->oid, (int)m->jid);
    int s = p ? p->state : MS_LOADING;
    *wait = s == MS_LOADING && !av.n;
    static char msg[160];
    char a[64];
    int why = *wait && p && !page_named(m) ? mb_again(p, a, sizeof a) : 0;      /* page nommee : dit sous son nom */
    if (why) {
        snprintf(msg, sizeof msg, "%s\n%s", why == MW_BUSY ? tr("MusicBrainz débordé") : tr("MusicBrainz ne répond pas"), a);
        *t = msg; *wait = 0;
        return;
    }
    *t = av.n ? "" : s == MS_OFFLINE ? tr("Hors ligne\nToucher pour réessayer")
       : s == MS_ERR ? tr("MusicBrainz est débordé\nToucher pour réessayer")
       : s == MS_OK && !p->isartist ? (m->arg == MB_ALBUM ? tr("Rien à afficher") : tr("Artiste absent de MusicBrainz")) : "";
}
static void mb_retry_cur(void)
{
    model_t *m = &stk[depth];
    if (m->arg == MB_SUGG) return;
    if (m->arg == MB_TAGS) { mb_scan_all(0); return; }
    mbpage_t *p = mb_cur();
    if (!p || (p->state != MS_OFFLINE && p->state != MS_ERR)) return;
    mb_retry(p->kind, mb_key(m), m->oid);
    model_show();
}
static const lv_image_dsc_t *bicon_dsc(int k)
{
    static lv_image_dsc_t d[BICON_N];
    _Static_assert(BI_N == BICON_N, "icons.h a regenerer");
    d[k].header.magic = LV_IMAGE_HEADER_MAGIC;
    d[k].header.cf = LV_COLOR_FORMAT_A8;
    d[k].header.w = BICON_PX; d[k].header.h = BICON_PX; d[k].header.stride = BICON_PX;
    d[k].data_size = BICON_PX * BICON_PX;
    d[k].data = BICON_DATA[k];
    return &d[k];
}
static lv_obj_t *bicon(lv_obj_t *p, int x, int y, int k, uint32_t color)
{
    lv_obj_t *im = lv_image_create(p);
    lv_image_set_src(im, bicon_dsc(k));
    lv_obj_set_pos(im, x, y);
    lv_obj_set_style_image_recolor(im, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    return im;
}
#define MARK_X 268                                               /* a gauche du « + » */
static void row_mark(vlist_t *v, int slot, int icon, int x)      /* petite icone de provenance ; icon < 0 : aucune */
{
    lv_obj_t *mk = lv_obj_get_child(v->row[slot], 13);
    if (icon < 0) { if (mk) lv_obj_add_flag(mk, LV_OBJ_FLAG_HIDDEN); return; }
    if (!mk) mk = bicon(v->row[slot], 0, 0, icon, 0);
    lv_image_set_src(mk, bicon_dsc(icon));
    lv_obj_set_pos(mk, x, (v->rh - BICON_PX) / 2);
    lv_obj_set_style_image_recolor(mk, lv_color_hex(theme_cur()->accent), 0);
    lv_obj_clear_flag(mk, LV_OBJ_FLAG_HIDDEN);
}
static void mb_fill(vlist_t *v, int slot, int i)
{
    mbpage_t *p = mb_cur();
    lv_obj_t *o = v->row[slot];
    char a[200] = "", b[200] = "", c[24];
    int art, x = mb_own(i, &art);
    if (av_kind(i) == V_SUG) { sg_fill(v, slot, av.e[i].i); return; }
    if (x >= 0) {
        if (art) {
            snprintf(a, sizeof a, "%s", LS(lib, lib->arts[x].name));
            snprintf(b, sizeof b, "%s · %s", trc(lib->arts[x].na, "%d album", "%d albums"), trc(lib->arts[x].ntr, "%d titre", "%d titres"));
        } else {
            const alb_t *al = &lib->albs[x];
            alb_row(a, sizeof a, b, sizeof b, c, sizeof c, al->name, al->artist, al->nt, lib->tr[lib->alb_tracks[al->t0]].year, 1);
        }
        row_set(o, a, b, "", 0);
        row_mark(v, slot, BI_CARD, MARK_X);
        return;
    }
    const nalb_t *nv = av_nv(i);
    if (nv) {
        if (nv->year) snprintf(b, sizeof b, "%d · %s", nv->year, trc(nv->nt, "%d piste", "%d pistes")); else snprintf(b, sizeof b, "%s", trc(nv->nt, "%d piste", "%d pistes"));
        row_set(o, nv->name, b, "", 0);
        row_mark(v, slot, BI_NAVI, MARK_X);
        return;
    }
    if (av_kind(i) == V_TAG) {
        const tag_t *t = &tg.t[av.e[i].i];
        row_set(o, t->name, trc(t->n, "%d artiste", "%d artistes"), "", 0);
        return;
    }
    const mbrow_t *r = av_row(i);
    if (!r) {                                                    /* suite d'un tag, pas encore la */
        int s = p ? p->state : MS_LOADING;
        row_set(o, s == MS_OFFLINE || s == MS_ERR ? mb_why(s) : tr("Chargement…"), "", "", 0);
        theme_text(lv_obj_get_child(o, 0), T_TX2);
        return;
    }
    if (r->type != MR_TRACK) { row_set(o, r->a, r->b, "", 0); return; }
    row_set(o, mb_song(r), "", "", 0);
    if (!r->local) theme_text(lv_obj_get_child(o, 0), T_TX2);
    row_mark(v, slot, r->local ? r->local == 2 ? BI_NAVI : BI_CARD : -1, MARK_X);
}
/* lignes ajoutees : lisible (Navidrome, ou ailleurs sur la carte), sinon grisee */
static void xa_fill(vlist_t *v, int slot, int i)
{
    const xrow_t *x = &xa.r[i];
    const char *path = x->o.l ? LS(x->o.l, x->o.l->tr[x->o.ti].path) : "";
    row_set(v->row[slot], xa_song(i), "", "", cur.path[0] && !strcmp(cur.path, path));
    if (!x->o.l) theme_text(lv_obj_get_child(v->row[slot], 0), T_TX2);
    row_mark(v, slot, xa_mark(&x->o), MARK_X);
}
static int mb_thumb_of(int i, const char **p, const char **al, const char **ar)
{
    int art, x = mb_own(i, &art);
    if (av_kind(i) == V_SUG) return sg_thumb(av.e[i].i, p, al, ar);
    if (av_kind(i) == V_TAG && lib) { art = 1; x = tg.t[av.e[i].i].art; }
    if (x >= 0) {                                                /* la pochette du fichier, jamais celle du service */
        if (art && !lib->arts[x].na) return 0;
        const alb_t *a = &lib->albs[art ? lib->arts[x].a0 : x];
        tr_thumb(lib, &lib->tr[lib->alb_tracks[a->t0]], p, al, ar);
        return av_kind(i) == V_TAG ? 40 : 52;
    }
    if (av_nv(i)) { *p = av_nv(i)->img; *al = *ar = ""; return 52; }
    const mbrow_t *r = av_row(i);
    if (!r || r->type != MR_ALBUM) {
        if (stk[depth].arg != MB_TAG) return 0;
        *p = *al = *ar = "";                                     /* pas d'image : la place reste, aligne avec les autres */
        return 52;
    }
    *p = r->url; *al = *ar = "";
    return 52;
}

static lv_obj_t *qr_ov;
static void qr_close_cb(lv_event_t *e)
{
    (void)e;
    if (qr_ov) lv_obj_delete_async(qr_ov);
    qr_ov = NULL;
}
static void qr_open(const char *title, const char *url)
{
    if (qr_ov) lv_obj_delete(qr_ov);
    qr_ov = obj(lv_layer_top(), 0, SB_H, SW, SH - SB_H);
    theme_fill(qr_ov, F_BG, 0);
    lv_obj_add_flag(qr_ov, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(qr_ov, qr_close_cb, LV_EVENT_CLICKED, NULL);
    lbt(qr_ov, f20, T_TX, 16, 24, SW - 32, CENTER, title);
    lv_obj_t *w = obj(qr_ov, (SW - 248) / 2, 68, 248, 248);       /* marge blanche : exigee par les lecteurs, quel que soit le theme */
    lv_obj_set_style_bg_color(w, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(w, LV_OPA_COVER, 0);
    lv_obj_t *q = lv_qrcode_create(w);
    lv_qrcode_set_size(q, 208);
    lv_qrcode_set_dark_color(q, lv_color_black());
    lv_qrcode_set_light_color(q, lv_color_white());
    lv_obj_set_pos(q, 20, 20);
    if (lv_qrcode_update(q, url, (uint32_t)strlen(url)) != LV_RESULT_OK) { qr_close_cb(NULL); ui_toast(tr("Lien trop long")); return; }
    lbt(qr_ov, f13, T_TX2, 16, 332, SW - 32, CENTER, url);
}

/* ---- en-tete qui defile avec la liste */
static lv_obj_t *mb_hd;
static int mb_more;                                             /* texte deplie */
static uint16_t *mb_mid;
static lv_image_dsc_t mb_mid_dsc;
static lv_obj_t *mb_mid_box, *mb_mid_im;
static struct { char path[400], al[160], ar[160], url[160]; int tries, done; } hc;      /* pochette attendue : fichier d'abord, sinon adresse */
static void mb_link_cb(lv_event_t *e)
{
    static const char *const NAME[] = {N_("Site officiel"), "Bandcamp", "SoundCloud", "YouTube", "Instagram", "Spotify", "Facebook", "Wikipedia", "Discogs", "Last.fm", "TikTok", "X"};
    mbpage_t *p = mb_cur();
    int k = (int)(intptr_t)lv_event_get_user_data(e);
    if (p && k < p->nlink) qr_open(tr(NAME[p->link[k].icon]), p->link[k].url);
}
/* boutons de l'en-tete : l'action refait l'en-tete touche, elle attend donc la fin de l'evenement */
enum { HD_MORE = 1, HD_OTHERS, HD_REFRESH, HD_FILL, HD_SUGR, HD_SUGP, HD_TAG0, HD_SUG0 = 100 };      /* HD_SUG0 : toutes les suggestions, puis une famille de styles */
static void hd_do(void *u)
{
    int a = (int)(intptr_t)u;
    model_t *m = &stk[depth];
    mbpage_t *p = mb_cur();
    char t[96];
    if (!mb_hd || lv_screen_active() != scr_lib) return;
    m->scroll = lv_obj_get_scroll_y(vl.obj);
    if (sg_view(m)) sg_head_do(a);
    else if (a == HD_MORE) { mb_more = !mb_more; model_show(); }
    else if (a == HD_FILL) mb_fill_ask();
    else if (a == HD_OTHERS) { snprintf(t, sizeof t, "%s", m->title); mb_push(MB_LIST, "", t, "", 1); }
    else if (a >= HD_TAG0 && p) { snprintf(t, sizeof t, "%s", p->genre[a - HD_TAG0]); mb_push(MB_TAG, "", t, "", 1); }
    else if (a == HD_REFRESH) {
        memset(mb_nv.key, 0, sizeof mb_nv.key);                  /* le serveur a pu changer aussi */
        if (mb_artist_page(m)) na_forget();
        if (m->kind == M_TRACKS_ALBUM) {
            char key[MB_KEY];
            xa_key(m->arg, key, sizeof key);
            mb_refresh(MB_OF, key, "");
        } else if (p) { m->jid = 1; mb_refresh(p->kind, mb_key(m), m->oid); }
        model_show();
    }
}
static void hd_cb(lv_event_t *e) { lv_async_call(hd_do, lv_event_get_user_data(e)); }
static void hd_tap(lv_obj_t *o, int act)
{
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, hd_cb, LV_EVENT_CLICKED, (void *)(intptr_t)act);
}
static lv_obj_t *hd_round(int x, int y, int icon, int act, int dim)
{
    lv_obj_t *c = fbox(mb_hd, x, y, 40, 40, F_SF, LV_RADIUS_CIRCLE);
    theme_pressed(c, F_SFHI);
    if (act) hd_tap(c, act);
    lv_obj_t *im = bicon(c, 8, 8, icon, theme_cur()->text);
    if (dim) lv_obj_set_style_image_opa(im, LV_OPA_40, 0);
    return c;
}
static void mb_all_cb(lv_event_t *e) { (void)e; play_all_page(); }
static void mb_dl_cb(lv_event_t *e) { (void)e; jm_dl_page(); }
static int text_h(const char *t, const lv_font_t *f, int w)
{
    lv_point_t sz;
    lv_text_get_size(&sz, t, f, 0, 0, w, LV_TEXT_FLAG_NONE);
    return sz.y;
}
static int mid_file(void)                                        /* pochette du fichier : 1 lue, 0 en route, -1 il n'en a pas */
{
    char cache[160];
    struct stat st;
    cover_cache_name(hc.path, hc.al, hc.ar, cache, sizeof cache);
    if (stat(cache, &st)) {
        if (hc.tries++ > 3) return -1;                           /* image refusee faute de memoire : ne pas insister */
        cover_request(hc.path, hc.al, hc.ar);
        return 0;
    }
    if (st.st_size != COVER_PX * COVER_PX * 2) return -1;
    uint16_t *b = malloc((size_t)st.st_size);
    FILE *f = b ? fopen(cache, "rb") : NULL;
    int ok = f && fread(b, 1, (size_t)st.st_size, f) == (size_t)st.st_size;
    if (f) fclose(f);
    if (ok) { box_scale(b, COVER_PX, mb_mid, MID_PX); cover_used(cache, st.st_mtime); }
    free(b);
    return ok ? 1 : -1;
}
static void mb_mid_show(void)                                    /* pochette de l'album, des qu'elle est la */
{
    if (!mb_mid_box || hc.done) return;
    if (!mb_mid && !(mb_mid = malloc(MID_PX * MID_PX * 2))) return;
    int rc = -1;
    if (hc.path[0] && (rc = mid_file()) < 0) hc.path[0] = 0;
    if (rc < 0 && hc.url[0]) {
        char big[170];
        snprintf(big, sizeof big, "%s#mid", hc.url);
        rc = jm_thumb(big, mb_mid);
        if (rc == 1) hc.done = 1;
        else {                                                   /* en attendant (ou a defaut) : la vignette, agrandie */
            uint16_t th[TH_PX * TH_PX];
            rc = jm_thumb(hc.url, th);
            if (rc == 1) box_scale(th, TH_PX, mb_mid, MID_PX);
        }
    } else if (rc == 1) hc.done = 1;
    if (rc != 1) return;
    lv_image_dsc_t *d = &mb_mid_dsc;
    memset(d, 0, sizeof *d);
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565;
    d->header.w = MID_PX; d->header.h = MID_PX; d->header.stride = MID_PX * 2;
    d->data_size = MID_PX * MID_PX * 2;
    d->data = (const uint8_t *)mb_mid;
    if (!mb_mid_im) mb_mid_im = lv_image_create(mb_mid_box);
    lv_image_set_src(mb_mid_im, d);
    lv_obj_invalidate(mb_mid_im);
}
static lv_obj_t *hd_chips(int w)                                 /* rangee qui defile de cote */
{
    lv_obj_t *row = obj(mb_hd, 12, 0, w, 40);
    lv_obj_add_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(row, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(row, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLL_ELASTIC);
    return row;
}
static lv_obj_t *hd_chip(lv_obj_t *row, int *x, const char *t, int minw, int act)
{
    int w = (int)lv_text_get_width(t, strlen(t), f13, 0) + 22;
    if (w < minw) w = minw;
    lv_obj_t *c = fbox(row, *x, 4, w, 32, F_SF, 16);
    theme_pressed(c, F_SFHI);
    hd_tap(c, act);
    lv_obj_set_ext_click_area(c, 4);
    lbt(c, f13, T_TX, 0, (32 - lv_font_get_line_height(f13)) / 2, w, CENTER, t);
    *x += w + 6;
    return c;
}
/* fiche pas encore recuperee : la meme mise en page, en creux ; toucher propose de la remplir */
static int mb_head_blank(const mbpage_t *p)
{
    static const int W[3] = {62, 84, 72};
    int x = 0, wait = p->state == MS_LOADING;
    const char *q = wait ? "…" : "?";
    lv_obj_t *row = hd_chips(SW - 24 - 48);
    for (int k = 0; k < 3; k++) hd_chip(row, &x, q, W[k], HD_FILL);
    hd_round(SW - 12 - 40, 0, BI_REFRESH, wait ? 0 : HD_FILL, wait);
    if (p->state == MS_OFFLINE || p->state == MS_ERR) lbt(mb_hd, f13, T_TX2, 12, 50, SW - 24, LEFT, mb_why(p->state));
    else for (int k = 0; k < 2; k++) { lv_obj_t *l = fbox(mb_hd, 12, 50 + k * 16, k ? 220 : SW - 24, 8, F_SF, 4); hd_tap(l, HD_FILL); lv_obj_set_ext_click_area(l, 6); }
    for (int k = 0; k < 7; k++) {
        lv_obj_t *c = fbox(mb_hd, 12 + k * 48 + (k * 4) / 7, 86, 44, 44, F_SF, LV_RADIUS_CIRCLE);
        theme_pressed(c, F_SFHI);
        hd_tap(c, HD_FILL);
        lbt(c, f16, T_TX2, 0, (44 - lv_font_get_line_height(f16)) / 2, 44, CENTER, q);
    }
    return 86 + 44 + 6;
}
static int mb_head_artist(const mbpage_t *p)
{
    int right = SW - 12 - 40, x = 0, y = 0;
    hd_round(right, 0, BI_REFRESH, p->busy ? 0 : HD_REFRESH, p->busy);
    if (p->others || (!p->isartist && p->n)) hd_round(right -= 46, 0, BI_OTHERS, HD_OTHERS, 0);
    if (!p->isartist) {                                          /* absent du service, ou plusieurs du meme nom */
        if (p->n) hd_chip(hd_chips(right - 8 - 12), &x, tr("Quel artiste ?"), 0, HD_OTHERS);
        else lbt(mb_hd, f13, T_TX2, 12, 11, right - 20, LEFT, tr("Artiste absent de MusicBrainz"));
        return 40 + 8;
    }
    if (p->genre[0][0]) {
        lv_obj_t *row = hd_chips(right - 8 - 12);
        for (int k = 0; k < 4 && p->genre[k][0]; k++) hd_chip(row, &x, p->genre[k], 0, HD_TAG0 + k);
    }
    y = 40 + 8;
    if (p->desc[0]) {
        int full = text_h(p->desc, f13, SW - 24), cut = 4 * lv_font_get_line_height(f13), h = mb_more || full <= cut + lv_font_get_line_height(f13) ? full : cut;
        lv_obj_t *l = lbt(mb_hd, f13, T_TX2, 12, y, SW - 24, LEFT, p->desc);
        lv_label_set_long_mode(l, h < full ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
        lv_obj_set_height(l, h);
        if (full > cut + lv_font_get_line_height(f13)) hd_tap(l, HD_MORE);
        y += h + 10;
    }
    for (int k = 0; k < p->nlink; k++) {
        lv_obj_t *c = fbox(mb_hd, 12 + k * 48 + (k * 4) / 7, y, 44, 44, F_SF, LV_RADIUS_CIRCLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        theme_pressed(c, F_SFHI);
        lv_obj_add_event_cb(c, mb_link_cb, LV_EVENT_CLICKED, (void *)(intptr_t)k);
        bicon(c, 10, 10, p->link[k].icon, theme_cur()->text);
    }
    if (p->nlink) y += 44 + 6;
    return y;
}
static jpage_t *jm_cur(void);
/* ---- album : la meme page quelle que soit la source (carte, Navidrome, Jamendo, MusicBrainz) */
static int alb_view(const model_t *m)
{
    return m->kind == M_TRACKS_ALBUM || m->kind == M_TRACKS_GALB || (m->kind == M_JM_PAGE && jq_is_album(m->arg)) || (mb_view(m->kind) && m->arg == MB_ALBUM);
}
static void hc_file(const lib_t *l, int ti)                      /* pochette d'une piste */
{
    const track_t *t = &l->tr[ti];
    if (lib_is_online(LS(l, t->path))) { snprintf(hc.url, sizeof hc.url, "%.150s", LS(l, t->genre)); return; }
    snprintf(hc.path, sizeof hc.path, "%s", LS(l, t->path));
    snprintf(hc.al, sizeof hc.al, "%s", LS(l, t->album));
    snprintf(hc.ar, sizeof hc.ar, "%s", LS(l, t->artist));
}
static void date_fmt(const char *s, char *d, size_t n)
{
    int yy = 0, mo = 0, dd = 0;
    sscanf(s, "%d-%d-%d", &yy, &mo, &dd);
    if (dd && (i18n_lang() == LANG_FR || i18n_lang() == LANG_ES || i18n_lang() == LANG_IT)) snprintf(d, n, "%02d/%02d/%04d", dd, mo, yy);
    else snprintf(d, n, "%s", s);
}
static lv_obj_t *hd_again;                                       /* a droite du bouton « rafraichir » d'un album : cause et attente */
static void hd_again_show(const mbpage_t *p)
{
    char a[64] = "", b[128] = "";
    if (!hd_again) return;
    int why = p ? mb_again(p, a, sizeof a) : 0;
    if (why) snprintf(b, sizeof b, "%s\n%s", why == MW_BUSY ? tr("Débordé") : tr("Pas de réponse"), a);
    set_txt(hd_again, b);
}
/* compte a rebours de la page affichee ; appele a chaque passage */
static void mb_again_tick(void)
{
    const model_t *m = &stk[depth];
    if (lv_screen_active() != scr_lib) return;
    if (m->kind == M_TRACKS_ALBUM && lib && hd_again) {
        char key[MB_KEY];
        xa_key(m->arg, key, sizeof key);
        hd_again_show(mb_peek(MB_OF, key));
    } else if (mb_view(m->kind) && alb_view(m)) hd_again_show(mb_cur());
    else if (mb_view(m->kind) && page_named(m)) {
        char s[160];
        mb_sub(s, sizeof s);
        set_txt(l_sub, s);
        vis(l_sub, s[0] != 0);
    }
}
static int alb_head(const model_t *m)
{
    const int x = 12 + MID_PX + 14, w = SW - 12 - x;
    char who[160] = "", d[24] = "", b[120], key[MB_KEY];
    const mbpage_t *p = NULL;                                    /* page du service : date, label */
    uint64_t ms = 0;
    int play = 0, dl = 0, fresh = 0, late = 0, n = m->n, y = 0;
    memset(&hc, 0, sizeof hc);
    if (m->kind == M_TRACKS_ALBUM || m->kind == M_TRACKS_GALB) {
        int k, off;
        const int *l = track_list(m, &k, &off);
        if (!l || !k) return 0;
        snprintf(who, sizeof who, "%s", nm(LS(lib, m->kind == M_TRACKS_ALBUM ? lib->albs[m->arg].artist : lib->galbs[m->arg].artist)));
        for (int i = 0; i < k; i++) ms += lib->tr[l[i]].dur_ms;
        ms += xa_ms(m);
        hc_file(lib, l[0]);
        if (lib->tr[l[0]].year) snprintf(d, sizeof d, "%d", lib->tr[l[0]].year);
        if (m->kind == M_TRACKS_ALBUM) {
            xa_key(m->arg, key, sizeof key);
            p = mb_peek(MB_OF, key);
            fresh = LS(lib, lib->albs[m->arg].name)[0] && LS(lib, lib->albs[m->arg].artist)[0];
        }
        play = 1;
    } else if (m->kind == M_JM_PAGE) {
        jpage_t *j = jm_cur();
        if (!j || !j->lib || !j->n) return 0;
        const track_t *t = &j->lib->tr[0];
        snprintf(who, sizeof who, "%s", nm(LS(j->lib, t->artist)));
        if (t->year) snprintf(d, sizeof d, "%d", t->year);
        for (int i = 0; i < j->n; i++) ms += j->lib->tr[i].dur_ms;
        n = j->n;
        late = j->stale == 2;
        hc_file(j->lib, 0);
        play = dl = 1;
    } else {
        p = mb_cur();
        if (!p || !p->n) return 0;
        int ai = mb_album_local(p), nv = mb_nv.step == 2 && !strcmp(mb_nv.key, p->key);
        snprintf(who, sizeof who, "%s", p->artist);
        for (int i = 0; i < p->n; i++) { ms += p->row[i].ms; play |= p->row[i].local; }
        if (ai >= 0) hc_file(lib, lib->alb_tracks[lib->albs[ai].t0]);
        else if (nv) hc_file(mb_nv.lib, 0);
        fresh = 1;
    }
    if (p && p->date[0]) date_fmt(p->date, d, sizeof d);
    if (p && p->rg[0] && !hc.url[0]) snprintf(hc.url, sizeof hc.url, "https://coverartarchive.org/release-group/%s/front-250", p->rg);
    mb_mid_box = fbox(mb_hd, 12, 0, MID_PX, MID_PX, F_SF, 0);
    ico(mb_mid_box, LV_SYMBOL_AUDIO, S28, T_TX2, 0, 0, MID_PX, MID_PX);          /* sous la pochette : visible tant qu'il n'y en a pas */
    mb_mid_show();
    lbt(mb_hd, f16, T_TX, x, y, w, LEFT, who);
    y += lv_font_get_line_height(f16) + 4;
    snprintf(b, sizeof b, "%s%s%.60s", d, d[0] && p && p->label[0] ? " · " : "", p ? p->label : "");
    if (b[0]) { lbt(mb_hd, f13, T_TX2, x, y, w, LEFT, b); y += lv_font_get_line_height(f13) + 2; }
    if (ms) snprintf(b, sizeof b, "%s · %d min", trc(n, "%d titre", "%d titres"), (int)((ms + 30000) / 60000));
    else snprintf(b, sizeof b, "%s", trc(n, "%d titre", "%d titres"));
    if (late) { size_t l = strlen(b); snprintf(b + l, sizeof b - l, "  " LV_SYMBOL_WARNING); }
    lbt(mb_hd, f13, T_TX2, x, y, w, LEFT, b);
    int bx = x, by = MID_PX - 40;
    if (play) {
        lv_obj_add_event_cb(play_all_btn(mb_hd, bx, by), mb_all_cb, LV_EVENT_CLICKED, NULL);
        bx += PA_W + 8;
    }
    if (dl) {
        lv_obj_t *c = fbox(mb_hd, bx, by, 40, 40, F_SF, LV_RADIUS_CIRCLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        theme_pressed(c, F_SFHI);
        lv_obj_add_event_cb(c, mb_dl_cb, LV_EVENT_CLICKED, NULL);
        ico(c, LV_SYMBOL_DOWNLOAD, S14, T_TX, 0, 0, 40, 40);
        bx += 48;
    }
    if (fresh) { int busy = p && (p->busy || p->state == MS_LOADING); hd_round(bx, by, BI_REFRESH, busy ? 0 : HD_REFRESH, busy);
        int lh = lv_font_get_line_height(f13);
        hd_again = lbl(mb_hd, f13, T_TX2, bx + 48, by + 20 - lh, SW - 12 - bx - 48, LEFT);
        lv_obj_set_height(hd_again, 2 * lh);
        hd_again_show(p);
    }
    return MID_PX + 8;
}
/* refait l'en-tete de la page affichee ; appele par model_show, avant la liste */
static void mb_header(void)
{
    static char shown[MB_KEY];
    const model_t *m = &stk[depth];
    int alb = alb_view(m);
    if (mb_hd) lv_obj_delete(mb_hd);
    mb_hd = mb_mid_box = mb_mid_im = hd_again = NULL;
    vl.y0 = vl.tcut = 0;
    vl.center_solo = alb || mb_view(m->kind);
    if (alb || mb_view(m->kind)) vl.tcut = -28;
    mbpage_t *p = mb_view(m->kind) ? mb_cur() : NULL;
    int art = mb_artist_page(m) && p && !is_various(m->title) && (av.nalb + av.nnv || p->isartist);
    if (!alb && !art && !sg_view(m)) return;
    if (p && strcmp(shown, p->key)) { mb_more = 0; snprintf(shown, sizeof shown, "%s", p->key); }
    if (alb && p) {
        int ai = mb_album_local(p), ti;
        lib_t *l;
        for (int i = 0; i < p->n; i++) p->row[i].local = mb_have(&p->row[i], p->artist, stk[depth - 1].title, ai, p->key, &l, &ti);
    }
    mb_hd = obj(vl.obj, 0, 0, SW, 10);
    lv_obj_add_flag(mb_hd, LV_OBJ_FLAG_SCROLL_CHAIN_VER | LV_OBJ_FLAG_EVENT_BUBBLE);
    vl.y0 = sg_view(m) ? sg_head() : alb ? alb_head(m) : p->state == MS_OK ? mb_head_artist(p) : mb_head_blank(p);
    lv_obj_set_height(mb_hd, vl.y0 ? vl.y0 : 1);
}
static void mb_click(int i)
{
    int art, x = mb_own(i, &art);
    char name[96], oid[96];
    if (av_kind(i) == V_SUG) { sg_play(av.e[i].i); return; }
    if (x >= 0 && art) { artist_open(x); return; }
    if (x >= 0) {
        snprintf(name, sizeof name, "%s", LS(lib, lib->albs[x].name)[0] ? LS(lib, lib->albs[x].name) : tr("(sans album)"));
        push(M_TRACKS_ALBUM, x, name);
        return;
    }
    const nalb_t *nv = av_nv(i);
    if (nv) {
        snprintf(name, sizeof name, "%s", nv->name);
        snprintf(oid, sizeof oid, "%s", nv->sid);
        jm_push(M_JM_PAGE, JQ_NV_ALBUM, 0, oid, name);
        return;
    }
    if (av_kind(i) == V_TAG) { snprintf(name, sizeof name, "%s", tg.t[av.e[i].i].name); mb_push(MB_TAG, "", name, "", 1); return; }
    const mbrow_t *q = av_row(i);
    mbpage_t *p = mb_cur();
    if (!q) { mb_retry_cur(); return; }
    mbrow_t r = *q;                                              /* copie : la nouvelle page peut chasser celle-ci */
    model_t *m = &stk[depth];
    snprintf(name, sizeof name, "%s", m->title);
    switch (r.type) {
    case MR_TRACK: if (r.local) mb_play_from(av.e[i].i); else mb_track_menu(mb_song(&r), p->artist, stk[depth - 1].title); break;
    case MR_ALBUM: mb_push(MB_ALBUM, r.id, r.a, "", 1); break;
    case MR_NAME: mb_push(MB_FIND, "", r.a, "", 1); break;
    case MR_ARTIST:
        if (m->arg == MB_TAG) { mb_push(MB_ARTIST, r.id, r.a, "", 1); break; }
        mb_choose(name, r.id);                                   /* le choix remplace la fiche de ce nom : pas de niveau en plus */
        if (m->arg == MB_LIST && mb_view(stk[depth - 1].kind)) depth--;
        m = &stk[depth];
        m->scroll = 0;
        m->jid = 1;
        snprintf(oid, sizeof oid, "%s", m->oid);
        mb_retry(m->arg, mb_key(m), oid);
        model_show();
        break;
    }
}
