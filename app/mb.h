/* mb.h : fiches d'artistes et d'albums, d'apres MusicBrainz (donnees ouvertes, sans cle) ; pochettes : Cover Art Archive.
 * Une demande par seconde au plus (regle du service). Le reseau vit dans un fil ; les pages appartiennent au fil de
 * l'interface (mb_page, mb_poll). Une page recue est gardee pour de bon dans DATA_DIR/mb/f (forme compacte, quelques Ko) ;
 * elle ne change que si on la rafraichit. Seule la page d'un tag (MB_TAG) n'est pas gardee. */
#ifndef MB_H
#define MB_H
#include "app.h"

enum { MB_FIND = 1, MB_LIST, MB_ARTIST, MB_ALBUM, MB_OF, MB_TAG };      /* cle : nom ; nom (choix impose) ; identifiant d'artiste ; de groupe de parutions ; « artiste<TAB>album » ; tag */
enum { MS_LOADING = 1, MS_OK, MS_OFFLINE, MS_ERR, MS_NONE };    /* MS_NONE : jamais demandee */
enum { MW_BUSY = 1, MW_MUTE };                                  /* service deborde ; pas de reponse */
enum { MR_ARTIST, MR_ALBUM, MR_TRACK, MR_NAME };
/* icones de icons.h (BICON), dans l'ordre de tools/gen_icons.py */
enum { BI_SITE, BI_BANDCAMP, BI_SOUNDCLOUD, BI_YOUTUBE, BI_INSTAGRAM, BI_SPOTIFY, BI_FACEBOOK, BI_WIKIPEDIA, BI_DISCOGS, BI_LASTFM, BI_TIKTOK, BI_X, BI_CARD, BI_OTHERS, BI_NAVI, BI_WAVE, BI_REFRESH, BI_N };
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
    char key[MB_KEY], artist[96], rg[40];                /* rg : groupe de parutions (pochette) */
    int busy;                                            /* rafraichissement en route : l'ancien contenu reste */
    mbrow_t *row;
    unsigned used, rev;                                  /* rev : change avec le contenu */
} mbpage_t;

/* page en memoire, gardee, ou demandee au service si net (sinon MS_NONE) ; album : aide a departager */
mbpage_t *mb_page(int kind, const char *key, const char *album, int net);
mbpage_t *mb_peek(int kind, const char *key);
void mb_retry(int kind, const char *key, const char *album);         /* redemande tout, l'ancien contenu disparait */
void mb_refresh(int kind, const char *key, const char *album);       /* redemande ; l'ancien contenu reste jusqu'a la reponse */
int  mb_refresh_failed(void);                                        /* MS_OFFLINE ou MS_ERR, une fois ; 0 sinon */
int  mb_retrying(const mbpage_t *p, int *secs);                      /* apres un refus : MW_BUSY ou MW_MUTE, et secondes avant le nouvel essai (0 : en route) ; 0 sinon. p NULL : recuperation a la suite */
int  mb_poll(void);                                                  /* 1 : une page a change */
void mb_choose(const char *name, const char *mbid);                  /* « cet artiste est celui-la » : retenu */

int  mb_stored(const char *artist);                                  /* la fiche de cet artiste est gardee */
int  mb_genres_of(const char *artist, char g[4][32]);                /* tags de sa fiche gardee : leur nombre */
unsigned mb_rev(void);                                               /* change quand une fiche est gardee */

/* Recuperation de plusieurs fiches a la suite, sous les demandes de l'interface. names : « artiste<TAB>album » finis par
 * un zero, a la suite (malloc, repris). */
void mb_scan_start(char *names, int n);
void mb_scan_stop(void);
int  mb_scan_state(int *done, int *total);                           /* 1 : en cours */
int  mb_scan_ended(int *got, int *miss);                             /* une fois, a la fin : MS_OK, MS_OFFLINE, MS_ERR (service sature) ou MS_NONE (arretee) */
#endif
