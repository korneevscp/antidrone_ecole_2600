/* arene.c : votre allocateur en arène (palier 5). Le contrat est dans arene.h. */
#include <stdlib.h>
#include "arene.h"

int arene_init(struct arene *a, size_t taille)
{
    (void)a;
    (void)taille;
    return -1;
}

void *arene_alloc(struct arene *a, size_t n)
{
    (void)a;
    (void)n;
    return NULL;
}

void *arene_agrandir(struct arene *a, void *p, size_t ancienne, size_t nouvelle)
{
    (void)a;
    (void)p;
    (void)ancienne;
    (void)nouvelle;
    return NULL;
}

void arene_vider(struct arene *a)
{
    (void)a;
}

void arene_liberer(struct arene *a)
{
    (void)a;
}
