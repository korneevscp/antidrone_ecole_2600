/* main.c : point d'entrée d'antidrone.
 *
 * Binôme : NOM Prénom, NOM Prénom
 * P0 : format et lecture sûre
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Informations sur un enregistrement */
typedef struct {
    int sdr;
    unsigned int version;
    uint32_t fe;
    uint64_t fc;
    uint64_t nb_ech;
    unsigned int nb_meta;
    char meta[16][1025];
} Enregistrement;


/* Affiche un message d'erreur */
static int erreur(int code, const char *message)
{
    fprintf(stderr, "antidrone: %s\n", message);
    return code;
}


/* Verifie si la commande existe */
static int commande_valide(const char *commande)
{
    return strcmp(commande, "info") == 0
        || strcmp(commande, "puissance") == 0
        || strcmp(commande, "rafales") == 0
        || strcmp(commande, "paquets") == 0
        || strcmp(commande, "pistes") == 0
        || strcmp(commande, "carte") == 0
        || strcmp(commande, "alertes") == 0
        || strcmp(commande, "leurres") == 0;
}


/* Verifie l'extension du fichier */
static int extension_valide(const char *fichier,
                            const char *extension)
{
    size_t n = strlen(fichier);
    size_t e = strlen(extension);

    if (n < e)
        return 0;

    return strcmp(fichier + n - e, extension) == 0;
}


/* Convertit et verifie la frequence */
static int lire_frequence(const char *texte, uint32_t *fe)
{
    uint32_t valeur = 0;

    for (int i = 0; texte[i] != '\0'; i++) {
        if (texte[i] < '0' || texte[i] > '9')
            return 0;

        valeur = valeur * 10 + texte[i] - '0';

        if (valeur > 20000000)
            return 0;
    }

    if (valeur < 1000)
        return 0;

    *fe = valeur;
    return 1;
}

/* Convertit les octets little-endian en entier */
static uint64_t lire_entier(const unsigned char *octets,
                            int taille)
{
    uint64_t valeur = 0;

    for (int i = 0; i < taille; i++) {
        valeur |= (uint64_t)octets[i] << (8 * i);
    }

    return valeur;
}


/* Lit un bloc d'octets */
static int lire_bloc(FILE *fichier, void *tampon,
                     size_t taille)
{
    if (fread(tampon, 1, taille, fichier) != taille) {
        if (ferror(fichier))
            return 2;

        return 5;
    }

    return 0;
}


/* Calcule la taille restante dans le fichier */
static int taille_restante(FILE *fichier, uint64_t *taille)
{
    long debut = ftell(fichier);

    if (debut < 0)
        return 2;

    if (fseek(fichier, 0, SEEK_END) != 0)
        return 2;

    long fin = ftell(fichier);

    if (fin < debut)
        return 2;

    *taille = (uint64_t)(fin - debut);

    if (fseek(fichier, debut, SEEK_SET) != 0)
        return 2;

    return 0;
}


/* Lecture d'un fichier CU8 */
static int lire_cu8(FILE *fichier, Enregistrement *e)
{
    uint64_t taille;
    int code = taille_restante(fichier, &taille);

    if (code != 0)
        return code;

    if (taille == 0 || taille % 2 != 0)
        return 5;

    e->sdr = 0;
    e->version = 0;
    e->fc = 0;
    e->nb_meta = 0;
    e->nb_ech = taille / 2;

    return 0;
}


/* Lecture et verification des metadonnees */
static int lire_metadonnees(FILE *fichier,
                           Enregistrement *e)
{
    unsigned char octets[4];

    for (unsigned int i = 0; i < e->nb_meta; i++) {
        int code = lire_bloc(fichier, octets, 4);

        if (code != 0)
            return code;

        uint64_t longueur = lire_entier(octets, 4);

        if (longueur == 0 || longueur > 1024)
            return 4;

        code = lire_bloc(fichier, e->meta[i], longueur);

        if (code != 0)
            return code;

        for (uint64_t j = 0; j < longueur; j++) {
            unsigned char c = e->meta[i][j];

            if (c < 32 || c == 127)
                return 4;
        }

        e->meta[i][longueur] = '\0';
    }

    return 0;
}


/* Lecture et verification de l'entete SDR */
static int lire_entete(FILE *fichier, Enregistrement *e)
{
    unsigned char entete[28];
    int code = lire_bloc(fichier, entete, 28);

    if (code != 0)
        return code;

    if (memcmp(entete, "IQ26", 4) != 0)
        return 3;

    e->sdr = 1;
    e->version = lire_entier(entete + 4, 2);

    if (e->version != 1)
        return 3;

    e->nb_meta = lire_entier(entete + 6, 2);
    e->fe = lire_entier(entete + 8, 4);
    e->fc = lire_entier(entete + 12, 8);
    e->nb_ech = lire_entier(entete + 20, 8);

    if (e->nb_meta > 16)
        return 4;

    if (e->fe < 1000 || e->fe > 20000000)
        return 4;

    if (e->nb_ech == 0)
        return 4;

    return 0;
}


