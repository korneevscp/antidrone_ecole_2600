/* test_arene.c : tests de src/arene.c (palier 5), sous ASan et UBSan. Fourni, ne pas modifier.
 * Valeurs tirées au hasard ; GRAINE=1234 ./test_arene rejoue un tirage. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "arene.h"

int __lsan_do_recoverable_leak_check(void) __attribute__((weak));

static unsigned long long graine;
static int nb_ok, nb_total;

static unsigned long long alea(unsigned long long min, unsigned long long max)
{
    graine ^= graine << 13;
    graine ^= graine >> 7;
    graine ^= graine << 17;
    return min + graine % (max - min + 1);
}

static int verifier(int cond, const char *quoi, const char *raison)
{
    nb_total++;
    nb_ok += cond != 0;
    printf("%s  arène : %s\n", cond ? "OK" : "KO", quoi);
    if (!cond)
        printf("    %s\n", raison);
    return cond;
}

#define EXIGER(cond, raison) do { if (!(cond)) { r = (raison); goto fin; } } while (0)

static size_t a16(size_t n)
{
    return (n + 15) & ~(size_t)15;
}

static void remplir(unsigned char *p, size_t n, unsigned k)
{
    for (size_t i = 0; i < n; i++)
        p[i] = (unsigned char)(k * 7 + i);
}

static int intact(const unsigned char *p, size_t n, unsigned k)
{
    for (size_t i = 0; i < n; i++)
        if (p[i] != (unsigned char)(k * 7 + i))
            return 0;
    return 1;
}

static void t_init(void)
{
    struct arene a;
    size_t t = (size_t)alea(4096, 65536);
    const char *r = NULL;

    EXIGER(arene_init(&a, 0) == -1, "arene_init(&a, 0) doit renvoyer -1");
    EXIGER(arene_init(&a, t) == 0, "arene_init doit renvoyer 0 quand la mémoire est là");
    EXIGER(a.base != NULL && (uintptr_t)a.base % 16 == 0, "base doit être non nulle et multiple de 16");
    EXIGER(a.taille == t && a.pos == 0 && a.pic == 0, "après arene_init : taille vaut la taille demandée, pos et pic 0");
fin:
    verifier(r == NULL, "arene_init", r);
    if (r == NULL)
        arene_liberer(&a);
}

static void t_suite(void)
{
    enum { N = 4096 };
    static unsigned char *p[N];
    static size_t t[N];
    struct arene a;
    size_t taille = (size_t)alea(20000, 60000), k = 0;
    const char *r = NULL;

    if (arene_init(&a, taille) != 0) {
        verifier(0, "blocs servis à la suite", "arene_init a échoué");
        return;
    }
    for (;;) {
        size_t avant = a.pos, n = (size_t)alea(1, 2000);
        p[k] = arene_alloc(&a, n);
        if (p[k] == NULL) {
            EXIGER(a16(n) > taille - avant, "NULL alors qu'il restait assez de place");
            EXIGER(a.pos == avant, "après un NULL, pos ne doit pas changer");
            break;
        }
        EXIGER(p[k] == a.base + avant, "le bloc doit commencer à base + pos");
        EXIGER((uintptr_t)p[k] % 16 == 0, "adresse non multiple de 16");
        EXIGER(a.pos == avant + a16(n), "pos doit avancer de n arrondi au multiple de 16 supérieur");
        EXIGER(a.pic == a.pos, "pic doit suivre pos tant qu'elle monte");
        t[k] = n;
        remplir(p[k], n, (unsigned)k);
        k++;
    }
    for (size_t i = 0; i < k; i++)
        EXIGER(intact(p[i], t[i], (unsigned)i), "un bloc a été écrasé : deux blocs se recouvrent");
    if (taille - a.pos >= 16)
        EXIGER(arene_alloc(&a, (taille - a.pos) & ~(size_t)15) != NULL,
               "la place qui reste (arrondie au multiple de 16 inférieur) doit pouvoir être servie");
fin:
    verifier(r == NULL, "blocs servis à la suite, alignés, jusqu'à épuisement", r);
    arene_liberer(&a);
}

static void t_limites(void)
{
    struct arene a;
    size_t taille = (size_t)alea(1000, 10000), avant;
    const char *r = NULL;

    if (arene_init(&a, taille) != 0) {
        verifier(0, "demandes impossibles", "arene_init a échoué");
        return;
    }
    EXIGER(arene_alloc(&a, (size_t)alea(1, 100)) != NULL, "une petite demande doit réussir");
    avant = a.pos;
    EXIGER(arene_alloc(&a, 0) == NULL, "arene_alloc(a, 0) doit renvoyer NULL");
    EXIGER(arene_alloc(&a, SIZE_MAX) == NULL, "arene_alloc(a, SIZE_MAX) doit renvoyer NULL : l'arrondi à 16 déborde");
    EXIGER(arene_alloc(&a, SIZE_MAX - (size_t)alea(0, 15)) == NULL,
           "une taille proche de SIZE_MAX doit donner NULL : l'arrondi à 16 déborde");
    EXIGER(arene_alloc(&a, SIZE_MAX - 4096 - (size_t)alea(0, 4096)) == NULL,
           "une taille énorme doit donner NULL : pos + taille déborde");
    EXIGER(arene_alloc(&a, taille + 1) == NULL, "une demande plus grande que l'arène doit donner NULL");
    EXIGER(a.pos == avant, "une demande refusée ne doit pas changer pos");
fin:
    verifier(r == NULL, "demandes impossibles refusées (0, SIZE_MAX, trop grand)", r);
    arene_liberer(&a);
}

static void t_vider(void)
{
    struct arene a;
    size_t pic;
    const char *r = NULL;

    if (arene_init(&a, 8192) != 0) {
        verifier(0, "arene_vider", "arene_init a échoué");
        return;
    }
    for (int i = 0; i < 5; i++)
        EXIGER(arene_alloc(&a, (size_t)alea(1, 1000)) != NULL, "arene_alloc a échoué");
    pic = a.pic;
    arene_vider(&a);
    EXIGER(a.pos == 0, "après arene_vider, pos vaut 0");
    EXIGER(a.pic == pic, "arene_vider ne doit pas changer pic");
    EXIGER(arene_alloc(&a, 32) == a.base, "après arene_vider, le bloc suivant est à base");
fin:
    verifier(r == NULL, "arene_vider", r);
    arene_liberer(&a);
}

static void t_agrandir(void)
{
    struct arene a;
    size_t n1 = (size_t)alea(1, 500), n2 = n1 + (size_t)alea(1, 2000), n3 = n2 + (size_t)alea(1, 2000), avant;
    unsigned char *p, *q, *z;
    const char *r = NULL;

    if (arene_init(&a, 65536) != 0) {
        verifier(0, "arene_agrandir", "arene_init a échoué");
        return;
    }
    p = arene_alloc(&a, n1);
    EXIGER(p != NULL, "arene_alloc a échoué");
    remplir(p, n1, 1);
    EXIGER(arene_agrandir(&a, p, n1, n2) == p, "le dernier bloc servi doit grandir sur place");
    EXIGER(a.pos == a16(n2) && intact(p, n1, 1), "dernier bloc agrandi : pos vaut nouvelle arrondie, contenu gardé");
    remplir(p, n2, 2);
    z = arene_alloc(&a, (size_t)alea(1, 100));
    EXIGER(z != NULL, "arene_alloc a échoué");
    avant = a.pos;
    q = arene_agrandir(&a, p, n2, n3);
    EXIGER(q == a.base + avant, "un bloc qui n'est pas le dernier est recopié à base + pos");
    EXIGER(a.pos == avant + a16(n3), "après la copie, pos avance de nouvelle arrondie");
    EXIGER(intact(q, n2, 2), "les ancienne premiers octets doivent être recopiés");
    EXIGER(arene_agrandir(&a, q, n3, n3 / 2) == q && a.pos == avant + a16(n3),
           "nouvelle <= ancienne : renvoie p, rien ne change");
    avant = a.pos;
    EXIGER(arene_agrandir(&a, q, n3, 70000) == NULL && a.pos == avant && intact(q, n2, 2),
           "dernier bloc, place insuffisante : NULL, pos et contenu intacts");
    EXIGER(arene_agrandir(&a, p, n2, SIZE_MAX) == NULL && a.pos == avant,
           "arene_agrandir vers SIZE_MAX : NULL, rien ne change");
    EXIGER(arene_agrandir(&a, NULL, 0, 64) == a.base + avant && a.pos == avant + 64,
           "arene_agrandir(a, NULL, 0, n) se comporte comme arene_alloc(a, n)");
fin:
    verifier(r == NULL, "arene_agrandir (sur place, par copie, refus)", r);
    arene_liberer(&a);
}

static void t_pic(void)
{
    struct arene a;
    size_t max = 0;
    const char *r = NULL;

    if (arene_init(&a, 100000) != 0) {
        verifier(0, "pic", "arene_init a échoué");
        return;
    }
    for (int tour = 0; tour < 6; tour++) {
        int nb = (int)alea(1, 20);
        for (int i = 0; i < nb; i++)
            if (arene_alloc(&a, (size_t)alea(1, 800)) != NULL && a.pos > max)
                max = a.pos;
        EXIGER(a.pic == max, "pic doit valoir la plus grande valeur prise par pos");
        arene_vider(&a);
    }
fin:
    verifier(r == NULL, "pic suit le plus haut niveau atteint", r);
    arene_liberer(&a);
}

static void t_liberer(void)
{
    struct arene a;
    const char *r = NULL;

    if (arene_init(&a, (size_t)alea(100, 5000)) != 0) {
        verifier(0, "arene_liberer", "arene_init a échoué");
        return;
    }
    arene_alloc(&a, 10);
    arene_liberer(&a);
    EXIGER(a.base == NULL && a.taille == 0 && a.pos == 0 && a.pic == 0,
           "après arene_liberer, base vaut NULL et les trois tailles 0");
    arene_liberer(&a);
fin:
    verifier(r == NULL, "arene_liberer", r);
}

int main(void)
{
    const char *g = getenv("GRAINE");

    setvbuf(stdout, NULL, _IOLBF, 0);
    graine = g != NULL ? strtoull(g, NULL, 10) : (unsigned long long)time(NULL) ^ (unsigned long long)getpid() << 16;
    graine = graine * 2654435761u + 1;
    t_init();
    t_suite();
    t_limites();
    t_vider();
    t_agrandir();
    t_pic();
    t_liberer();
    if (__lsan_do_recoverable_leak_check != NULL
        && !verifier(__lsan_do_recoverable_leak_check() == 0, "aucune fuite",
                     "un bloc n'est jamais rendu : arene_liberer doit appeler free (rapport LeakSanitizer)")) {
        printf("arène : %d / %d\n", nb_ok, nb_total);
        fflush(stdout);
        _exit(1);   /* sans la recherche de fuites de la sortie, qui les signalerait deux fois */
    }
    printf("arène : %d / %d\n", nb_ok, nb_total);
    return nb_ok == nb_total ? 0 : 1;
}
