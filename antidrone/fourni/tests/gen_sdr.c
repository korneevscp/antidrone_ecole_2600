/* gen_sdr.c : fabrique des enregistrements I/Q pour tester antidrone à la main.
 * Fourni, ne pas modifier. Construit par make gen_sdr.
 *
 *   ./gen_sdr <scène> <graine> <fichier>          scène : rafales, ook, fm, tons, fsk, gros
 *   ./gen_sdr appuis <graine> <fixe|tournant> <n> <préfixe>
 *   ./gen_sdr piege <nom> <graine> <fichier>
 *   ./gen_sdr pieges                              liste des pièges
 *
 * Le fichier est un .cu8 brut si son nom finit par .cu8, un .sdr sinon.
 * La vérité (ce que antidrone devrait trouver) s'affiche sur la sortie standard. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gen.h"

static struct gen_scene scene;

static int usage(void)
{
    fprintf(stderr, "usage : ./gen_sdr <rafales|ook|fm|tons|fsk|gros> <graine> <fichier>\n"
                    "        ./gen_sdr appuis <graine> <fixe|tournant> <n> <préfixe>\n"
                    "        ./gen_sdr piege <nom> <graine> <fichier>\n"
                    "        ./gen_sdr pieges\n");
    return 1;
}

static double db(double p)
{
    return 10 * log10(p);
}

static void afficher_trames(const struct gen_scene *s)
{
    size_t valides = 0;

    for (size_t i = 0; i < s->nb_trames; i++) {
        const struct gen_trame *t = &s->trames[i];
        printf("trame %zu : %.3f s, code 0x%06x, somme 0x%02x, %s\n", i + 1, (double)t->debut / s->fe,
               (unsigned)t->code, (unsigned)t->somme, t->ok ? "ok" : "fausse");
        valides += (size_t)t->ok;
    }
    printf("trames : %zu, valides : %zu\n", s->nb_trames, valides);
}

static void afficher(const char *type, const struct gen_scene *s, double p)
{
    printf("vérité : fe = %u Hz, %llu échantillons, %.3f s, puissance %.2f dBFS\n", (unsigned)s->fe,
           (unsigned long long)s->nb_ech, (double)s->nb_ech / s->fe, db(p));
    if (strcmp(type, "rafales") == 0 || strcmp(type, "gros") == 0) {
        printf("rafales : %zu\n", s->nb_seg);
        for (size_t i = 0; i < s->nb_seg; i++)
            printf("rafale %zu : début %.3f s, fin %.3f s, puissance %.1f dBFS\n", i + 1,
                   (double)s->seg[i].debut / s->fe, (double)s->seg[i].fin / s->fe, db(s->seg[i].p_mesuree));
    } else if (strcmp(type, "fm") == 0) {
        for (size_t i = 0; i < s->nb_seg; i++)
            printf("note %zu : de %.3f s à %.3f s, %.2f Hz\n", i + 1, (double)s->seg[i].debut / s->fe,
                   (double)s->seg[i].fin / s->fe, s->seg[i].note);
    } else if (strcmp(type, "tons") == 0) {
        for (size_t i = 0; i < s->nb_seg; i++)
            printf("ton %zu : de %.3f s à %.3f s, %+.0f Hz, %.1f dBFS\n", i + 1, (double)s->seg[i].debut / s->fe,
                   (double)s->seg[i].fin / s->fe, s->seg[i].freq, db(s->seg[i].amp * s->seg[i].amp));
    } else {
        afficher_trames(s);
    }
}

static int appuis(int argc, char **argv)
{
    struct gen_alea a;
    uint32_t code;
    int n;

    if (argc != 6 || (strcmp(argv[3], "fixe") != 0 && strcmp(argv[3], "tournant") != 0))
        return usage();
    n = atoi(argv[4]);
    if (n < 1 || n > 99)
        return usage();
    gen_graine(&a, strtoull(argv[2], NULL, 10));
    code = (uint32_t)gen_u64(&a) & 0xFFFFFF;
    for (int i = 1; i <= n; i++) {
        char chemin[4096];
        if (strcmp(argv[3], "tournant") == 0)
            code = (uint32_t)gen_u64(&a) & 0xFFFFFF;
        gen_appui(&scene, &a, code);
        snprintf(chemin, sizeof(chemin), "%s%d.sdr", argv[5], i);
        if (gen_ecrire(&scene, chemin, gen_u64(&a), NULL) != 0) {
            perror(chemin);
            return 1;
        }
        printf("%s : appui %d, code 0x%06x\n", chemin, i, (unsigned)code);
    }
    return 0;
}

int main(int argc, char **argv)
{
    struct gen_alea a;
    double p;

    if (argc == 2 && strcmp(argv[1], "pieges") == 0) {
        for (int i = 0; gen_pieges[i] != NULL; i++)
            printf("%s\n", gen_pieges[i]);
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "appuis") == 0)
        return appuis(argc, argv);
    if (argc == 5 && strcmp(argv[1], "piege") == 0) {
        char detail[256];
        int code;
        gen_graine(&a, strtoull(argv[3], NULL, 10));
        code = gen_piege(argv[2], argv[4], &a, detail, sizeof(detail));
        if (code < 0)
            return usage();
        printf("%s : %s ; code attendu %d\n", argv[4], detail, code);
        return 0;
    }
    if (argc != 4)
        return usage();
    gen_graine(&a, strtoull(argv[2], NULL, 10));
    if (strcmp(argv[1], "rafales") == 0)
        gen_rafales(&scene, &a, 0);
    else if (strcmp(argv[1], "ook") == 0)
        gen_ook(&scene, &a, 0);
    else if (strcmp(argv[1], "fm") == 0)
        gen_fm(&scene, &a, 1.0);
    else if (strcmp(argv[1], "tons") == 0)
        gen_tons(&scene, &a, 0);
    else if (strcmp(argv[1], "fsk") == 0)
        gen_fsk(&scene, &a);
    else if (strcmp(argv[1], "gros") == 0)
        gen_gros(&scene, &a, (uint64_t)256 << 20);
    else
        return usage();
    if (gen_ecrire(&scene, argv[3], gen_u64(&a), &p) != 0) {
        perror(argv[3]);
        return 1;
    }
    afficher(argv[1], &scene, p);
    return 0;
}
