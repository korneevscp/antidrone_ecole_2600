/* verif.c : tests de antidrone, palier par palier. Fourni, ne pas modifier.
 *
 *   ./verif P0 ... ./verif P5     un palier (P1 comprend le budget mémoire)
 *   ./verif MEMOIRE               le budget mémoire seul (gros fichier, antidrone_rapide)
 *   ./verif BONUS                 la commande fsk
 *   ./verif MALLOC <lib.so>       paliers 1 à 4 avec votre my_malloc (LD_PRELOAD)
 *   ./verif TOUT                  tous les paliers, puis le bilan
 *
 * Les tests de P2 à P4, du pool et des leurres arrivent avec la mise à jour du kit.
 * Chaque cas génère ses fichiers au hasard (tests/gen.c), lance antidrone dans un processus
 * fils (10 s et 64 Mio de sortie au plus), puis compare. GRAINE=1234 rejoue un tirage. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "gen.h"

#define BUDGET_KIO 16384                 /* budget mémoire : 16 Mio d'espace d'adressage */
#define GROS_OCTETS ((uint64_t)256 << 20)
#define MAX_LIGNES 4096

static const char *prog = "./antidrone";
static const char *precharge;
static char dossier[512];
static unsigned long long graine;
static struct gen_alea alea;
static struct gen_scene scene;
static int ok_p, total_p;
/* Un test « gratuit » est réussi par un programme qui ne fait rien : refus d'utilisation
 * (code 1), absence de fuite de l'arène. Ils ne comptent que si un autre test du palier passe. */
static int gratuit, gratuits_p;

struct res {
    int code, signal, temps, san;
    char *sortie, *err;
    long rss_kio;
};

/* ---------- affichage ---------- */

__attribute__((format(printf, 2, 3)))
static int verifier(int cond, const char *format, ...)
{
    va_list ap;

    total_p++;
    ok_p += cond != 0;
    gratuits_p += cond != 0 && gratuit;
    printf("%s  ", cond ? "OK" : "KO");
    va_start(ap, format);
    vprintf(format, ap);
    va_end(ap);
    printf("\n");
    return cond;
}

__attribute__((format(printf, 1, 2)))
static void detail(const char *format, ...)
{
    va_list ap;

    printf("    ");
    va_start(ap, format);
    vprintf(format, ap);
    va_end(ap);
    printf("\n");
}

/* ---------- fichiers et processus ---------- */

static void chemin(char *c, size_t n, const char *nom)
{
    snprintf(c, n, "%s/%s", dossier, nom);
}

static char *lire_tout(const char *c, size_t *n)
{
    FILE *f = fopen(c, "rb");
    char *t;
    long l;

    if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (l = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        if (f != NULL)
            fclose(f);
        t = calloc(1, 1);
        if (n != NULL)
            *n = 0;
        return t;
    }
    t = malloc((size_t)l + 1);
    if (t == NULL || fread(t, 1, (size_t)l, f) != (size_t)l) {
        fprintf(stderr, "verif : lecture de %s impossible\n", c);
        exit(2);
    }
    t[l] = '\0';
    fclose(f);
    if (n != NULL)
        *n = (size_t)l;
    return t;
}

static void liberer(struct res *r)
{
    free(r->sortie);
    free(r->err);
    r->sortie = r->err = NULL;
}

