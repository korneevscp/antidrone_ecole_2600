/* compteur.c : compte les appels de VOTRE code à malloc, calloc et realloc (palier 5).
 * Fourni, ne pas modifier. Lié dans antidrone_compte avec -Wl,--wrap=malloc,--wrap=calloc,
 * --wrap=realloc : l'éditeur de liens redirige vers __wrap_malloc chaque appel à malloc
 * écrit dans vos fichiers. Les appels faits à l'intérieur de la libc (fopen, printf...)
 * ne passent pas par ici et ne sont pas comptés.
 * À la sortie du programme, une ligne « compteur : N » part sur la sortie d'erreur. */
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

void *__real_malloc(size_t n);
void *__real_calloc(size_t n, size_t t);
void *__real_realloc(void *p, size_t n);

static unsigned long appels;

void *__wrap_malloc(size_t n)
{
    appels++;
    return __real_malloc(n);
}

void *__wrap_calloc(size_t n, size_t t)
{
    appels++;
    return __real_calloc(n, t);
}

void *__wrap_realloc(void *p, size_t n)
{
    appels++;
    return __real_realloc(p, n);
}

__attribute__((destructor)) static void bilan(void)
{
    char ligne[64];
    int n = snprintf(ligne, sizeof(ligne), "compteur : %lu\n", appels);

    if (n > 0 && write(2, ligne, (size_t)n) < 0)
        return;
}
