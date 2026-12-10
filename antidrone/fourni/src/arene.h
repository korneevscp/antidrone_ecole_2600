/* arene.h : allocateur en arène de antidrone (palier 5).
 * Fourni, NE PAS MODIFIER : tests/test_arene.c l'utilise tel quel.
 * Vous écrivez les cinq fonctions dans src/arene.c. Règles exactes : README.md, palier 5. */
#ifndef ARENE_H
#define ARENE_H

#include <stddef.h>

struct arene {
    unsigned char *base;   /* début de la zone, aligné sur 16 */
    size_t taille;         /* taille de la zone, en octets */
    size_t pos;            /* octets déjà servis depuis base */
    size_t pic;            /* plus grande valeur prise par pos */
};

/* Réserve la zone : un seul malloc (ou un mmap) de taille octets.
 * Renvoie 0 ; ou -1 si taille vaut 0 ou si la mémoire manque (base vaut alors NULL). */
int arene_init(struct arene *a, size_t taille);

/* Sert n octets, à l'adresse base + pos, puis avance pos de n arrondi au multiple de 16
 * supérieur. Renvoie NULL, sans rien changer, si n vaut 0 ou si la place manque. */
void *arene_alloc(struct arene *a, size_t n);

/* Agrandit le bloc p, servi avec la taille ancienne, à la taille nouvelle.
 * p == NULL : comme arene_alloc(a, nouvelle). nouvelle <= ancienne : renvoie p.
 * Si p est le dernier bloc servi, il grandit sur place et l'on renvoie p.
 * Sinon : nouveau bloc, copie des ancienne premiers octets, et l'on renvoie le nouveau.
 * Place insuffisante : NULL, et p reste valide et intact. */
void *arene_agrandir(struct arene *a, void *p, size_t ancienne, size_t nouvelle);

/* Oublie tous les blocs : pos revient à 0 ; pic ne change pas. */
void arene_vider(struct arene *a);

/* Rend la zone au système et remet les quatre champs à 0 (base à NULL).
 * Sans effet si base vaut déjà NULL. */
void arene_liberer(struct arene *a);

#endif