/* Lance argv (terminé par NULL). limite_kio > 0 : espace d'adressage borné (sans ASan). */
static void lancer(struct res *r, long limite_kio, int delai_s, char **argv)
{
    char fs[600], fe[600];
    struct timespec t0, t, pause = { 0, 2000000 };
    struct rusage ru;
    int st = 0;
    pid_t pid;

    chemin(fs, sizeof(fs), "sortie.txt");
    chemin(fe, sizeof(fe), "erreurs.txt");
    fflush(stdout);
    pid = fork();
    if (pid < 0) {
        perror("verif : fork");
        exit(2);
    }
    if (pid == 0) {
        struct rlimit rl = { (rlim_t)64 << 20, (rlim_t)64 << 20 };
        int o = open(fs, O_WRONLY | O_CREAT | O_TRUNC, 0644), e = open(fe, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int nul = open("/dev/null", O_RDONLY);
        if (o < 0 || e < 0 || nul < 0)
            _exit(126);
        dup2(nul, 0);
        dup2(o, 1);
        dup2(e, 2);
        setrlimit(RLIMIT_FSIZE, &rl);
        if (limite_kio > 0) {
            rl.rlim_cur = rl.rlim_max = (rlim_t)limite_kio * 1024;
            setrlimit(RLIMIT_AS, &rl);
        }
        if (precharge != NULL)
            setenv("LD_PRELOAD", precharge, 1);
        execv(argv[0], argv);
        _exit(127);
    }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    memset(r, 0, sizeof(*r));
    for (;;) {
        pid_t w = wait4(pid, &st, WNOHANG, &ru);
        if (w == pid)
            break;
        clock_gettime(CLOCK_MONOTONIC, &t);
        if (t.tv_sec - t0.tv_sec >= delai_s) {
            kill(pid, SIGKILL);
            wait4(pid, &st, 0, &ru);
            r->temps = 1;
            break;
        }
        nanosleep(&pause, NULL);
    }
    r->code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    r->signal = WIFSIGNALED(st) ? WTERMSIG(st) : 0;
    r->rss_kio = ru.ru_maxrss;
    r->sortie = lire_tout(fs, NULL);
    r->err = lire_tout(fe, NULL);
    r->san = strstr(r->err, "Sanitizer") != NULL || strstr(r->err, "runtime error") != NULL;
}

static void rapport(const char *err)
{
    const char *p = err;
    int n = 0;

    while (*p != '\0' && n < 40) {
        const char *fin = strchr(p, '\n');
        size_t l = fin ? (size_t)(fin - p) : strlen(p);
        if (strncmp(p, "Shadow bytes around", 19) == 0)
            break;
        if (l > 0) {
            printf("        %.*s\n", (int)l, p);
            n++;
        }
        p += l + (fin != NULL);
    }
}

/* Faux si le programme a planté, dépassé le temps ou déclenché un sanitizer (KO affiché). */
static int propre(const struct res *r, const char *quoi)
{
    if (r->temps)
        verifier(0, "%s : plus de temps que permis, une boucle infinie ?", quoi);
    else if (r->code == 127)
        verifier(0, "%s : %s introuvable, la compilation a-t-elle réussi ?", quoi, prog);
    else if (r->signal == SIGXFSZ)
        verifier(0, "%s : plus de 64 Mio écrits, une boucle infinie ?", quoi);
    else if (r->signal != 0 || r->san || r->code >= 128) {
        verifier(0, "%s : le programme a planté. Rapport (sans le tableau des octets de garde) :", quoi);
        rapport(r->err);
    } else
        return 1;
    return 0;
}

/* Sépare un texte en lignes (le texte est modifié). Renvoie le nombre de lignes. */
static size_t lignes(char *t, char **l, size_t max)
{
    size_t n = 0;

    while (*t != '\0' && n < max) {
        char *fin = strchr(t, '\n');
        l[n++] = t;
        if (fin == NULL)
            break;
        *fin = '\0';
        t = fin + 1;
    }
    return n;
}

/* Compare deux textes ligne à ligne ; affiche la première différence. */
static int meme_texte(const char *quoi, const char *attendu, const char *obtenu)
{
    const char *a = attendu, *o = obtenu;
    int num = 1;

    if (strcmp(attendu, obtenu) == 0)
        return verifier(1, "%s", quoi);
    while (*a != '\0' || *o != '\0') {
        size_t la = strcspn(a, "\n"), lo = strcspn(o, "\n");
        if (la != lo || strncmp(a, o, la) != 0) {
            verifier(0, "%s : ligne %d différente", quoi, num);
            detail("attendu : %.*s", (int)la, a);
            detail("obtenu  : %.*s", (int)lo, o);
            return 0;
        }
        a += la + (a[la] != '\0');
        o += lo + (o[lo] != '\0');
        num++;
    }
    return verifier(0, "%s : différence de fin de ligne (saut de ligne final ?)", quoi);
}

/* Un cas d'erreur : code attendu, rien sur la sortie standard, une ligne « antidrone: ... ». */
static void erreur_attendue(const struct res *r, int code, const char *quoi)
{
    const char *nl;

    if (!propre(r, quoi))
        return;
    nl = strchr(r->err, '\n');
    gratuit = code == 1;
    if (r->code != code)
        verifier(0, "%s : code de retour %d, attendu %d", quoi, r->code, code);
    else if (r->sortie[0] != '\0')
        verifier(0, "%s : la sortie standard doit rester vide en cas d'erreur", quoi);
    else if (strncmp(r->err, "antidrone: ", 8) != 0 || nl == NULL || nl[1] != '\0')
        verifier(0, "%s : la sortie d'erreur doit être une seule ligne commençant par « antidrone: »", quoi);
    else
        verifier(1, "%s : code %d", quoi, code);
    gratuit = 0;
}

static void ecrire_scene(const char *nom, char *c, size_t n)
{
    chemin(c, n, nom);
    if (gen_ecrire(&scene, c, gen_u64(&alea), NULL) != 0) {
        fprintf(stderr, "verif : écriture de %s impossible\n", c);
        exit(2);
    }
}

static const char *fe_texte(uint32_t fe)
{
    static char t[16];

    snprintf(t, sizeof(t), "%u", fe);
    return t;
}

/* Lance prog commande [-e fe] fichier, avec -e si le fichier est un .cu8. */
static void lancer_cmd(struct res *r, const char *commande, const char *fichier, uint32_t fe)
{
    char *argv[6];
    int k = 0;

    argv[k++] = (char *)prog;
    argv[k++] = (char *)commande;
    if (strstr(fichier, ".cu8") != NULL) {
        argv[k++] = "-e";
        argv[k++] = (char *)fe_texte(fe);
    }
    argv[k++] = (char *)fichier;
    argv[k] = NULL;
    lancer(r, 0, 10, argv);
}

/* ---------- palier 0 : format et lecture sûre ---------- */

static void p0_usage(void)
{
    static const struct {
        const char *quoi;
        char *argv[6];
    } cas[] = {
        { "sans argument", { NULL } },
        { "commande inconnue", { "decoder", "x.sdr", NULL } },
        { "info sans fichier", { "info", NULL } },
        { "info avec deux fichiers", { "info", "a.sdr", "b.sdr", NULL } },
        { "extension inconnue (.bin)", { "info", "x.bin", NULL } },
        { "-e sans valeur", { "info", "-e", NULL } },
        { "-e 999 (moins de 1000)", { "info", "-e", "999", "x.cu8", NULL } },
        { "-e 20000001 (plus de 20 000 000)", { "info", "-e", "20000001", "x.cu8", NULL } },
        { "-e 2048k (pas un entier)", { "info", "-e", "2048k", "x.cu8", NULL } },
        { "-e donnée deux fois", { "info", "-e", "1000", "-e", "2000", NULL } },
        { "-n avec info", { "info", "-n", "1024", "x.sdr", NULL } },
        { "option inconnue -z", { "info", "-z", "x.sdr", NULL } },
    };

    for (size_t i = 0; i < sizeof(cas) / sizeof(cas[0]); i++) {
        char *argv[8], quoi[128];
        struct res r;
        int k = 0;

        argv[k++] = (char *)prog;
        for (int j = 0; cas[i].argv[j] != NULL; j++)
            argv[k++] = cas[i].argv[j];
        argv[k] = NULL;
        lancer(&r, 0, 10, argv);
        snprintf(quoi, sizeof(quoi), "utilisation : %s", cas[i].quoi);
        erreur_attendue(&r, 1, quoi);
        liberer(&r);
    }
}

static void info_attendue(char *t, size_t n, const struct gen_petit *d, int sdr)
{
    int k = snprintf(t, n, "format : %s\nversion : %d\nfe : %u Hz\nfc : %llu Hz\néchantillons : %llu\n"
                           "durée : %.3f s\nmétadonnées : %zu\n", sdr ? "sdr" : "cu8", sdr, (unsigned)d->fe,
                     (unsigned long long)d->fc, (unsigned long long)d->nb_ech, (double)d->nb_ech / d->fe, d->nb_meta);
    for (size_t i = 0; i < d->nb_meta; i++)
        k += snprintf(t + k, n - (size_t)k, "méta %zu : %s\n", i + 1, d->meta[i]);
}

static void p0_valides(void)
{
    static const char *const noms[] = { "métadonnées tirées au hasard", "métadonnées tirées au hasard",
                                        "16 métadonnées", "une métadonnée de 1024 octets",
                                        "fe à une borne, fc sur 64 bits" };
    static const int cas[] = { 0, 0, 1, 2, 3 };
    static struct gen_petit d;
    static char attendu[20000];
    char c[600], quoi[160];
    struct res r;

    for (size_t i = 0; i < 5; i++) {
        snprintf(quoi, sizeof(quoi), "info sur un .sdr valide (%s)", noms[i]);
        chemin(c, sizeof(c), "valide.sdr");
        if (gen_petit_ecrire(c, &alea, cas[i], &d) != 0)
            exit(2);
        lancer_cmd(&r, "info", c, 0);
        info_attendue(attendu, sizeof(attendu), &d, 1);
        if (propre(&r, quoi)) {
            if (r.code != 0)
                verifier(0, "%s : code de retour %d, attendu 0 ; sortie d'erreur : %.200s", quoi, r.code, r.err);
            else
                meme_texte(quoi, attendu, r.sortie);
        }
        liberer(&r);
    }
}

static void p0_cu8(void)
{
    struct gen_petit d = { 0 };
    char c[600], attendu[512];
    char *argv[6];
    struct res r;

    for (int k = 0; k < 2; k++) {
        size_t n = (size_t)gen_entier(&alea, 1, 5000);
        FILE *f;
        const char *quoi = k ? "info sur un .cu8 avec -e" : "info sur un .cu8 sans -e (fe par défaut)";

        chemin(c, sizeof(c), "brut.cu8");
        f = fopen(c, "wb");
        for (size_t i = 0; f != NULL && i < 2 * n; i++)
            fputc((int)gen_entier(&alea, 0, 255), f);
        if (f == NULL || fclose(f) != 0)
            exit(2);
        d.fe = k ? (uint32_t)gen_entier(&alea, 1000, 20000000) : 2048000;
        d.nb_ech = n;
        info_attendue(attendu, sizeof(attendu), &d, 0);
        argv[0] = (char *)prog;
        argv[1] = "info";
        if (k) {
            argv[2] = "-e";
            argv[3] = (char *)fe_texte(d.fe);
            argv[4] = c;
            argv[5] = NULL;
        } else {
            argv[2] = c;
            argv[3] = NULL;
        }
        lancer(&r, 0, 10, argv);
        if (propre(&r, quoi)) {
            if (r.code != 0)
                verifier(0, "%s : code de retour %d, attendu 0", quoi, r.code);
            else
                meme_texte(quoi, attendu, r.sortie);
        }
        liberer(&r);
    }
}

static void p0_pieges(void)
{
    char c[600], quoi[400], detail_piege[256];
    struct res r;

    chemin(c, sizeof(c), "absent.sdr");
    lancer_cmd(&r, "info", c, 0);
    erreur_attendue(&r, 2, "fichier inexistant");
    liberer(&r);
    for (int i = 0; gen_pieges[i] != NULL; i++) {
        int code;
        chemin(c, sizeof(c), strncmp(gen_pieges[i], "cu8", 3) == 0 ? "piege.cu8" : "piege.sdr");
        code = gen_piege(gen_pieges[i], c, &alea, detail_piege, sizeof(detail_piege));
        lancer_cmd(&r, "info", c, 2048000);
        snprintf(quoi, sizeof(quoi), "piège %s (%s)", gen_pieges[i], detail_piege);
        erreur_attendue(&r, code, quoi);
        liberer(&r);
    }
}

static void palier0(void)
{
    p0_usage();
    p0_valides();
    p0_cu8();
    p0_pieges();
}

/* ---------- palier 1 : puissance et rafales ---------- */

static double db(double p)
{
    return 10 * log10(p);
}

static void verifier_puissance(const struct res *r, const char *quoi, double attendu)
{
    double v;
    char refait[64];

    if (!propre(r, quoi))
        return;
    if (r->code != 0) {
        verifier(0, "%s : code de retour %d, attendu 0", quoi, r->code);
        return;
    }
    if (sscanf(r->sortie, "puissance : %lf dBFS", &v) != 1) {
        verifier(0, "%s : sortie illisible", quoi);
        detail("attendu : puissance : %.2f dBFS", attendu);
        detail("obtenu  : %.80s", r->sortie);
        return;
    }
    snprintf(refait, sizeof(refait), "puissance : %.2f dBFS\n", v);
    if (strcmp(refait, r->sortie) != 0) {
        verifier(0, "%s : format attendu « puissance : %%.2f dBFS » et une seule ligne", quoi);
        return;
    }
    if (verifier(fabs(v - attendu) <= 0.05, "%s : %.2f dBFS", quoi, v) == 0)
        detail("attendu %.2f dBFS (à 0,05 près) ; l'offset 127,5 ? une somme en float ?", attendu);
}

static void p1_puissance(void)
{
    static const char *const quoi[] = { "puissance d'un .sdr à rafales", "puissance d'un .cu8 (avec -e)",
                                        "puissance d'une porteuse forte (offset 127,5)" };
    char c[600];
    double p;
    struct res r;

    for (int k = 0; k < 3; k++) {
        gen_rafales(&scene, &alea, 0);
        if (k == 2) {
            scene.nb_seg = 1;
            scene.seg[0].debut = 0;
            scene.seg[0].fin = scene.nb_ech;
            scene.seg[0].amp = gen_reel(&alea, 0.3, 0.6);
            scene.seg[0].freq = gen_reel(&alea, -1000, 1000);
        }
        chemin(c, sizeof(c), k == 1 ? "puissance.cu8" : "puissance.sdr");
        if (gen_ecrire(&scene, c, gen_u64(&alea), &p) != 0)
            exit(2);
        lancer_cmd(&r, "puissance", c, scene.fe);
        verifier_puissance(&r, quoi[k], db(p));
        liberer(&r);
    }
}

/* Compare la sortie de rafales à la vérité de la scène. */
static void verifier_rafales(const struct res *r, const char *quoi)
{
    static char *l[MAX_LIGNES];
    size_t n, nb;

    if (!propre(r, quoi))
        return;
    if (r->code != 0) {
        verifier(0, "%s : code de retour %d, attendu 0", quoi, r->code);
        return;
    }
    n = lignes(r->sortie, l, MAX_LIGNES);
    if (n == 0 || sscanf(l[0], "rafales : %zu", &nb) != 1) {
        verifier(0, "%s : la première ligne doit être « rafales : N »", quoi);
        return;
    }
    if (nb != scene.nb_seg || n != nb + 1) {
        verifier(0, "%s : %zu rafales annoncées, %zu lignes de rafale ; attendu %zu", quoi, nb, n - 1, scene.nb_seg);
        for (size_t i = 0; i < scene.nb_seg; i++)
            detail("attendu : rafale %zu : début %.3f s, fin %.3f s", i + 1, (double)scene.seg[i].debut / scene.fe,
                   (double)scene.seg[i].fin / scene.fe);
        return;
    }
    for (size_t i = 0; i < nb; i++) {
        const struct gen_seg *g = &scene.seg[i];
        double d, f, p, td = (double)g->debut / scene.fe, tf = (double)g->fin / scene.fe;
        size_t k;
        char refait[200];

        if (sscanf(l[i + 1], "rafale %zu : début %lf s, fin %lf s, puissance %lf dBFS", &k, &d, &f, &p) != 4) {
            verifier(0, "%s : ligne %zu illisible : %.100s", quoi, i + 2, l[i + 1]);
            return;
        }
        snprintf(refait, sizeof(refait), "rafale %zu : début %.3f s, fin %.3f s, puissance %.1f dBFS", k, d, f, p);
        if (strcmp(refait, l[i + 1]) != 0 || k != i + 1) {
            verifier(0, "%s : ligne %zu, format attendu :", quoi, i + 2);
            detail("attendu : %s", refait);
            detail("obtenu  : %s", l[i + 1]);
            return;
        }
        if (fabs(d - td) > 0.003 || fabs(f - tf) > 0.003 || fabs(p - db(g->p_mesuree)) > 1.0) {
            verifier(0, "%s : rafale %zu mal placée", quoi, i + 1);
            detail("attendu : début %.3f s, fin %.3f s, puissance %.1f dBFS (à 3 ms et 1 dB près)", td, tf,
                   db(g->p_mesuree));
            detail("obtenu  : début %.3f s, fin %.3f s, puissance %.1f dBFS", d, f, p);
            return;
        }
    }
    verifier(1, "%s : %zu rafales", quoi, nb);
}

static void p1_rafales(void)
{
    char c[600], quoi[160];
    struct res r;

    for (int k = 0; k < 4; k++) {
        gen_rafales(&scene, &alea, 0);
        if (k == 3)
            scene.nb_seg = 0;
        ecrire_scene(k == 1 ? "rafales.cu8" : "rafales.sdr", c, sizeof(c));
        snprintf(quoi, sizeof(quoi), "rafales sur %s (%.1f s, bruit de %.0f à %.0f dBFS)",
                 k == 3 ? "du bruit seul" : k == 1 ? "un .cu8" : "un .sdr", (double)scene.nb_ech / scene.fe,
                 scene.bruit_debut, scene.bruit_fin);
        lancer_cmd(&r, "rafales", c, scene.fe);
        verifier_rafales(&r, quoi);
        liberer(&r);
    }
}

static void p1_pieges(void)
{
    static const char *const cmd[] = { "puissance", "rafales" };
    static const char *const pieges[] = { "meta-enorme", "donnees-tronquees" };
    char c[600], quoi[200], d[256];
    struct res r;

    for (int k = 0; k < 2; k++) {
        int code;
        chemin(c, sizeof(c), "piege.sdr");
        code = gen_piege(pieges[k], c, &alea, d, sizeof(d));
        lancer_cmd(&r, cmd[k], c, 0);
        snprintf(quoi, sizeof(quoi), "%s sur le piège %s", cmd[k], pieges[k]);
        erreur_attendue(&r, code, quoi);
        liberer(&r);
    }
}

/* Budget : un fichier de 256 Mio, sans ASan, dans 16 Mio d'espace d'adressage. */
static void memoire(void)
{
    const char *sauve = prog;
    char c[600], quoi[200];
    char *argv[4];
    double p;
    struct res r;

    prog = "./antidrone_rapide";
    gen_gros(&scene, &alea, GROS_OCTETS);
    chemin(c, sizeof(c), "gros.sdr");
    printf("    (génération d'un fichier de 256 Mio, quelques secondes)\n");
    if (gen_ecrire(&scene, c, gen_u64(&alea), &p) != 0) {
        verifier(0, "budget : écriture de %s impossible (place sur le disque ?)", c);
        prog = sauve;
        return;
    }
    argv[0] = (char *)prog;
    argv[2] = c;
    argv[3] = NULL;
    argv[1] = "puissance";
    lancer(&r, BUDGET_KIO, 60, argv);
    snprintf(quoi, sizeof(quoi), "budget : puissance sur 256 Mio en 16 Mio de mémoire");
    verifier_puissance(&r, quoi, db(p));
    if (r.code != 0 && !r.signal && !r.temps)
        detail("sortie d'erreur : %.200s (le fichier entier en mémoire ? une arène trop grande ?)", r.err);
    printf("    pic mémoire mesuré (puissance) : %ld Kio\n", r.rss_kio);
    liberer(&r);
    argv[1] = "rafales";
    lancer(&r, BUDGET_KIO, 60, argv);
    verifier_rafales(&r, "budget : rafales sur 256 Mio en 16 Mio de mémoire");
    printf("    pic mémoire mesuré (rafales) : %ld Kio\n", r.rss_kio);
    liberer(&r);
    unlink(c);
    prog = sauve;
}

static void palier1(void)
{
    p1_puissance();
    p1_rafales();
    p1_pieges();
}

/* ---------- palier 5 : mémoire ---------- */

static void p5_arene(void)
{
    static char *l[MAX_LIGNES];
    char g[32];
    char *argv[2] = { "./test_arene", NULL };
    struct res r;
    size_t n;
    int fini = 0;

    snprintf(g, sizeof(g), "%llu", graine);
    setenv("GRAINE", g, 1);
    lancer(&r, 0, 10, argv);
    n = lignes(r.sortie, l, MAX_LIGNES);
    for (size_t i = 0; i < n; i++) {
        if (strncmp(l[i], "OK  ", 4) == 0 || strncmp(l[i], "KO  ", 4) == 0) {
            gratuit = strstr(l[i], "aucune fuite") != NULL;
            if (!verifier(l[i][0] == 'O', "%s", l[i] + 4) && r.err[0] != '\0')
                rapport(r.err);
            gratuit = 0;
        } else if (strncmp(l[i], "    ", 4) == 0) {
            printf("%s\n", l[i]);
        } else if (strncmp(l[i], "arène : ", 9) == 0) {
            fini = 1;
        }
    }
    if (!fini)
        propre(&r, "test_arene s'est arrêté avant la fin");
    liberer(&r);
}

static void p5_rapport(void)
{
    static const char *const titres[] = { "## Carte mémoire", "## Taille des tampons et des pools",
                                          "## Pic mémoire mesuré", "## Une fuite, trouvée et corrigée",
                                          "## ASan et l'arène" };
    size_t n;
    char *t = lire_tout("RAPPORT_MEMOIRE.md", &n);

    for (size_t i = 0; i < sizeof titres / sizeof titres[0]; i++) {
        const char *p = t;
        int vu = 0;
        size_t l = strlen(titres[i]);
        while ((p = strstr(p, titres[i])) != NULL) {
            if ((p == t || p[-1] == '\n') && (p[l] == '\n' || p[l] == '\0' || p[l] == '\r'))
                vu = 1;
            p += l;
        }
        verifier(vu, "RAPPORT_MEMOIRE.md contient la ligne de titre « %s »", titres[i]);
    }
    free(t);
}

static void palier5(void)
{
    p5_arene();
    p5_rapport();
}

/* Paliers dont les tests arrivent avec la mise à jour du kit (README, section 3). */
static void a_venir(void)
{
}

/* ---------- lancement ---------- */

static void nettoyer(void)
{
    DIR *d = opendir(dossier);
    struct dirent *e;
    char c[1200];

    if (d == NULL)
        return;
    while ((e = readdir(d)) != NULL)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
            snprintf(c, sizeof(c), "%s/%s", dossier, e->d_name);
            unlink(c);
        }
    closedir(d);
    rmdir(dossier);
}

