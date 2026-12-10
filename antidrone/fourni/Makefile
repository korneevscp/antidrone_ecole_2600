# Makefile du projet antidrone. Ne pas modifier : la correction utilise l'original.
#
#   make                 construit antidrone (avec ASan et UBSan) et gen_sdr
#   make test            tous les paliers, puis le bilan
#   make test-p0         un palier (de test-p0 à test-p5 ; P2 à P4 : tests livrés le 13 décembre)
#   make test-memoire    le budget mémoire seul : gros fichier, antidrone_rapide sans sanitizer
#   make test-bonus      la commande leurres (bonus ; tests livrés le 13 décembre)
#   make test-bonus-malloc SO=../my_malloc/libmy_malloc.so    vos paliers avec votre my_malloc
#   make commits         la part des commits de chaque membre du binôme
#   make clean           efface ce qui a été construit
#
# GRAINE=1234 make test-p2 rejoue un tirage.

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wvla -g -D_DEFAULT_SOURCE -Isrc
SAN     = -fsanitize=address,undefined -fno-sanitize-recover=all
LIBS    = -lm
DEFS    =
SRC     = $(wildcard src/*.c)
HDR     = $(wildcard src/*.h)
TFLAGS  = -std=c11 -Wall -Wextra -O2 -D_DEFAULT_SOURCE -Isrc -Itests
BINAIRES = antidrone antidrone_rapide antidrone_compte test_arene gen_sdr verif
INTERDITES = system popen fork vfork execl execlp execle execv execvp execvpe execve \
             posix_spawn posix_spawnp dlopen strdup strndup asprintf vasprintf getline \
             getdelim open_memstream reallocarray

all: antidrone gen_sdr

# antidrone : le programme testé aux paliers 0 à 4, sous ASan et UBSan.
antidrone: $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(DEFS) -O1 $(SAN) $(SRC) -o $@ $(LIBS)

# antidrone_rapide : sans sanitizer, pour le budget mémoire (ASan est incompatible avec ulimit -v).
antidrone_rapide: $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(DEFS) -O2 $(SRC) -o $@ $(LIBS)

# antidrone_compte : compte les appels de votre code à malloc, calloc et realloc (palier 5).
antidrone_compte: $(SRC) $(HDR) tests/compteur.c
	$(CC) $(CFLAGS) $(DEFS) -O2 $(SRC) tests/compteur.c -o $@ \
		-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc $(LIBS)

test_arene: tests/test_arene.c src/arene.c src/arene.h
	$(CC) $(CFLAGS) $(DEFS) $(SAN) tests/test_arene.c src/arene.c -o $@ $(LIBS)

gen_sdr: tests/gen_sdr.c tests/gen.c tests/gen.h
	$(CC) $(TFLAGS) tests/gen_sdr.c tests/gen.c -o $@ -lm

verif: tests/verif.c tests/gen.c tests/gen.h
	$(CC) $(TFLAGS) tests/verif.c tests/gen.c -o $@ -lm

# Aucune fonction interdite dans src/ (README, Règles).
interdites:
	@for f in $(SRC); do \
		$(CC) $(CFLAGS) -c $$f -o interdites.o || exit 1; \
		for s in $$(nm -u interdites.o | awk '{ print $$NF }'); do \
			case " $(INTERDITES) " in *" $$s "*) \
				echo "KO  $$f appelle $$s, fonction interdite (README, Règles)"; \
				rm -f interdites.o; exit 1;; esac; \
		done; \
	done; rm -f interdites.o

test-p0: interdites antidrone verif
	@./verif P0

test-p1: interdites antidrone antidrone_rapide verif
	@./verif P1

test-p2: interdites antidrone verif
	@./verif P2

test-p3: interdites antidrone verif
	@./verif P3

test-p4: interdites antidrone verif
	@./verif P4

test-p5: interdites test_arene antidrone_compte verif
	@./verif P5

test-memoire: interdites antidrone_rapide verif
	@./verif MEMOIRE

test-bonus: interdites antidrone verif
	@./verif BONUS

test-bonus-malloc: interdites antidrone_rapide verif
	@if [ -z "$(SO)" ]; then echo "usage : make test-bonus-malloc SO=chemin/vers/libmy_malloc.so"; exit 1; fi
	@./verif MALLOC "$(abspath $(SO))"

test: interdites antidrone antidrone_rapide antidrone_compte test_arene verif
	@./verif TOUT

commits:
	@git log --no-merges --format='%an <%ae>' | sort | uniq -c | sort -rn | \
		awk '{ n[NR] = $$1; $$1 = ""; nom[NR] = $$0; t += n[NR] } \
		END { for (i = 1; i <= NR; i++) printf "%5.1f %%  %4d commits %s\n", 100 * n[i] / t, n[i], nom[i] }'

clean:
	rm -f $(BINAIRES) interdites.o

.PHONY: all interdites test test-p0 test-p1 test-p2 test-p3 test-p4 test-p5 test-memoire \
	test-bonus test-bonus-malloc commits clean
