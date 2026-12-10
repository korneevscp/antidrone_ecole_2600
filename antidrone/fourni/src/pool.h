/* pool.h : pool de blocs de taille fixe d'antidrone (palier 5).
 * Fourni, NE PAS MODIFIER : les tests du pool l'utilisent tel quel.
 * Vous écrivez les trois fonctions dans src/pool.c. Règles exactes : README.md, palier 5. */
#ifndef POOL_H
#define POOL_H

#include <stddef.h>
#include "arene.h"

struct pool {
    unsigned char *zone;   /* les n blocs, pris d'un coup dans l'arène */
    size_t taille;         /* taille d'un bloc : multiple de 16, au moins 16 */
    size_t n;              /* nombre de blocs */
    void *libre;           /* premier bloc libre ; chaque bloc libre contient l'adresse du suivant */
    size_t pris;           /* nombre de blocs pris maintenant */
    size_t pic;            /* plus grande valeur prise par pris */
};

/* Prend dans l'arène a la place de n blocs de taille octets (taille arrondie au multiple de 16
 * supérieur, au moins 16). Tous les blocs sont libres ; pris et pic valent 0.
 * Renvoie 0 ; ou -1, sans rien prendre, si taille ou n vaut 0 ou si l'arène manque de place. */
int pool_init(struct pool *p, struct arene *a, size_t taille, size_t n);

/* Renvoie un bloc libre et le retire de la liste libre, ou NULL s'il n'y en a plus. */
void *pool_prendre(struct pool *p);

/* Remet le bloc dans la liste libre. Sans effet si bloc vaut NULL. */
void pool_rendre(struct pool *p, void *bloc);

#endif