/* Verifie la taille des donnees SDR */
static int verifier_taille(FILE *fichier,
                           const Enregistrement *e)
{
    uint64_t taille;
    int code = taille_restante(fichier, &taille);

    if (code != 0)
        return code;

    /* Evite un debordement de la multiplication */
    if (e->nb_ech > UINT64_MAX / 2)
        return 5;

    if (taille != e->nb_ech * 2)
        return 5;

    return 0;
}


/* Lecture complete d'un fichier SDR */
static int lire_sdr(FILE *fichier, Enregistrement *e)
{
    int code = lire_entete(fichier, e);

    if (code != 0)
        return code;

    code = lire_metadonnees(fichier, e);

    if (code != 0)
        return code;

    return verifier_taille(fichier, e);
}


/* Affiche les informations de l'enregistrement */
static void afficher_info(const Enregistrement *e)
{
    printf("format : %s\n", e->sdr ? "sdr" : "cu8");
    printf("version : %u\n", e->version);
    printf("fe : %u Hz\n", e->fe);
    printf("fc : %llu Hz\n",
           (unsigned long long)e->fc);

    printf("échantillons : %llu\n",
           (unsigned long long)e->nb_ech);

    printf("durée : %.3f s\n",
           (double)e->nb_ech / e->fe);

    printf("métadonnées : %u\n", e->nb_meta);

    for (unsigned int i = 0; i < e->nb_meta; i++) {
        printf("méta %u : %s\n", i + 1, e->meta[i]);
    }
}


/* Lecture des options de la ligne de commande */
static int lire_options(int argc, char **argv,
                        int *position, Enregistrement *e)
{
    int option_e = 0;

    while (*position < argc && argv[*position][0] == '-') {
        if (strcmp(argv[*position], "-e") != 0)
            return erreur(1, "option inconnue");

        if (option_e)
            return erreur(1, "option -e en double");

        if (*position + 1 >= argc)
            return erreur(1, "frequence manquante");

        if (!lire_frequence(argv[*position + 1], &e->fe))
            return erreur(1, "frequence invalide");

        option_e = 1;
        *position += 2;
    }

    return 0;
}


/* Verifie le nombre de fichiers et leurs extensions */
static int verifier_arguments(int argc, char **argv,
                              int position)
{
    int nb_fichiers = 1;

    if (strcmp(argv[1], "carte") == 0)
        nb_fichiers = 2;

    if (argc - position != nb_fichiers)
        return erreur(1, "nombre de fichiers incorrect");

    if (!extension_valide(argv[position], ".sdr")
        && !extension_valide(argv[position], ".cu8"))
        return erreur(1, "extension invalide");

    if (nb_fichiers == 2) {
        if (!extension_valide(argv[position + 1], ".ppm"))
            return erreur(1, "extension de sortie invalide");
    }

    return 0;
}


/* Affiche les erreurs de lecture */
static int erreur_lecture(int code)
{
    if (code == 2)
        return erreur(2, "erreur de lecture");

    if (code == 3)
        return erreur(3, "format SDR invalide");

    if (code == 4)
        return erreur(4, "entete hors bornes");

    if (code == 5)
        return erreur(5, "taille incoherente");

    return code;
}


/* Ouvre, lit et ferme le fichier */
static int lire_fichier(const char *nom, Enregistrement *e)
{
    FILE *fichier = fopen(nom, "rb");
    int code;

    if (fichier == NULL)
        return erreur(2, "ouverture impossible");

    if (extension_valide(nom, ".sdr"))
        code = lire_sdr(fichier, e);
    else
        code = lire_cu8(fichier, e);

    if (fclose(fichier) != 0 && code == 0)
        code = 2;

    return erreur_lecture(code);
}


/* Execute la commande demandee */
static int executer_commande(const char *commande,
                             const Enregistrement *e)
{
    if (strcmp(commande, "info") == 0) {
        afficher_info(e);
        return 0;
    }

    if (strcmp(commande, "puissance") != 0
        && strcmp(commande, "rafales") != 0) {
        if (e->fe < 100000 || e->fe % 25000 != 0)
            return erreur(6, "frequence incompatible");
    }

    return erreur(1, "commande non implementee");
}


/* Programme principal */
int main(int argc, char **argv)
{
    Enregistrement e = {0};
    int position = 2;
    int code;

    e.fe = 2048000;

    if (argc < 3)
        return erreur(1, "arguments insuffisants");

    if (!commande_valide(argv[1]))
        return erreur(1, "commande inconnue");

    code = lire_options(argc, argv, &position, &e);

    if (code != 0)
        return code;

    code = verifier_arguments(argc, argv, position);

    if (code != 0)
        return code;

    code = lire_fichier(argv[position], &e);

    if (code != 0)
        return code;

    return executer_commande(argv[1], &e);
}
