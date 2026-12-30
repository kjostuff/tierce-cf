/* mb.h : fiches d'artistes et d'albums, d'apres MusicBrainz (donnees ouvertes, sans cle) ; pochettes : Cover Art Archive.
 * Une demande par seconde au plus (regle du service). Le reseau vit dans un fil ; les pages appartiennent au fil de
 * l'interface (mb_page, mb_poll). Les reponses sont gardees dans DATA_DIR/mb (30 jours, 2 Mo au plus). */
#ifndef MB_H
#define MB_H
#include "app.h"

enum { MB_FIND = 1, MB_LIST, MB_ARTIST, MB_ALBUM, MB_OF };      /* cle : nom ; nom (choix impose) ; identifiant d'artiste ; de groupe de parutions ; « artiste<TAB>album » */
enum { MS_LOADING = 1, MS_OK, MS_OFFLINE, MS_ERR };
enum { MR_ARTIST, MR_ALBUM, MR_TRACK, MR_NAME };
/* icones de icons.h (BICON), dans l'ordre de tools/gen_icons.py */
enum { BI_SITE, BI_BANDCAMP, BI_SOUNDCLOUD, BI_YOUTUBE, BI_INSTAGRAM, BI_SPOTIFY, BI_FACEBOOK, BI_WIKIPEDIA, BI_DISCOGS, BI_LASTFM, BI_TIKTOK, BI_X, BI_CARD, BI_OTHERS, BI_NAVI, BI_WAVE, BI_N };
#define MB_LINKS 7                       /* une rangee de l'ecran */
#define MB_ROWS_MAX 340
#define MB_KEY 200

typedef struct { int type, ord, local; uint32_t ms; char a[128], b[96], id[40], url[128]; } mbrow_t;
typedef struct {
    int kind, state, n, isartist;                        /* isartist : fiche (MB_FIND a pu aboutir a une liste de choix) */
    int others, nlink;                                   /* others : ouverte par son nom, d'autres peuvent le porter */
    struct { int icon; char url[128]; } link[MB_LINKS];
    char desc[640], genre[4][32];                        /* desc : debut de l'article Wikipedia, sinon la precision de MusicBrainz */
    char label[96], date[12];                            /* album */
    char key[MB_KEY], artist[96];
    mbrow_t *row;
    unsigned used;
} mbpage_t;

mbpage_t *mb_page(int kind, const char *key, const char *album);    /* page en memoire ou demande lancee ; album : aide a departager */
mbpage_t *mb_peek(int kind, const char *key);
void mb_retry(int kind, const char *key);
int  mb_poll(void);                                                  /* 1 : une page a change */
void mb_choose(const char *name, const char *mbid);                  /* « cet artiste est celui-la » : retenu */
void mb_cache_clear(void);                                           /* les choix sont gardes */
#endif
