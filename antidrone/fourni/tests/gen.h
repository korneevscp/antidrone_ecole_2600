/* gen.h : générateur d'enregistrements I/Q pour antidrone. Fourni, ne pas modifier.
 *
 * Un enregistrement est une « scène » : du bruit dont la puissance varie lentement,
 * et des segments où un émetteur est allumé (une porteuse, une note en FM, une impulsion
 * OOK, un symbole FSK). gen_ecrire() la transforme en fichier .sdr ou .cu8.
 * La scène garde la vérité (positions, codes, notes) : c'est elle que les tests comparent
 * à la sortie de antidrone. */
#ifndef GEN_H
#define GEN_H

#include <stddef.h>
#include <stdint.h>

#define GEN_MAX_SEG    2048
#define GEN_MAX_TRAME  64
#define GEN_EXCURSION  5000.0      /* FM : excursion de fréquence, Hz */
#define GEN_FSK_DELTA  25000.0     /* FSK : écart de fréquence des deux tons, Hz */

struct gen_alea {
    uint64_t s;
};

struct gen_seg {
    uint64_t debut, fin;    /* échantillons [debut, fin) */
    double amp;             /* amplitude, 1.0 = pleine échelle */
    double freq;            /* fréquence par rapport à fc, Hz */
    double note;            /* FM : fréquence de la note, Hz ; 0 sans FM */
    double p_mesuree;       /* rempli par gen_ecrire : puissance moyenne mesurée (linéaire) */
};

struct gen_trame {          /* vérité d'une trame OOK ou FSK complète */
    uint64_t debut;         /* premier échantillon du préambule */
    uint32_t code;          /* 24 bits */
    uint32_t somme;         /* 8 bits, telle qu'émise */
    int ok;                 /* 1 si la somme émise est juste */
};

struct gen_scene {
    uint32_t fe;
    uint64_t fc;
    uint64_t nb_ech;
    double bruit_debut, bruit_fin;   /* puissance du bruit, dBFS ; varie linéairement en dB */
    size_t nb_seg;
    struct gen_seg seg[GEN_MAX_SEG];
    size_t nb_meta;
    char meta[4][80];
    size_t nb_trames;
    struct gen_trame trames[GEN_MAX_TRAME];
};

/* Tirages pseudo-aléatoires reproductibles (splitmix64). */
void gen_graine(struct gen_alea *a, uint64_t g);
uint64_t gen_u64(struct gen_alea *a);
double gen_reel(struct gen_alea *a, double min, double max);
long gen_entier(struct gen_alea *a, long min, long max);

/* Scènes. rallonge : secondes de bruit seul ajoutées à la fin. */
void gen_rafales(struct gen_scene *s, struct gen_alea *a, double rallonge);
void gen_gros(struct gen_scene *s, struct gen_alea *a, uint64_t octets);
void gen_ook(struct gen_scene *s, struct gen_alea *a, double rallonge);
void gen_appui(struct gen_scene *s, struct gen_alea *a, uint32_t code);
void gen_fm(struct gen_scene *s, struct gen_alea *a, double duree_min);
void gen_tons(struct gen_scene *s, struct gen_alea *a, double rallonge);
void gen_fsk(struct gen_scene *s, struct gen_alea *a);

/* Somme de contrôle d'un code de 24 bits : somme de ses 3 octets, modulo 256. */
uint32_t gen_somme(uint32_t code);

/* Écrit la scène dans chemin : .cu8 brut si le nom finit par .cu8, .sdr sinon.
 * Remplit p_mesuree de chaque segment et, si puissance != NULL, la puissance
 * moyenne de tout le fichier (linéaire). Renvoie 0, ou -1 en cas d'erreur. */
int gen_ecrire(struct gen_scene *s, const char *chemin, uint64_t graine, double *puissance);

/* Fichier .sdr valide et court, aux champs tirés au hasard (voir gen.c). */
struct gen_petit {
    uint32_t fe;
    uint64_t fc;
    uint64_t nb_ech;
    size_t nb_meta;
    char meta[16][1025];
};
int gen_petit_ecrire(const char *chemin, struct gen_alea *a, int cas, struct gen_petit *d);

/* Fichiers piégés : gen_pieges[] liste les noms (terminée par NULL).
 * gen_piege() écrit le piège nom dans chemin, décrit le défaut dans detail
 * et renvoie le code de retour attendu de antidrone (-1 si nom inconnu). */
extern const char *const gen_pieges[];
int gen_piege(const char *nom, const char *chemin, struct gen_alea *a, char *detail, size_t taille);

#endif