struct palier {
    const char *nom;
    void (*lancer)(void);
    int ok, total;
};

static int passer(struct palier *p, const char *titre)
{
    printf("=== %s : %s ===\n", p->nom, titre);
    if (p->lancer == a_venir) {
        printf("    tests livrés avec la mise à jour du kit du dimanche 13 décembre\n");
        p->ok = p->total = 0;
        return 1;
    }
    ok_p = total_p = gratuits_p = 0;
    p->lancer();
    if (ok_p > 0 && ok_p == gratuits_p) {
        printf("    %d test(s) réussi(s), mais un programme vide les réussit aussi (code 1, aucune fuite) :\n"
               "    ils ne comptent que si un autre test du palier passe\n", ok_p);
        ok_p = 0;
    }
    p->ok = ok_p;
    p->total = total_p;
    printf("%s : %d / %d\n", p->nom, ok_p, total_p);
    return ok_p == total_p;
}

static void palier1_complet(void)
{
    palier1();
    memoire();
}

int main(int argc, char **argv)
{
    static struct palier paliers[] = {
        { "P0", palier0, 0, 0 }, { "P1", palier1_complet, 0, 0 }, { "P2", a_venir, 0, 0 },
        { "P3", a_venir, 0, 0 }, { "P4", a_venir, 0, 0 },          { "P5", palier5, 0, 0 },
    };
    static const char *const titres[] = { "format et lecture sûre", "flux, puissance, rafales, budget mémoire",
                                          "paquets d'identification", "pistes", "carte et alertes",
                                          "mémoire : arène, pool, rapport" };
    const char *g = getenv("GRAINE"), *tmp = getenv("TMPDIR");
    const char *mode = argc > 1 ? argv[1] : "TOUT";
    int tout_ok = 1, trouve = 0;
    char cible[4200];

    setvbuf(stdout, NULL, _IOLBF, 0);
    graine = g != NULL ? strtoull(g, NULL, 10) : (unsigned long long)time(NULL) ^ (unsigned long long)getpid() << 16;
    gen_graine(&alea, graine);
    snprintf(dossier, sizeof(dossier), "%s/antidrone-test.XXXXXX", tmp != NULL ? tmp : "/tmp");
    if (mkdtemp(dossier) == NULL) {
        perror("verif : mkdtemp");
        return 2;
    }
    snprintf(cible, sizeof(cible), "%s", mode);
    for (char *p = cible; *p; p++)
        *p = (char)(*p >= 'A' && *p <= 'Z' ? *p - 'A' + 'a' : *p);
    printf("graine : %llu\n", graine);
    for (int i = 0; i < 6; i++)
        if (strcmp(mode, "TOUT") == 0 || strcmp(mode, paliers[i].nom) == 0) {
            trouve = 1;
            tout_ok &= passer(&paliers[i], titres[i]);
        }
    if (strcmp(mode, "MEMOIRE") == 0) {
        struct palier p = { "MEMOIRE", memoire, 0, 0 };
        trouve = 1;
        tout_ok = passer(&p, "budget mémoire");
    } else if (strcmp(mode, "BONUS") == 0) {
        struct palier p = { "BONUS", a_venir, 0, 0 };
        trouve = 1;
        tout_ok = passer(&p, "leurres");
    } else if (strcmp(mode, "MALLOC") == 0 && argc == 3) {
        struct palier p[] = { { "P1", palier1, 0, 0 } };
        trouve = 1;
        precharge = argv[2];
        prog = "./antidrone_rapide";
        printf("antidrone_rapide avec LD_PRELOAD=%s\n", precharge);
        tout_ok &= passer(&p[0], "avec votre my_malloc");
    }
    if (strcmp(mode, "TOUT") == 0) {
        printf("=== bilan ===\n");
        for (int i = 0; i < 6; i++)
            if (paliers[i].lancer == a_venir)
                printf("  %s  à venir    %s\n", paliers[i].nom, titres[i]);
            else
                printf("  %s  %3d / %-3d  %s\n", paliers[i].nom, paliers[i].ok, paliers[i].total, titres[i]);
        snprintf(cible, sizeof(cible), "test");
    } else if (precharge != NULL) {
        snprintf(cible, sizeof(cible), "test-bonus-malloc SO=%s", precharge);
    } else {
        snprintf(cible, sizeof(cible), "test-%s", mode);
        for (char *p = cible; *p; p++)
            *p = (char)(*p >= 'A' && *p <= 'Z' ? *p - 'A' + 'a' : *p);
    }
    nettoyer();
    if (!trouve) {
        fprintf(stderr, "usage : ./verif P0|P1|P2|P3|P4|P5|MEMOIRE|BONUS|TOUT, ou ./verif MALLOC <lib.so>\n");
        return 2;
    }
    if (!tout_ok)
        printf("rejouer ce tirage : GRAINE=%llu make %s\n", graine, cible);
    return tout_ok ? 0 : 1;
}
