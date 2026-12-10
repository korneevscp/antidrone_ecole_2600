/* main.c : point d'entrée d'antidrone.
 *
 * Binôme : NOM Prénom, NOM Prénom
 */

#include <stdio.h>

static int erreur(int code, const char *message)
{
    fprintf(stderr, "antidrone: %s\n", message);
    return code;
}

int main(int argc, char **argv)
{
    (void)argv;

    if (argc < 3)
        return erreur(1, "arguments insuffisants");

    return erreur(1, "commande non implementee");
}
