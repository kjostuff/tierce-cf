/* ui_mb.inc : fiches d'artistes et d'albums (inclus par ui.c, avant ui_jm.inc) : memes listes que la Bibliotheque.
 * Les donnees viennent de mb.c. Un lien (site, Bandcamp...) s'ouvre sur le telephone, par un QR code.
 * En-tete de page (texte, genres, liens ; pochette d'un album) : il defile avec la liste (vlist_t.y0). */

static int mb_view(int kind) { return kind == M_MB_PAGE; }
static const char *mb_key(const model_t *m) { return m->jtag[0] ? m->jtag : m->title; }      /* identifiant, sinon le nom */
static mbpage_t *mb_cur(void) { return mb_view(stk[depth].kind) ? mb_peek(stk[depth].arg, mb_key(&stk[depth])) : NULL; }

static void mb_push(int kind, const char *id, const char *title, const char *album)
{
    if (depth >= 7) return;
    stk[depth].scroll = lv_obj_get_scroll_y(vl.obj);
    if (depth == 0) tab_scroll[0] = stk[0].scroll;
    depth++;
    model_t *m = &stk[depth];
    memset(m, 0, sizeof *m);
    m->kind = M_MB_PAGE; m->arg = kind;
    snprintf(m->jtag, sizeof m->jtag, "%s", id);
    snprintf(m->title, sizeof m->title, "%s", title);
    snprintf(m->oid, sizeof m->oid, "%s", album);               /* l'album aide a departager les homonymes */
    mb_page(kind, mb_key(m), album);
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
    if (depth >= 5) set_root(0);
    if (from != scr_lib) { mb_ret = from; mb_depth = depth + 1; }
    mb_push(MB_FIND, "", artist, album);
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
static int same_album(const char *mine, const char *title)
{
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
static int mb_count(void) { mbpage_t *p = mb_cur(); return p ? p->n : 0; }
static int mb_row_h(const model_t *m) { return !mb_view(m->kind) ? 0 : m->arg == MB_ALBUM ? 44 : 64; }
static int mb_playall(const model_t *m) { (void)m; return 0; }   /* « Tout lire » est dans l'en-tete de l'album */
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
static void mb_play_all(void)
{
    mbpage_t *p = mb_cur();
    int i = 0;
    while (p && i < p->n && !p->row[i].local) i++;
    int n = mb_play_from(i);
    if (n) toast_n(TN_PLAY, n);
}
/* cet album est-il sur le serveur ? une recherche, puis la liste de ses titres. Renvoie 1 quand elle vient d'arriver */
static int mb_nv_find(const char *key, const char *title, const char *artist, const char *alt, int skip)
{
    if (!src_on[SRC_NV] || !nv_configured()) return 0;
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
    if (!p || p->state == MS_LOADING) p = mb_page(MB_OF, key, "");
    mb_nv_find(key, LS(lib, al->name), LS(lib, al->artist), p->artist, 0);
    int sig = 1 + p->state * 8 + (mb_nv.step == 2 && !strcmp(mb_nv.key, key));
    if (sig == xa.sig) return;
    xa.sig = sig;
    int had = xa.n;
    xa_build(p, key);
    if (!had && !xa.n) return;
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
static uint32_t xa_ms(const model_t *m) { uint32_t s = 0; for (int i = 0; i < xa_n(m); i++) s += xa.r[i].ms; return s; }
static void mb_nv_tick(void)
{
    xa_tick();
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
    if (src_on[SRC_JAM]) it[n++] = (gc_t){g, "Jamendo", S_MB_JAM, 0, 0};
    if (src_on[SRC_AU]) it[n++] = (gc_t){w, "Audius", S_MB_AU, 0, 0};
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
static void own_sheet(own_t o)                                   /* appui long sur un titre possede */
{
    const track_t *t = &o.l->tr[o.ti];
    if (lib_is_online(LS(o.l, t->path))) { jm_track_sheet(o.l, o.ti); return; }
    int *a = malloc(sizeof(int));
    if (!a) return;
    *a = o.ti;
    cx_set(o.l, a, 1, LS(o.l, t->title));
    gc_t it[4] = {{IC_PLAY, tr("Lire"), S_PLAY, 0, 0}, {IC_NEXT, tr("Lire ensuite"), S_NEXT, 0, 0}, {IC_END, tr("En dernier"), S_END, 0, 0}, {IC_ADD, tr("Playlist…"), S_TOPL, 0, 0}};
    sheet_open(LS(o.l, t->title), LS(o.l, t->artist), it, 4);
}
static void mb_act(int i, int which)                             /* appui long */
{
    mbpage_t *p = mb_cur();
    own_t o = {NULL, 0};
    if (which != RA_HOLD || !p || i >= p->n || p->row[i].type != MR_TRACK) return;
    if (mb_have(&p->row[i], p->artist, stk[depth - 1].title, mb_album_local(p), p->key, &o.l, &o.ti)) own_sheet(o);
    else mb_track_menu(mb_song(&p->row[i]), p->artist, stk[depth - 1].title);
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
/* niveau i du fil d'Ariane : le nom de l'artiste est deja le titre de la page */
static const char *mb_crumb(int i)
{
    const model_t *m = &stk[i];
    if (!mb_view(m->kind) || m->arg == MB_ALBUM) return m->title;
    return m->arg == MB_LIST ? tr("Autres artistes") : tr("Fiche artiste");
}
static int mb_other_btn(const model_t *m)
{
    mbpage_t *p = mb_view(m->kind) ? mb_cur() : NULL;
    return p && p->isartist && p->others;
}
static int by_local(const void *a, const void *b)
{
    const mbrow_t *x = a, *y = b;
    return x->local != y->local ? y->local - x->local : x->ord - y->ord;
}
static void mb_sub(char *o, size_t n)
{
    mbpage_t *p = mb_cur();
    snprintf(o, n, "%s", p && p->n && !p->isartist && p->kind != MB_ALBUM ? tr("Quel artiste ?") : "");
}
static void mb_message(const char **t, int *wait)
{
    const model_t *m = &stk[depth];
    mbpage_t *p = mb_cur();
    if (lv_screen_active() == scr_lib && (!p || p->state == MS_LOADING)) p = mb_page(m->arg, mb_key(m), m->oid);
    int s = p ? p->state : MS_LOADING;
    *wait = s == MS_LOADING;
    *t = s == MS_OFFLINE ? tr("Hors ligne\nToucher pour réessayer")
       : s == MS_ERR ? tr("MusicBrainz est débordé\nToucher pour réessayer")
       : s == MS_OK && !p->n && !p->isartist ? (m->arg == MB_ALBUM ? tr("Rien à afficher") : tr("Artiste absent de MusicBrainz")) : "";
}
static void mb_retry_cur(void)
{
    mbpage_t *p = mb_cur();
    if (!p || (p->state != MS_OFFLINE && p->state != MS_ERR)) return;
    mb_retry(p->kind, p->key);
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
#define XA_MARK_X 226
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
    char c[24] = "";
    if (!p || i >= p->n) { row_set(v->row[slot], "", "", "", 0); return; }
    const mbrow_t *r = &p->row[i];
    if (r->type == MR_TRACK && r->ms) fmt_dur(c, sizeof c, r->ms);
    row_set(v->row[slot], r->a, r->b, c, 0);
    row_mark(v, slot, r->local ? r->local == 2 ? BI_NAVI : BI_CARD : -1, r->type == MR_TRACK ? SW - 66 - BICON_PX + 6 : SW - 12 - BICON_PX - 6);
}
/* lignes ajoutees : lisible (Navidrome, ou ailleurs sur la carte), sinon grisee */
static void xa_fill(vlist_t *v, int slot, int i)
{
    const xrow_t *x = &xa.r[i];
    char c[24] = "";
    const char *path = x->o.l ? LS(x->o.l, x->o.l->tr[x->o.ti].path) : "";
    if (x->ms) fmt_dur(c, sizeof c, x->ms);
    row_set(v->row[slot], x->a, LS(lib, lib->albs[xa.ai].artist), c, cur.path[0] && !strcmp(cur.path, path));
    if (!x->o.l) theme_text(lv_obj_get_child(v->row[slot], 0), T_TX2);
    row_mark(v, slot, x->o.l ? x->o.l == lib ? BI_CARD : BI_NAVI : -1, XA_MARK_X);
}
static int mb_thumb_of(int i, const char **p, const char **al, const char **ar)
{
    mbpage_t *pg = mb_cur();
    if (!pg || i >= pg->n || pg->row[i].type != MR_ALBUM) return 0;
    *p = pg->row[i].url; *al = *ar = "";
    return 52;
}

/* ---- QR code : le lien s'ouvre sur le telephone */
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
static char mb_mid_url[160];                                    /* pochette attendue */
static lv_obj_t *mb_mid_box;
static void mb_link_cb(lv_event_t *e)
{
    static const char *const NAME[] = {N_("Site officiel"), "Bandcamp", "SoundCloud", "YouTube", "Instagram", "Spotify", "Facebook", "Wikipedia", "Discogs", "Last.fm", "TikTok", "X"};
    mbpage_t *p = mb_cur();
    int k = (int)(intptr_t)lv_event_get_user_data(e);
    if (p && k < p->nlink) qr_open(tr(NAME[p->link[k].icon]), p->link[k].url);
}
static void mb_reshow(void *u) { (void)u; if (mb_view(stk[depth].kind)) model_show(); }
static void mb_more_cb(lv_event_t *e)
{
    (void)e;
    mb_more = !mb_more;
    stk[depth].scroll = lv_obj_get_scroll_y(vl.obj);
    lv_async_call(mb_reshow, NULL);              /* l'en-tete touche va etre refait */
}
static void mb_all_cb(lv_event_t *e) { (void)e; mb_play_all(); }
static void mb_others_cb(lv_event_t *e)
{
    (void)e;
    char name[96];
    snprintf(name, sizeof name, "%s", stk[depth].title);
    mb_push(MB_LIST, "", name, "");
}
static void mb_build(void)
{
    l_mb_btn = obj(scr_lib, SW - 12 - 48, 106, 48, 48);
    lv_obj_t *in = fbox(l_mb_btn, 2, 2, 44, 44, F_SF, LV_RADIUS_CIRCLE);
    lv_obj_add_flag(in, LV_OBJ_FLAG_CLICKABLE);
    theme_pressed(in, F_SFHI);
    lv_obj_add_event_cb(in, mb_others_cb, LV_EVENT_CLICKED, NULL);
    bicon(in, 10, 10, BI_OTHERS, 0);
    vis(l_mb_btn, 0);
}
static int text_h(const char *t, const lv_font_t *f, int w)
{
    lv_point_t sz;
    lv_text_get_size(&sz, t, f, 0, 0, w, LV_TEXT_FLAG_NONE);
    return sz.y;
}
static void mb_mid_show(void)                                    /* pochette de l'album, des qu'elle est la */
{
    if (!mb_mid_url[0] || !mb_mid_box) return;
    if (!mb_mid && !(mb_mid = malloc(MID_PX * MID_PX * 2))) return;
    int rc = jm_thumb(mb_mid_url, mb_mid);
    if (rc != 1) return;
    mb_mid_url[0] = 0;
    lv_image_dsc_t *d = &mb_mid_dsc;
    memset(d, 0, sizeof *d);
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565;
    d->header.w = MID_PX; d->header.h = MID_PX; d->header.stride = MID_PX * 2;
    d->data_size = MID_PX * MID_PX * 2;
    d->data = (const uint8_t *)mb_mid;
    lv_obj_t *im = lv_image_create(mb_mid_box);
    lv_image_set_src(im, d);
}
static int mb_head_artist(const mbpage_t *p)
{
    int y = 0, x = 12;
    for (int k = 0; k < 4 && p->genre[k][0]; k++) {              /* pastilles : ce qui tient sur une ligne */
        int w = (int)lv_text_get_width(p->genre[k], strlen(p->genre[k]), f13, 0) + 20;
        if (x + w > SW - 12) break;
        lv_obj_t *c = fbox(mb_hd, x, y, w, 26, F_SF, 13);
        lbt(c, f13, T_TX, 0, (26 - lv_font_get_line_height(f13)) / 2, w, CENTER, p->genre[k]);
        x += w + 6;
    }
    if (x > 12) y += 26 + 10;
    if (p->desc[0]) {
        int full = text_h(p->desc, f13, SW - 24), cut = 4 * lv_font_get_line_height(f13), h = mb_more || full <= cut + lv_font_get_line_height(f13) ? full : cut;
        lv_obj_t *l = lbt(mb_hd, f13, T_TX2, 12, y, SW - 24, LEFT, p->desc);
        lv_label_set_long_mode(l, h < full ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
        lv_obj_set_height(l, h);
        if (full > cut + lv_font_get_line_height(f13)) {
            lv_obj_add_flag(l, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(l, mb_more_cb, LV_EVENT_CLICKED, NULL);
        }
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
static int mb_head_album(const mbpage_t *p)
{
    const int x = 12 + MID_PX + 14, w = SW - 12 - x;
    int y = 0;
    char b[96], d[24];
    uint64_t ms = 0;
    mb_mid_box = fbox(mb_hd, 12, 0, MID_PX, MID_PX, F_SF, 0);
    snprintf(mb_mid_url, sizeof mb_mid_url, "https://coverartarchive.org/release-group/%s/front-250#mid", p->key);
    mb_mid_show();
    lbt(mb_hd, f16, T_TX, x, y, w, LEFT, p->artist);
    y += lv_font_get_line_height(f16) + 4;
    int yy = 0, mo = 0, dd = 0;
    sscanf(p->date, "%d-%d-%d", &yy, &mo, &dd);
    if (dd && (i18n_lang() == LANG_FR || i18n_lang() == LANG_ES || i18n_lang() == LANG_IT)) snprintf(d, sizeof d, "%02d/%02d/%04d", dd, mo, yy);
    else snprintf(d, sizeof d, "%s", p->date);
    snprintf(b, sizeof b, "%s%s%.40s", d, d[0] && p->label[0] ? " · " : "", p->label);
    if (b[0]) { lbt(mb_hd, f13, T_TX2, x, y, w, LEFT, b); y += lv_font_get_line_height(f13) + 2; }
    for (int i = 0; i < p->n; i++) ms += p->row[i].ms;
    if (ms) snprintf(b, sizeof b, "%s · %d min", trc(p->n, "%d titre", "%d titres"), (int)((ms + 30000) / 60000));
    else snprintf(b, sizeof b, "%s", trc(p->n, "%d titre", "%d titres"));
    lbt(mb_hd, f13, T_TX2, x, y, w, LEFT, b);
    if (mb_album_local(p) >= 0 || (mb_nv.step == 2 && !strcmp(mb_nv.key, p->key))) {
        lv_obj_t *t = fbox(mb_hd, x, MID_PX - 32, 104, 32, F_ACC, 16);
        lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(t, 6);
        lv_obj_add_event_cb(t, mb_all_cb, LV_EVENT_CLICKED, NULL);
        ico(t, tr("Tout lire"), f16, T_ON, 0, 0, 104, 32);
    }
    return MID_PX + 8;
}
/* refait l'en-tete de la page affichee et classe ses lignes ; appele par model_show, avant la liste */
static void mb_header(void)
{
    static char shown[MB_KEY];
    const model_t *m = &stk[depth];
    if (mb_hd) lv_obj_delete(mb_hd);
    mb_hd = mb_mid_box = NULL;
    mb_mid_url[0] = 0;
    vl.y0 = vl.tcut = 0;
    vl.center_solo = mb_view(m->kind);
    if (xa_n(m)) vl.tcut = 14;
    mbpage_t *p = mb_view(m->kind) ? mb_cur() : NULL;
    if (!p || p->state != MS_OK) return;
    if (strcmp(shown, p->key)) { mb_more = 0; snprintf(shown, sizeof shown, "%s", p->key); }
    if (p->isartist) {
        for (int i = 0; i < p->n; i++) p->row[i].local = mb_local(p->artist, m->title, p->row[i].a) >= 0;
        if (p->n) qsort(p->row, (size_t)p->n, sizeof *p->row, by_local);     /* ceux de la carte d'abord */
    } else if (p->kind != MB_ALBUM || !p->n) return;
    else {
        int ai = mb_album_local(p), ti;
        lib_t *l;
        for (int i = 0; i < p->n; i++) p->row[i].local = mb_have(&p->row[i], p->artist, stk[depth - 1].title, ai, p->key, &l, &ti);
        vl.tcut = 26;
    }
    mb_hd = obj(vl.obj, 0, 0, SW, 10);
    lv_obj_add_flag(mb_hd, LV_OBJ_FLAG_SCROLL_CHAIN_VER | LV_OBJ_FLAG_EVENT_BUBBLE);
    vl.y0 = p->isartist ? mb_head_artist(p) : mb_head_album(p);
    lv_obj_set_height(mb_hd, vl.y0 ? vl.y0 : 1);
    lv_obj_set_style_image_recolor(lv_obj_get_child(lv_obj_get_child(l_mb_btn, 0), 0), lv_color_hex(theme_cur()->text), 0);
}
static void mb_click(int i)
{
    mbpage_t *p = mb_cur();
    if (!p || i >= p->n) return;
    mbrow_t r = p->row[i];                                       /* copie : la nouvelle page peut chasser celle-ci */
    char name[96];
    snprintf(name, sizeof name, "%s", stk[depth].title);
    switch (r.type) {
    case MR_TRACK: if (r.local) mb_play_from(i); else mb_track_menu(mb_song(&r), p->artist, stk[depth - 1].title); break;
    case MR_ALBUM: mb_push(MB_ALBUM, r.id, r.a, ""); break;
    case MR_NAME: mb_push(MB_FIND, "", r.a, ""); break;
    case MR_ARTIST:                                              /* le choix remplace la fiche de ce nom : pas de niveau en plus */
        mb_choose(name, r.id);
        if (stk[depth].arg == MB_LIST && mb_view(stk[depth - 1].kind)) depth--;
        stk[depth].scroll = 0;
        mb_retry(stk[depth].arg, mb_key(&stk[depth]));
        model_show();
        break;
    }
}
