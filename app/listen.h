/* listen.h : les ecoutes, gardees sur la carte SD (LS_FILE, une ligne de texte par ecoute), et les styles de musique qui
 * servent au Mix et aux Suggestions. Tout appartient au fil de l'interface. */
#ifndef LISTEN_H
#define LISTEN_H
#include <stdint.h>

#ifndef LS_DIR
#define LS_DIR "/mnt/sd_0/Tierce"
#endif
#define LS_FILE LS_DIR "/ecoutes.tsv"        /* date (s), chemin, artiste, titre, album, styles « a, b » */

/* styles d'un titre ou d'un artiste : familles larges (bits de LF_*) et noms precis */
#define STY_MAX 6
typedef struct { uint32_t fam; int n; char t[STY_MAX][28]; } sty_t;
enum { LF_POP, LF_ROCK, LF_ELECTRO, LF_HIPHOP, LF_RNB, LF_INDIE, LF_DANCE, LF_JAZZ, LF_BLUES, LF_CLASSICAL, LF_AMBIENT, LF_CHILL, LF_FOLK, LF_FUNK,
       LF_REGGAE, LF_METAL, LF_PUNK, LF_COUNTRY, LF_LATIN, LF_WORLD, LF_SOUNDTRACK, LF_N };
uint32_t sty_fam(const char *name);                          /* familles d'un nom de style, en clair (« dream pop ») */
void     sty_add(sty_t *s, const char *names);               /* « Hip-Hop/Rap, Pop » : separes par , ; / | */
float    sty_sim(const sty_t *a, const sty_t *b);            /* 0 : rien en commun ; 1 : meme famille ; au-dela : styles precis communs */

typedef struct { const char *name, *styles; float w; int n; uint32_t last; } ls_art_t;      /* w : ecoutes, les anciennes comptent moins */

/* a chaque tour de boucle : 1 une fois par titre, quand la moitie (ou 4 min) a ete entendue */
int  ls_tick(const char *path, int playing, uint32_t pos_ms, uint32_t dur_ms);
void ls_load(int card);                                      /* card : la carte est montee ; relit le fichier */
void ls_add(int card, const char *path, const char *artist, const char *title, const char *album, const char *styles);      /* sans carte : ecrit plus tard */
void ls_flush(int card);
void ls_seed(const char *artist, const char *title, const char *styles);      /* ancien historique : compte en memoire, jamais ecrit */
uint32_t ls_key(const char *artist);                         /* meme valeur pour deux ecritures d'un artiste (casse, invites) */
int  ls_fresh(void);                                         /* 1 une fois apres chaque lecture du fichier */
int  ls_total(void);                                         /* ecoutes du fichier (et en attente) */
int  ls_track_n(const char *artist, const char *title);
const ls_art_t *ls_artist(const char *name);                 /* NULL : jamais ecoute ; l'artiste principal d'une liste compte */
int  ls_artists(const ls_art_t **v);
#endif
