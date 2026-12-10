/* pool.c : votre pool de blocs de taille fixe (palier 5). Squelette : tout reste à écrire.
 * Contrat exact : src/pool.h et README.md, palier 5. */
#include "pool.h"

int pool_init(struct pool *p, struct arene *a, size_t taille, size_t n)
{
    (void)p;
    (void)a;
    (void)taille;
    (void)n;
    return -1;
}

void *pool_prendre(struct pool *p)
{
    (void)p;
    return NULL;
}

void pool_rendre(struct pool *p, void *bloc)
{
    (void)p;
    (void)bloc;
}
