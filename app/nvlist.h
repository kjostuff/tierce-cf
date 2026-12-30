/* nvlist.h : dernieres listes recues du serveur Navidrome, gardees sur la carte pour etre montrees sans attendre.
 * Le serveur reste toujours interroge ensuite. Un fichier par page et par compte ; ni adresse, ni identifiant, ni jeton dedans. */
#ifndef NVLIST_H
#define NVLIST_H
#include <stddef.h>
#include <stdint.h>
#ifndef NVL_DIR
#define NVL_DIR "/mnt/sd_0/Tierce/navidrome"
#endif
uint64_t nvl_sum(const char *b, size_t n);                                    /* jamais 0 */
char *nvl_read(uint32_t account, int kind, const char *tag, size_t *len, uint64_t *sum);      /* malloc, termine par 0 ; NULL : absent ou abime */
void nvl_write(uint32_t account, int kind, const char *tag, const char *b, size_t n, uint64_t sum);
void nvl_clear(void);                                                         /* le compte a change */
#endif
