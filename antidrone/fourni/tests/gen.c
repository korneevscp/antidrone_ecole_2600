/* gen.c : générateur d'enregistrements I/Q pour antidrone. Fourni, ne pas modifier.
 * Lire gen.h d'abord. Rien ici n'émet quoi que ce soit : on fabrique des fichiers. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gen.h"

#define PI 3.14159265358979323846
#define TABLE_GAUSS 65536

/* ---------- tirages ---------- */

void gen_graine(struct gen_alea *a, uint64_t g)
{
    a->s = g;
}

uint64_t gen_u64(struct gen_alea *a)
{
    uint64_t z = (a->s += 0x9e3779b97f4a7c15ull);

    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

double gen_reel(struct gen_alea *a, double min, double max)
{
    return min + (max - min) * ((double)(gen_u64(a) >> 11) / 9007199254740992.0);
}

long gen_entier(struct gen_alea *a, long min, long max)
{
    return min + (long)(gen_u64(a) % (uint64_t)(max - min + 1));
}

uint32_t gen_somme(uint32_t code)
{
    return ((code >> 16) + (code >> 8) + code) & 0xFF;
}

/* ---------- scènes ---------- */

static void scene_vide(struct gen_scene *s, uint32_t fe)
{
    memset(s, 0, sizeof(*s));
    s->fe = fe;
    s->fc = 433920000;
}

static uint64_t ech(const struct gen_scene *s, double t)
{
    return (uint64_t)llround(t * s->fe);
}

static struct gen_seg *ajouter_seg(struct gen_scene *s, double t0, double t1, double amp, double freq)
{
    struct gen_seg *g;

    if (s->nb_seg == GEN_MAX_SEG)
        return NULL;
    g = &s->seg[s->nb_seg++];
    g->debut = ech(s, t0);
    g->fin = ech(s, t1);
    g->amp = amp;
    g->freq = freq;
    g->note = 0;
    g->p_mesuree = 0;
    return g;
}

/* Amplitude d'une porteuse dont la puissance dépasse de snr dB le bruit à l'instant t. */
static double amp_snr(const struct gen_scene *s, double t, double duree, double snr)
{
    double bruit = s->bruit_debut + (s->bruit_fin - s->bruit_debut) * t / duree;

    return sqrt(pow(10.0, (bruit + snr) / 10.0));
}

/* nb rafales réparties entre t0 et t1 : 20 à 300 ms chacune, au moins 150 ms d'écart.
 * La première est la plus faible (12 dB au-dessus du bruit) : un seuil fixe ne peut pas
 * la voir sans voir aussi le bruit de la fin, plus fort qu'elle. */
static void placer_rafales(struct gen_scene *s, struct gen_alea *a, int nb, double t0, double t1, double duree)
{
    double creneau = (t1 - t0) / nb;

    for (int i = 0; i < nb; i++) {
        double dmax = fmin(0.300, creneau - 0.250);
        double d = gen_reel(a, 0.020, dmax);
        double debut = t0 + i * creneau + (i == 0 ? gen_reel(a, 0, 0.1) : gen_reel(a, 0, creneau - d - 0.150));
        double snr = i == 0 ? 12.0 : gen_reel(a, 12.0, 18.0);
        double f = gen_reel(a, -0.25, 0.25) * s->fe;

        ajouter_seg(s, debut, debut + d, amp_snr(s, debut + d / 2, duree, snr), f);
    }
}

void gen_rafales(struct gen_scene *s, struct gen_alea *a, double rallonge)
{
    double base = gen_reel(a, 3.0, 4.0);
    int nb = (int)gen_entier(a, 3, 6);

    scene_vide(s, gen_entier(a, 0, 1) ? 2048000 : 1000000);
    s->bruit_debut = gen_reel(a, -38.0, -35.0);
    s->bruit_fin = s->bruit_debut + 20.0;
    placer_rafales(s, a, nb, 0.30, base - 0.15, base + rallonge);
    s->nb_ech = ech(s, base + rallonge);
    snprintf(s->meta[0], sizeof(s->meta[0]), "scène=rafales");
    s->nb_meta = 1;
}

void gen_gros(struct gen_scene *s, struct gen_alea *a, uint64_t octets)
{
    double duree;

    scene_vide(s, 2048000);
    s->nb_ech = (octets - 28) / 2;
    duree = (double)s->nb_ech / s->fe;
    s->bruit_debut = gen_reel(a, -38.0, -35.0);
    s->bruit_fin = s->bruit_debut + 20.0;
    placer_rafales(s, a, 6, 0.30, duree - 0.15, duree);
}

/* Une trame OOK de nbits bits (32 pour une trame complète), poids fort d'abord.
 * Préambule : 8u haut, 4u bas. Bit 0 : 1u haut, 3u bas. Bit 1 : 3u haut, 1u bas.
 * Chaque durée varie de ±5 % (horloge imprécise). Renvoie l'instant de fin. */
static double trame_ook(struct gen_scene *s, struct gen_alea *a, double t, double u, uint32_t valeur,
                        int nbits, double amp, double f)
{
    double h = 8 * u * gen_reel(a, 0.95, 1.05);

    ajouter_seg(s, t, t + h, amp, f);
    t += h + 4 * u * gen_reel(a, 0.95, 1.05);
    for (int i = 31; i > 31 - nbits; i--) {
        int bit = (valeur >> i) & 1;
        h = (bit ? 3 : 1) * u * gen_reel(a, 0.95, 1.05);
        ajouter_seg(s, t, t + h, amp, f);
        t += h + (bit ? 1 : 3) * u * gen_reel(a, 0.95, 1.05);
    }
    return t;
}

/* Un appui : la même trame répétée r fois ; la répétition n° faute a une somme fausse.
 * Renvoie l'instant de fin. */
static double appui(struct gen_scene *s, struct gen_alea *a, double t, double u, uint32_t code, int r,
                    int faute, double amp, double f)
{
    for (int i = 0; i < r; i++) {
        struct gen_trame *v = &s->trames[s->nb_trames++];
        uint32_t somme = gen_somme(code);

        if (i == faute)
            somme ^= (uint32_t)gen_entier(a, 1, 255);
        v->debut = ech(s, t);
        v->code = code;
        v->somme = somme;
        v->ok = i != faute;
        t = trame_ook(s, a, t, u, code << 8 | somme, 32, amp, f);
        t += 30 * u * gen_reel(a, 0.95, 1.05);
    }
    return t;
}

static void ook_parametres(struct gen_scene *s, struct gen_alea *a, double *u, double *amp, double *f)
{
    static const uint32_t fes[] = { 1000000, 2000000, 2048000 };

    scene_vide(s, fes[gen_entier(a, 0, 2)]);
    *u = gen_reel(a, 270e-6, 330e-6);
    s->bruit_debut = gen_reel(a, -38.0, -32.0);
    s->bruit_fin = s->bruit_debut + gen_reel(a, 0.0, 3.0);
    *amp = sqrt(pow(10.0, (s->bruit_fin + gen_reel(a, 15.0, 25.0)) / 10.0));
    *f = gen_reel(a, -0.2, 0.2) * s->fe;
    snprintf(s->meta[0], sizeof(s->meta[0]), "appareil=télécommande 433");
    s->nb_meta = 1;
}

void gen_ook(struct gen_scene *s, struct gen_alea *a, double rallonge)
{
    double u, amp, f, t;
    int nb_appuis;

    ook_parametres(s, a, &u, &amp, &f);
    t = gen_reel(a, 0.25, 0.35);
    nb_appuis = (int)gen_entier(a, 1, 2);
    /* une trame coupée (émission interrompue) : elle ne doit pas être affichée */
    t = trame_ook(s, a, t, u, (uint32_t)gen_u64(a), (int)gen_entier(a, 6, 20), amp, f);
    t += 30 * u;
    for (int p = 0; p < nb_appuis; p++) {
        int r = (int)gen_entier(a, 3, 5);
        int faute = p == 0 ? (int)gen_entier(a, 0, r - 1) : -1;

        t = appui(s, a, t, u, (uint32_t)gen_u64(a) & 0xFFFFFF, r, faute, amp, f);
        t += gen_reel(a, 0.10, 0.30);
    }
    s->nb_ech = ech(s, t + 0.10 + rallonge);
}

void gen_appui(struct gen_scene *s, struct gen_alea *a, uint32_t code)
{
    double u, amp, f, t;
    int r;

    ook_parametres(s, a, &u, &amp, &f);
    t = gen_reel(a, 0.25, 0.35);
    r = (int)gen_entier(a, 3, 5);
    t = appui(s, a, t, u, code & 0xFFFFFF, r, (int)gen_entier(a, 0, r - 1), amp, f);
    s->nb_ech = ech(s, t + 0.10);
}

/* Des notes de la gamme tempérée (220 à 880 Hz), en FM d'excursion 5 kHz. */
void gen_fm(struct gen_scene *s, struct gen_alea *a, double duree_min)
{
    static const uint32_t fes[] = { 240000, 480000, 960000 };
    double t = 0, f = gen_reel(a, -500.0, 500.0);
    int m = 99;

    scene_vide(s, fes[gen_entier(a, 0, 2)]);
    s->fc = 446006250;
    s->bruit_debut = s->bruit_fin = 10 * log10(0.25) - gen_reel(a, 30.0, 36.0);
    while (t < duree_min && s->nb_seg < 64) {
        double d = gen_reel(a, 0.15, 0.35);
        struct gen_seg *g;
        int k;

        do
            k = (int)gen_entier(a, -12, 12);
        while (k == m);
        m = k;
        g = ajouter_seg(s, t, t + d, 0.5, f);
        g->note = 440.0 * pow(2.0, k / 12.0);
        t += d;
    }
    s->nb_ech = ech(s, t);
    snprintf(s->meta[0], sizeof(s->meta[0]), "modulation=FM bande étroite");
    snprintf(s->meta[1], sizeof(s->meta[1]), "excursion=5000");
    s->nb_meta = 2;
}

/* Des tons purs successifs, sur des cases exactes d'une FFT de 1024 points.
 * Un seul ton domine : 0,5 de pleine échelle, et le plus long. */
void gen_tons(struct gen_scene *s, struct gen_alea *a, double rallonge)
{
    int nb = (int)gen_entier(a, 4, 6), dom = (int)gen_entier(a, 0, nb - 1);
    long cases[8];
    double t = 0, pas;

    scene_vide(s, gen_entier(a, 0, 1) ? 2048000 : 1024000);
    s->fc = 868300000;
    s->bruit_debut = s->bruit_fin = -40.0;
    pas = s->fe / 1024.0;
    for (int i = 0; i < nb; i++) {
        int ok;
        do {
            cases[i] = gen_entier(a, 16, 480) * (gen_entier(a, 0, 1) ? 1 : -1);
            ok = 1;
            for (int j = 0; j < i; j++)
                if (labs(cases[i] - cases[j]) < 48)
                    ok = 0;
        } while (!ok);
    }
    for (int i = 0; i < nb; i++) {
        double d = i == dom ? gen_reel(a, 0.12, 0.20) : gen_reel(a, 0.05, 0.10);
        double amp = i == dom ? 0.5 : sqrt(pow(10.0, gen_reel(a, -20.0, -14.0) / 10.0));

        ajouter_seg(s, t, t + d, amp, cases[i] * pas);
        t += d;
    }
    s->nb_ech = ech(s, t + rallonge);
}

/* Bonus : télécommande FSK. 3 trames ; chaque trame est une porteuse continue de
 * 40 symboles de 500 µs : 8 de préambule (1, 0, 1, 0, 1, 0, 1, 0) puis les 32 bits,
 * poids fort d'abord. Symbole 1 : +25 kHz ; symbole 0 : -25 kHz. */
void gen_fsk(struct gen_scene *s, struct gen_alea *a)
{
    double t = gen_reel(a, 0.25, 0.35), sym = 500e-6, amp;
    uint32_t code = (uint32_t)gen_u64(a) & 0xFFFFFF;
    int faute = (int)gen_entier(a, 0, 2);

    scene_vide(s, 1000000);
    s->bruit_debut = s->bruit_fin = gen_reel(a, -38.0, -32.0);
    amp = sqrt(pow(10.0, (s->bruit_fin + gen_reel(a, 18.0, 25.0)) / 10.0));
    for (int k = 0; k < 3; k++) {
        struct gen_trame *v = &s->trames[s->nb_trames++];
        uint32_t somme = gen_somme(code), trame;

        if (k == faute)
            somme ^= (uint32_t)gen_entier(a, 1, 255);
        v->debut = ech(s, t);
        v->code = code;
        v->somme = somme;
        v->ok = k != faute;
        trame = code << 8 | somme;
        for (int i = 0; i < 40; i++) {
            int bit = i < 8 ? !(i & 1) : (int)(trame >> (39 - i)) & 1;
            ajouter_seg(s, t, t + sym, amp, bit ? GEN_FSK_DELTA : -GEN_FSK_DELTA);
            t += sym;
        }
        t += gen_reel(a, 0.020, 0.040);
    }
    s->nb_ech = ech(s, t + 0.1);
}

/* ---------- écriture ---------- */

static int finit_par(const char *s, const char *fin)
{
    size_t a = strlen(s), b = strlen(fin);

    return a >= b && strcmp(s + a - b, fin) == 0;
}

static void pose(uint8_t *p, uint64_t v, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static double gauss[TABLE_GAUSS];

static void table_gauss(void)
{
    struct gen_alea a;

    gen_graine(&a, 2600);
    for (int i = 0; i < TABLE_GAUSS; i += 2) {
        double u1 = gen_reel(&a, 1e-12, 1.0), u2 = gen_reel(&a, 0.0, 1.0);
        double r = sqrt(-2.0 * log(u1));
        gauss[i] = r * cos(2 * PI * u2);
        gauss[i + 1] = r * sin(2 * PI * u2);
    }
}

static int quantifier(double x)
{
    double v = floor(127.5 + 127.5 * x + 0.5);

    return v < 0 ? 0 : v > 255 ? 255 : (int)v;
}

static int ecrire_entete(FILE *f, const struct gen_scene *s)
{
    uint8_t e[28];

    memcpy(e, "IQ26", 4);
    pose(e + 4, 1, 2);
    pose(e + 6, s->nb_meta, 2);
    pose(e + 8, s->fe, 4);
    pose(e + 12, s->fc, 8);
    pose(e + 20, s->nb_ech, 8);
    if (fwrite(e, 1, 28, f) != 28)
        return -1;
    for (size_t i = 0; i < s->nb_meta; i++) {
        uint8_t l[4];
        size_t n = strlen(s->meta[i]);

        pose(l, n, 4);
        if (fwrite(l, 1, 4, f) != 4 || fwrite(s->meta[i], 1, n, f) != n)
            return -1;
    }
    return 0;
}

int gen_ecrire(struct gen_scene *s, const char *chemin, uint64_t graine, double *puissance)
{
    static uint8_t tampon[1 << 16];
    double carre[256], phase = 0, phase_note = 0, sigma = 0, somme = 0, somme_seg = 0;
    uint64_t x = graine | 1;
    size_t k = 0, n_tampon = 0;
    FILE *f = fopen(chemin, "wb");
    int ok;

    if (f == NULL)
        return -1;
    if (gauss[1] == 0)
        table_gauss();
    for (int v = 0; v < 256; v++)
        carre[v] = ((v - 127.5) / 127.5) * ((v - 127.5) / 127.5);
    ok = finit_par(chemin, ".cu8") || ecrire_entete(f, s) == 0;
    for (uint64_t n = 0; ok && n < s->nb_ech; n++) {
        double re = 0, im = 0, p;
        int vi, vq;

        if ((n & 1023) == 0) {
            double db = s->bruit_debut + (s->bruit_fin - s->bruit_debut) * (double)n / (double)s->nb_ech;
            sigma = sqrt(pow(10.0, db / 10.0) / 2.0);
        }
        while (k < s->nb_seg && s->seg[k].fin <= n) {
            if (s->seg[k].fin > s->seg[k].debut)
                s->seg[k].p_mesuree = somme_seg / (double)(s->seg[k].fin - s->seg[k].debut);
            somme_seg = 0;
            phase_note = 0;
            k++;
        }
        if (k < s->nb_seg && n >= s->seg[k].debut) {
            const struct gen_seg *g = &s->seg[k];
            double fi = g->freq;

            if (g->note > 0) {
                fi += GEN_EXCURSION * sin(phase_note);
                phase_note += 2 * PI * g->note / s->fe;
                if (phase_note > PI)
                    phase_note -= 2 * PI;
            }
            re = g->amp * cos(phase);
            im = g->amp * sin(phase);
            phase += 2 * PI * fi / s->fe;
            if (phase > PI)
                phase -= 2 * PI;
            else if (phase < -PI)
                phase += 2 * PI;
        }
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        vi = quantifier(re + sigma * gauss[x >> 48]);
        vq = quantifier(im + sigma * gauss[(x >> 16) & 0xFFFF]);
        p = carre[vi] + carre[vq];
        somme += p;
        if (k < s->nb_seg && n >= s->seg[k].debut)
            somme_seg += p;
        tampon[n_tampon++] = (uint8_t)vi;
        tampon[n_tampon++] = (uint8_t)vq;
        if (n_tampon == sizeof(tampon)) {
            ok = fwrite(tampon, 1, n_tampon, f) == n_tampon;
            n_tampon = 0;
        }
    }
    while (k < s->nb_seg) {
        if (s->seg[k].fin > s->seg[k].debut)
            s->seg[k].p_mesuree = somme_seg / (double)(s->seg[k].fin - s->seg[k].debut);
        somme_seg = 0;
        k++;
    }
    if (ok && n_tampon > 0)
        ok = fwrite(tampon, 1, n_tampon, f) == n_tampon;
    if (fclose(f) != 0)
        ok = 0;
    if (puissance != NULL)
        *puissance = s->nb_ech ? somme / (double)s->nb_ech : 0;
    return ok ? 0 : -1;
}

/* ---------- petits fichiers valides et fichiers piégés ---------- */

struct octets {
    uint8_t *o;
    size_t n, cap;
};

static void ajouter(struct octets *b, const void *p, size_t n)
{
    if (b->n + n > b->cap) {
        size_t cap = b->cap ? b->cap : 4096;
        while (cap < b->n + n)
            cap *= 2;
        b->o = realloc(b->o, cap);
        if (b->o == NULL) {
            perror("gen");
            exit(1);
        }
        b->cap = cap;
    }
    memcpy(b->o + b->n, p, n);
    b->n += n;
}

static void ajouter_le(struct octets *b, uint64_t v, int n)
{
    uint8_t t[8];

    pose(t, v, n);
    ajouter(b, t, (size_t)n);
}

static void ajouter_hasard(struct octets *b, struct gen_alea *a, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        uint8_t v = (uint8_t)gen_u64(a);
        ajouter(b, &v, 1);
    }
}

static void entete(struct octets *b, const char *magic, uint16_t version, uint16_t nb_meta, uint32_t fe,
                   uint64_t fc, uint64_t nb_ech)
{
    ajouter(b, magic, 4);
    ajouter_le(b, version, 2);
    ajouter_le(b, nb_meta, 2);
    ajouter_le(b, fe, 4);
    ajouter_le(b, fc, 8);
    ajouter_le(b, nb_ech, 8);
}

static void meta(struct octets *b, const char *texte)
{
    ajouter_le(b, strlen(texte), 4);
    ajouter(b, texte, strlen(texte));
}

static int sauver(const struct octets *b, const char *chemin)
{
    FILE *f = fopen(chemin, "wb");
    int ok;

    if (f == NULL)
        return -1;
    ok = b->n == 0 || fwrite(b->o, 1, b->n, f) == b->n;
    if (fclose(f) != 0)
        ok = 0;
    free(b->o);
    return ok ? 0 : -1;
}

/* Texte imprimable de n octets exactement : ASCII et lettres accentuées (UTF-8). */
static void texte_hasard(char *t, size_t n, struct gen_alea *a)
{
    static const char *const accents[] = { "é", "è", "à", "ç", "ô" };
    size_t i = 0;

    while (i < n) {
        if (n - i >= 2 && gen_entier(a, 0, 9) == 0) {
            memcpy(t + i, accents[gen_entier(a, 0, 4)], 2);
            i += 2;
        } else {
            t[i++] = (char)gen_entier(a, 0x20, 0x7E);
        }
    }
    t[n] = '\0';
}

/* cas 0 : 0 à 4 métadonnées courtes ; 1 : 16 métadonnées ; 2 : une métadonnée de
 * 1024 octets ; 3 : fe aux bornes (1000 ou 20 000 000) et fc très grande. */
int gen_petit_ecrire(const char *chemin, struct gen_alea *a, int cas, struct gen_petit *d)
{
    struct octets b = { 0 };

    memset(d, 0, sizeof(*d));
    d->fe = (uint32_t)gen_entier(a, 1000, 20000000);
    d->fc = (uint64_t)gen_entier(a, 0, 6000000000L);
    d->nb_ech = (uint64_t)gen_entier(a, 1, 4000);
    d->nb_meta = cas == 0 ? (size_t)gen_entier(a, 0, 4) : cas == 1 ? 16 : cas == 2 ? 1 : 0;
    if (cas == 3) {
        d->fe = gen_entier(a, 0, 1) ? 1000 : 20000000;
        d->fc = gen_u64(a);
    }
    for (size_t i = 0; i < d->nb_meta; i++) {
        size_t n = cas == 2 ? 1024 : (size_t)gen_entier(a, 1, 60);
        texte_hasard(d->meta[i], n, a);
    }
    entete(&b, "IQ26", 1, (uint16_t)d->nb_meta, d->fe, d->fc, d->nb_ech);
    for (size_t i = 0; i < d->nb_meta; i++)
        meta(&b, d->meta[i]);
    ajouter_hasard(&b, a, 2 * d->nb_ech);
    return sauver(&b, chemin);
}

const char *const gen_pieges[] = {
    "vide", "entete-tronque", "magic", "version", "fe-nulle", "fe-hors-bornes", "trop-de-meta",
    "nb-ech-nul", "meta-vide", "meta-longue", "meta-enorme", "meta-longueur-tronquee",
    "meta-tronquee", "meta-controle", "nb-ech-debordement", "nb-ech-max", "donnees-tronquees",
    "donnees-en-trop", "cu8-impair", "cu8-vide", NULL
};

int gen_piege(const char *nom, const char *chemin, struct gen_alea *a, char *detail, size_t taille)
{
    struct octets b = { 0 };
    uint64_t n = (uint64_t)gen_entier(a, 10, 500);
    int code = 5;

    if (strcmp(nom, "vide") == 0 || strcmp(nom, "cu8-vide") == 0) {
        snprintf(detail, taille, "fichier de 0 octet");
    } else if (strcmp(nom, "entete-tronque") == 0) {
        size_t k = (size_t)gen_entier(a, 1, 27);
        entete(&b, "IQ26", 1, 0, 2048000, 433920000, n);
        b.n = k;
        snprintf(detail, taille, "fichier de %zu octets, en-tête incomplet", k);
    } else if (strcmp(nom, "magic") == 0) {
        static const char *const faux[] = { "RIFF", "iq26", "IQ25", "\x7f" "ELF", "26QI" };
        const char *m = faux[gen_entier(a, 0, 4)];
        entete(&b, m, 1, 0, 2048000, 433920000, n);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "magic faux (octets %02x %02x %02x %02x)", (uint8_t)m[0], (uint8_t)m[1],
                 (uint8_t)m[2], (uint8_t)m[3]);
        code = 3;
    } else if (strcmp(nom, "version") == 0) {
        static const uint16_t v[] = { 0, 2, 256, 0xFFFF };
        uint16_t version = v[gen_entier(a, 0, 3)];
        entete(&b, "IQ26", version, 0, 2048000, 433920000, n);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "version %u", version);
        code = 3;
    } else if (strcmp(nom, "fe-nulle") == 0 || strcmp(nom, "fe-hors-bornes") == 0) {
        uint32_t fe = 0;
        if (nom[3] == 'h')
            fe = gen_entier(a, 0, 1) ? (uint32_t)gen_entier(a, 1, 999)
                                     : (uint32_t)gen_entier(a, 20000001, 4294967295L);
        entete(&b, "IQ26", 1, 0, fe, 433920000, n);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "fe = %u Hz", fe);
        code = 4;
    } else if (strcmp(nom, "trop-de-meta") == 0) {
        uint16_t k = (uint16_t)gen_entier(a, 17, 65535);
        entete(&b, "IQ26", 1, k, 2048000, 433920000, n);
        for (int i = 0; i < 17; i++)
            meta(&b, "cle=valeur");
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "%u métadonnées annoncées", k);
        code = 4;
    } else if (strcmp(nom, "nb-ech-nul") == 0) {
        entete(&b, "IQ26", 1, 0, 2048000, 433920000, 0);
        snprintf(detail, taille, "0 échantillon annoncé");
        code = 4;
    } else if (strcmp(nom, "meta-vide") == 0) {
        entete(&b, "IQ26", 1, 2, 2048000, 433920000, n);
        ajouter_le(&b, 0, 4);
        meta(&b, "lieu=labo");
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "métadonnée de longueur 0");
        code = 4;
    } else if (strcmp(nom, "meta-longue") == 0) {
        size_t l = (size_t)gen_entier(a, 1025, 4000);
        char *t = malloc(l + 1);
        if (t == NULL)
            exit(1);
        texte_hasard(t, l, a);
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        meta(&b, t);
        free(t);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "métadonnée de %zu octets, toute présente", l);
        code = 4;
    } else if (strcmp(nom, "meta-enorme") == 0) {
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        ajouter_le(&b, 0xFFFFFFFFu, 4);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "métadonnée de longueur 4294967295 (0xffffffff)");
        code = 4;
    } else if (strcmp(nom, "meta-longueur-tronquee") == 0) {
        size_t k = (size_t)gen_entier(a, 0, 3);
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        ajouter_hasard(&b, a, k);
        snprintf(detail, taille, "le fichier s'arrête après %zu octet(s) de la longueur d'une métadonnée", k);
    } else if (strcmp(nom, "meta-tronquee") == 0) {
        size_t l = (size_t)gen_entier(a, 100, 1024), k = (size_t)gen_entier(a, 1, 99);
        char t[1025];
        texte_hasard(t, l, a);
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        ajouter_le(&b, l, 4);
        ajouter(&b, t, l - k);
        snprintf(detail, taille, "métadonnée de %zu octets annoncés, %zu présents", l, l - k);
    } else if (strcmp(nom, "meta-controle") == 0) {
        static const char ctl[] = { '\n', '\r', 0x1b, 0x00, 0x7f, 0x07 };
        char t[64];
        size_t l = (size_t)gen_entier(a, 10, 60), p = (size_t)gen_entier(a, 0, (long)l - 1);
        char c = ctl[gen_entier(a, 0, 5)];
        texte_hasard(t, l, a);
        if ((unsigned char)t[p] >= 0x80)   /* ne pas couper une lettre accentuée */
            p = 0;
        t[p] = c;
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        ajouter_le(&b, l, 4);
        ajouter(&b, t, l);
        ajouter_hasard(&b, a, 2 * n);
        snprintf(detail, taille, "métadonnée avec l'octet de contrôle 0x%02x en position %zu", (uint8_t)c, p);
        code = 4;
    } else if (strcmp(nom, "nb-ech-debordement") == 0) {
        uint64_t k = (uint64_t)gen_entier(a, 1, 200);
        entete(&b, "IQ26", 1, 0, 2048000, 433920000, (1ull << 63) + k);
        ajouter_hasard(&b, a, 2 * k);
        snprintf(detail, taille, "nb_ech = 2^63 + %llu, %llu octets de données (2 x nb_ech déborde)",
                 (unsigned long long)k, (unsigned long long)(2 * k));
    } else if (strcmp(nom, "nb-ech-max") == 0) {
        uint64_t k = (uint64_t)gen_entier(a, 0, 100);
        entete(&b, "IQ26", 1, 0, 2048000, 433920000, UINT64_MAX);
        ajouter_hasard(&b, a, 2 * k);
        snprintf(detail, taille, "nb_ech = 2^64 - 1, %llu octets de données", (unsigned long long)(2 * k));
    } else if (strcmp(nom, "donnees-tronquees") == 0 || strcmp(nom, "donnees-en-trop") == 0) {
        int trop = nom[8] == 'e';
        size_t r = (size_t)gen_entier(a, 1, 7);
        entete(&b, "IQ26", 1, 1, 2048000, 433920000, n);
        meta(&b, "lieu=labo");
        ajouter_hasard(&b, a, 2 * n + (trop ? r : 0) - (trop ? 0 : r));
        snprintf(detail, taille, "%llu octets de données au lieu de %llu",
                 (unsigned long long)(2 * n + (trop ? r : 0) - (trop ? 0 : r)), (unsigned long long)(2 * n));
    } else if (strcmp(nom, "cu8-impair") == 0) {
        size_t k = 2 * (size_t)gen_entier(a, 0, 500) + 1;
        ajouter_hasard(&b, a, k);
        snprintf(detail, taille, ".cu8 de %zu octets (nombre impair)", k);
    } else {
        return -1;
    }
    if (sauver(&b, chemin) != 0)
        return -1;
    return code;
}
