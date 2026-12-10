# Projet antidrone : la chasse aux drones

| | |
|---|---|
| Lancement | jeudi 10 décembre 2026, après l'évaluation |
| Jalons | tags `v0.1` (13 décembre), `v0.2` (20 décembre), `v0.3` (3 janvier), `v1.0` (rendu) |
| Rendu | **dimanche 10 janvier 2027, 23 h 59** : le tag `v1.0` sur `main` |
| Oral | 30 minutes par binôme, semaine du 11 janvier |
| Travail | en binôme, sur un dépôt GitLab (section 4) |
| Charge | 70 à 100 heures à deux, sur un mois, fêtes comprises |
| Note | sur 20 : 17 points de projet (note commune), 3 points d'oral (dont 2 individuels) |
| Kit | `antidrone.zip` aujourd'hui (P0, P1, arène) ; **mise à jour du kit le dimanche 13 décembre** : générateur de drones et tests de P2 à P5 |

## 1. L'histoire

En décembre 2018, des drones aperçus au-dessus des pistes ont fermé l'aéroport de Gatwick,
près de Londres, pendant plus de 30 heures : un millier de vols annulés, 140 000 passagers
bloqués, et des pilotes jamais retrouvés. Depuis, les aéroports s'équipent de systèmes
antidrones, et la loi impose aux drones de diffuser par radio leur **identification** : un
numéro de série, leur position et celle de leur pilote. En 2023, des chercheurs allemands ont
même décodé la « DroneID », l'identification des drones DJI, avec une radio logicielle (SDR).

Vous êtes l'équipe antidrone d'un aéroport. Vous recevez des enregistrements radio de la bande
où les drones diffusent leur identification. Votre outil, `antidrone`, doit répondre à quatre
questions : **combien de drones ? où sont-ils ? où sont leurs pilotes ? lequel est entré dans la
zone interdite ?** Il doit aussi tenir dans 16 Mio de mémoire, même sur des heures d'enregistrement.

**Aucun matériel, aucune émission.** Tous les enregistrements sont fabriqués par le générateur
fourni, `gen_sdr`. Le protocole d'identification est inventé pour le projet, sur le modèle des
vrais : on analyse, on n'émet jamais rien. Le cours du J2 annonçait le projet sous le nom
`my_sdr` : `antidrone` le remplace, avec le même format de fichier et les mêmes premiers paliers.

## 2. Ce qu'il faut savoir avant de commencer

### 2.1 Un enregistrement I/Q est un tableau d'octets

Un SDR mesure deux valeurs à chaque instant (cours du J2) : I et Q, les deux coordonnées d'un
point qui tourne. Le format `cu8` les range octet par octet, I puis Q, sans aucun en-tête :

```
octet du fichier :   0     1     2     3     4     5    ...   2k   2k+1
                  +-----+-----+-----+-----+-----+-----+     +-----+-----+
                  | I0  | Q0  | I1  | Q1  | I2  | Q2  | ... | Ik  | Qk  |
                  +-----+-----+-----+-----+-----+-----+     +-----+-----+
                  \___________/\__________/                 \___________/
                  échantillon 0 échantillon 1                échantillon k, à l'instant k / fe

valeur de l'octet :  0 ............. 127,5 ............. 255      (octet non signé)
valeur du signal :  -1 ............... 0 ................ +1      i = (I - 127.5) / 127.5
```

- Le zéro est à 127,5 : aucun octet ne le représente exactement. Si vous ne soustrayez pas
  127,5, le signal garde une forte composante constante.
- La puissance d'un échantillon est p = i² + q². La pleine échelle, 0 dBFS, correspond à p = 1.
  En décibels : 10·log₁₀(p).
- fe est la fréquence d'échantillonnage : fe échantillons par seconde.

### 2.2 Les drones parlent en FSK : il suffit de regarder dans quel sens le point tourne

Chaque drone envoie un **paquet** environ deux fois par seconde : une courte émission en
**FSK** (modulation par déplacement de fréquence). Un bit 1 est émis à +50 kHz de la fréquence
centrale, un bit 0 à −50 kHz. Vu sans décodage, un paquet est une **rafale** : une bouffée de
puissance au-dessus du bruit. Le palier 1 repère les rafales ; le palier 2 les décode en
paquets. Rappel du cours du J2 : une fréquence positive fait tourner le point I/Q dans le sens
inverse des aiguilles d'une montre ; une fréquence négative, dans le sens des aiguilles :

```
   bit 1 : f = +50 kHz                       bit 0 : f = −50 kHz
   le point tourne dans le sens               le point tourne dans le sens
   inverse des aiguilles : Δφ > 0             des aiguilles : Δφ < 0

          Q    P1                                    Q
          |   /                                      |
          |  /                                       |
          | /                                        |
          +---------- P0    I                        +---------- P0    I
                                                      \
                                                       \
                                                        P1
```

P0 et P1 sont deux échantillons successifs ; Δφ est l'angle dont le point tourne de P0 à P1.
Pas besoin de calculer cet angle : le signe de **r = i[n−1]·q[n] − q[n−1]·i[n]** est celui de
Δφ. Si r > 0, le point tourne dans le sens inverse des aiguilles : le bit vaut 1.

## 3. Mise en route

Le dossier `fourni/` est dans `antidrone.zip`, avec cet énoncé. Créez d'abord votre dépôt
(section 4), clonez-le, puis copiez-y le kit, fichiers cachés compris :

```sh
git clone <adresse de votre dépôt> antidrone
cp -r fourni/. antidrone/ && cd antidrone # le /. copie aussi .gitignore et .gitlab/
make                                      # construit antidrone (ASan, UBSan) et gen_sdr
make test-p0                              # les tests d'un palier, de test-p0 à test-p5
make test                                 # tout, puis le bilan
GRAINE=1234 make test-p1                  # rejoue un tirage (graine affichée en tête)
make clean
```

**Mise à jour du kit, dimanche 13 décembre.** Elle ajoute à `tests/` le générateur de drones
et les tests de P2 à P5 ; `src/` n'est pas touché. Copiez le nouveau `tests/` dans votre dépôt,
par une merge request. D'ici là, `make test` affiche « à venir » pour P2 à P4.

| Fourni | Rôle | Modifiable |
|---|---|---|
| `Makefile` | construction et tests | **non** |
| `src/main.c` | squelette : il compile et ne fait rien | oui, c'est votre code |
| `src/arene.h`, `src/pool.h` | les contrats de vos allocateurs (palier 5) | **non** |
| `src/arene.c`, `src/pool.c` | squelettes des allocateurs | oui |
| `tests/` | générateur, tests, compteur de malloc | **non** |
| `.gitlab/merge_request_templates/` | modèle de description d'une merge request | oui |
| `banc/Dockerfile` | conteneur de travail, si vous n'êtes pas sous Linux | **non** |
| `.gitignore` | ignore les binaires, les enregistrements et les images | oui |

Ajoutez autant de `.c` et de `.h` que vous voulez dans `src/` : le Makefile compile tous les
`src/*.c`. La correction remet les originaux du `Makefile`, de `tests/`, de `src/arene.h`, de
`src/pool.h` et de `banc/Dockerfile`.

| Programme construit | Options | Sert à |
|---|---|---|
| `antidrone` | `-O1`, ASan et UBSan | les tests des paliers 0 à 4 |
| `antidrone_rapide` | `-O2`, sans ASan ni UBSan | les budgets mémoire (ASan est incompatible avec `ulimit -v`), valgrind |
| `antidrone_compte` | `-O2`, compteur de malloc et de free | les paliers 3 et 5 |
| `test_arene` ; `test_pool` (13 décembre) | ASan et UBSan | les tests de vos allocateurs |

Travaillez sous Linux x86-64 (votre VM Ubuntu, WSL). Il faut `gcc`, `make`, environ 1 Gio de
disque libre et, pour vos propres vérifications, `valgrind`. Sans Linux, utilisez le conteneur :

```sh
docker build -t antidrone-banc banc/
docker run --rm -it -u "$(id -u):$(id -g)" -e HOME=/tmp --cap-add=SYS_PTRACE \
  --security-opt seccomp=unconfined -v "$PWD":/w -w /w antidrone-banc bash
```

### 3.1 Fabriquer ses enregistrements

Chaque commande de `gen_sdr` fabrique une **scène** : un enregistrement et sa vérité.

```sh
./gen_sdr rafales 42 r.sdr             # pour le palier 1 ; 42 : la graine du tirage
./gen_sdr gros 1 /tmp/gros.sdr         # 256 Mio, pour le budget mémoire
./gen_sdr pieges                       # la liste des fichiers piégés du palier 0
./gen_sdr piege meta-enorme 1 x.sdr    # un seul piège, ici meta-enorme
```

Avec la mise à jour du 13 décembre :

```sh
./gen_sdr drones 42 d.sdr              # 3 à 6 drones, 30 s
./gen_sdr mission dupont-martin m.sdr  # votre mission : 90 s, environ 172 Mio
./gen_sdr paquets-pieges 7 p.sdr       # paquets corrompus, tronqués, mensongers
./gen_sdr foule 3 500 f.sdr            # 500 drones, les uns après les autres
./gen_sdr leurres 5 l.sdr              # pour le bonus
```

`gen_sdr` affiche la **vérité**, c'est-à-dire ce qu'`antidrone` doit trouver, dans le format
d'`antidrone`. Comparez-y votre sortie aussi souvent que vous voulez. Pour la mission,
remplacez `dupont-martin` par vos deux noms, sous la même forme : chaque binôme a la sienne, et
vous la montrerez à l'oral. Effacez les gros fichiers après usage.

## 4. Travailler comme une vraie équipe

Le projet se mène comme en entreprise : un dépôt partagé, des tâches, des relectures, des
jalons. C'est noté (2 points) et c'est le sujet d'une partie de l'oral.

| Pratique | Ce qui est attendu |
|---|---|
| **Dépôt** | un projet GitLab `antidrone` sur gitlab.2600.dc, vous deux en Maintainer, votre professeur (@marouane) en Reporter |
| **`main` protégée** | personne ne pousse directement sur `main` : tout passe par une merge request (Settings > Repository > Protected branches) |
| **Issues** | une issue par tâche, au moins une par palier, assignée à l'un de vous, avec un label `P0` à `P5` ou `bug` |
| **Branches** | une branche par issue, nommée d'après elle : `p2-crc`, `p3-table-hachage` |
| **Merge requests** | le modèle fourni (`.gitlab/merge_request_templates/`) : ce qui change, comment tester, **la sortie de `make test` collée par l'auteur** ; puis **relue et approuvée par l'autre**, avec au moins un commentaire utile, et fusionnée. On ne fusionne jamais une branche dont `make test` échoue |
| **Commits** | petits, avec un message clair (« P2 : calcul du CRC-16 ») ; chacun avec **sa propre identité** (`git config user.name` et `user.email` dans le dépôt) |
| **Jalons** | un tag par jalon sur `main` (section 11) : c'est là que votre professeur regarde où vous en êtes |
| **Votre README** | à la racine de votre dépôt : ce que fait l'outil, comment le compiler et le lancer, l'architecture (un schéma des modules), qui a fait quoi |

`make commits` affiche la part de commits de chacun, hors fusions. **Chaque élève doit avoir au
moins 30 % des commits.** Répartissez-vous les paliers, mais chacun doit connaître tout le
code : la relecture des merge requests sert à cela, et l'oral le vérifie.

## 5. L'interface d'antidrone

### 5.1 La ligne de commande

```
./antidrone <commande> [options] fichier...
```

| Commande | Palier | Fichiers | Ce qu'elle fait |
|---|---|---|---|
| `info` | P0 | 1 | décrit l'enregistrement |
| `puissance` | P1 | 1 | puissance moyenne, en dBFS |
| `rafales` | P1 | 1 | début, fin et puissance de chaque émission |
| `paquets` | P2 | 1 | décode chaque paquet d'identification |
| `pistes` | P3 | 1 | regroupe les paquets par drone : une piste par drone |
| `carte` | P4 | 2 : entrée, puis sortie `.ppm` | dessine la carte : drones, pilotes, zone interdite |
| `alertes` | P4 | 1 | chaque entrée d'un drone dans la zone interdite |
| `leurres` | bonus | 1 | les faux drones |

Une seule option existe : `-e fe`. Elle donne la fréquence d'échantillonnage d'un `.cu8`, en
hertz : un entier de 1 000 à 20 000 000, écrit en chiffres et séparé de `-e` par une espace.
Sans `-e`, fe vaut 2 048 000 Hz. Avec un `.sdr`, l'option est acceptée mais sans effet : l'en-tête
fait foi.

- Les options viennent juste après la commande, avant les fichiers. Tant qu'un argument
  commence par le caractère `-` à cet endroit, c'est une option. Ensuite, tout est fichier.
- Une valeur d'option s'écrit en chiffres seulement (`2048k` est refusé), dans les bornes.
- Une option inconnue, sans valeur ou donnée deux fois : erreur d'utilisation.
- Un fichier d'entrée finit par `.sdr` (section 6) ou `.cu8` ; la sortie de `carte` finit par
  `.ppm`. Toute autre fin de nom : erreur d'utilisation.

### 5.2 Codes de retour et erreurs

| Code | Sens | Exemples |
|---|---|---|
| 0 | succès | |
| 1 | erreur d'utilisation | commande inconnue, option invalide, mauvais nombre de fichiers, extension |
| 2 | fichier | ouverture ou lecture impossible, image impossible à créer ou à écrire |
| 3 | pas un `.sdr` | magic faux, version différente de 1 |
| 4 | en-tête hors bornes | fe, nombre ou longueur des métadonnées, caractère de contrôle, 0 échantillon |
| 5 | taille incohérente | fichier tronqué, octets de données en trop ou en moins, `.cu8` vide ou impair |
| 6 | fichier valide, commande impossible | `paquets`, `pistes`, `carte`, `alertes` ou `leurres` si fe n'est pas un multiple de 25 000, ou vaut moins de 100 000 Hz |
| 7 | mémoire insuffisante | `malloc`, arène ou pool à court de place |

- En cas d'erreur : **exactement une ligne** sur la sortie d'erreur, qui commence par
  `antidrone: ` (le texte qui suit est libre), et **rien** sur la sortie standard.
- Les contrôles se font dans cet ordre : 1. la ligne de commande (code 1), avant d'ouvrir le
  moindre fichier ; 2. le fichier d'entrée : ouverture, en-tête et taille (codes 2 à 5) ;
  3. la commande, selon fe (code 6) ; 4. pour `carte`, la création de l'image (code 2) ;
  5. le traitement.
- Les codes 1 à 6 arrivent avant toute sortie. Un code 7, ou un code 2 à l'écriture de l'image,
  peut suivre des lignes déjà écrites ; `carte` n'écrit sa ligne qu'après l'image.
- Un paquet corrompu n'est **pas** une erreur : c'est une ligne `rejeté` (palier 2).

### 5.3 Les sorties, au caractère près

Chaque bloc montre un exemple de sortie, puis la chaîne de format `printf` ; une remarque
éventuelle suit, à droite. Les nombres sont écrits avec un point décimal. Un `uint64_t` s'affiche
avec `%llu` après conversion en `unsigned long long`.

**`info`**

```
format : sdr                            "format : %s\n"           sdr ou cu8
version : 1                             "version : %u\n"          0 pour un .cu8
fe : 1000000 Hz                         "fe : %u Hz\n"
fc : 2440000000 Hz                      "fc : %llu Hz\n"          0 pour un .cu8
échantillons : 90000000                 "échantillons : %llu\n"
durée : 90.000 s                        "durée : %.3f s\n"        échantillons / fe
métadonnées : 2                         "métadonnées : %u\n"      0 pour un .cu8
méta 1 : mission=dupont-martin          "méta %u : %s\n"          une ligne par métadonnée
méta 2 : lieu=aéroport 2600
```

**`puissance`** : `"puissance : %.2f dBFS\n"`, la moyenne de p sur tout le fichier.

**`rafales`** : le nombre, puis une ligne par rafale :

```
rafales : 2                                       "rafales : %zu\n"
rafale 1 : début 0.376 s, fin 0.507 s, puissance -21.9 dBFS
                          "rafale %zu : début %.3f s, fin %.3f s, puissance %.1f dBFS\n"
```

**`paquets`** : une ligne par paquet détecté, dans l'ordre, puis le bilan :

```
paquet 1 : 0.412 s, DRN-4F21 n° 17, drone (1250 ; -340) alt 120 m, pilote (1810 ; -95)
paquet 2 : 0.655 s, rejeté : somme
paquet 3 : 0.903 s, ignoré : type 0x02
paquets : 3, valides : 1
   "paquet %zu : %.3f s, %s n° %u, drone (%d ; %d) alt %u m, pilote (%d ; %d)\n"
   "paquet %zu : %.3f s, rejeté : %s\n"      synchro, longueur, tronqué, somme ou série
   "paquet %zu : %.3f s, ignoré : type 0x%02x\n"
   "paquets : %zu, valides : %zu\n"
```

**`pistes`** : une ligne par piste, quand elle se **ferme** (section 7, P3), puis le total. Une
ligne donne : le numéro de série, le nombre de paquets, le premier et le dernier instant, la
distance parcourue, l'altitude maximale et la vitesse maximale (vmax). Une piste d'un seul
paquet a 0 m et une vmax de 0.0 :

```
piste 1 : DRN-09AA, 25 paquets, 0.301 s à 12.488 s, 1534 m, alt max 85 m, vmax 18.2 m/s
pistes : 1
   "piste %zu : %s, %zu paquets, %.3f s à %.3f s, %.0f m, alt max %u m, vmax %.1f m/s\n"
   "pistes : %zu\n"
```

**`carte`** : `"carte : 801 x 801, %zu points, %zu pilotes\n"`, et l'image (P4). points : le
nombre de paquets valides de type 0x01, même hors de l'image ; pilotes : le nombre de pistes.

**`alertes`** : une ligne par alerte, dans l'ordre du temps, puis le total :

```
alerte 1 : 41.920 s, DRN-4F21 dans la zone, à 980 m de la tour, pilote (1810 ; -95)
alertes : 1
   "alerte %zu : %.3f s, %s dans la zone, à %.0f m de la tour, pilote (%d ; %d)\n"
   "alertes : %zu\n"
```

**`leurres`** (bonus) : une ligne par anomalie, dans l'ordre du temps, puis le total :

```
leurre 1 : 12.204 s, DRN-77B0, saut de 1500 m en 0.502 s
leurre 2 : 30.411 s, DRN-77B0, n° 41 déjà reçu en (220 ; 310)
leurres : 2
   "leurre %zu : %.3f s, %s, saut de %.0f m en %.3f s\n"
   "leurre %zu : %.3f s, %s, n° %u déjà reçu en (%d ; %d)\n"
   "leurres : %zu\n"
```

## 6. Le format `.sdr`, octet par octet

Tous les entiers du conteneur sont **little-endian** (octet de poids faible d'abord) et non
signés.

| Octets | Taille | Champ | Valeurs permises |
|---|---|---|---|
| 0 à 3 | 4 | magic | les 4 caractères `IQ26` (0x49 0x51 0x32 0x36) |
| 4 à 5 | 2 | version | 1 |
| 6 à 7 | 2 | nb_meta : nombre de métadonnées | 0 à 16 |
| 8 à 11 | 4 | fe, en Hz | 1000 à 20000000 |
| 12 à 19 | 8 | fc, fréquence centrale, en Hz | toutes |
| 20 à 27 | 8 | nb_ech : nombre d'échantillons | au moins 1 |
| 28 ... | | nb_meta métadonnées, l'une après l'autre | |
| ... | | les échantillons cu8 : exactement 2 × nb_ech octets, jusqu'à la fin du fichier | |

Une métadonnée commence par 4 octets de longueur (1 à 1024). Suit le texte, sans `'\0'` final.
Il ne contient aucun octet de contrôle : ni 0x00 à 0x1f, ni 0x7f. Les octets 0x80 et plus
(lettres accentuées en UTF-8) sont permis.

Exemple : un fichier de 2 échantillons avec une métadonnée `lieu=labo` :

```
49 51 32 36  01 00  01 00  40 42 0f 00  00 72 6f 91 00 00 00 00  02 00 00 00 00 00 00 00
\ magic  /  vers.  nb_meta  fe=1000000  \  fc = 2440000000     / \  nb_ech = 2          /
09 00 00 00  6c 69 65 75 3d 6c 61 62 6f   80 7f  ff 01
\ long. 9 / \  "lieu=labo"            /  \ I0 Q0  I1 Q1 /
```

**Ordre des contrôles** (le premier défaut donne le code) :

1. Les 28 premiers octets doivent être présents : sinon 5.
2. magic, puis version : sinon 3.
3. nb_meta, puis fe, puis nb_ech : sinon 4.
4. Pour chaque métadonnée, dans l'ordre : ses 4 octets de longueur présents (sinon 5) ;
   longueur dans les bornes (sinon 4) ; tout le texte présent (sinon 5) ; aucun octet de
   contrôle (sinon 4).
5. Les octets restants doivent être exactement 2 × nb_ech : sinon 5. Attention : 2 × nb_ech
   peut dépasser la plus grande valeur d'un `uint64_t`.

Un `.cu8` n'a pas d'en-tête : sa taille doit être paire et non nulle (sinon 5).

## 7. Les paliers

Faites-les dans l'ordre. Chaque palier a sa propre cible de test. Un lancement est limité à
10 secondes et à 64 Mio de sortie ; un test de budget mémoire, à 60 secondes. Les tests tournent
sous ASan et UBSan : un débordement, une fuite ou un dépassement d'entier signé fait échouer le
test, rapport à l'appui. Les fichiers sont tirés au hasard à chaque lancement.

### P0 : format et lecture sûre d'une entrée hostile

Écrivez la ligne de commande (section 5) et `info`. Lisez l'en-tête **champ par champ**, octet
par octet : jamais un `fread` dans une `struct` (fc est à l'octet 12, pas un multiple de 8).

Le test vérifie : 12 erreurs d'utilisation (code 1) ; un fichier inexistant (code 2) ; `info`
sur cinq `.sdr` valides au caractère près (métadonnées au hasard, 16 métadonnées, une de 1024
octets, fe à une borne, fc sur 64 bits) et sur un `.cu8` avec et sans `-e` ; et **20 fichiers
piégés** (`./gen_sdr pieges`), chacun avec son code, une seule ligne sur la sortie d'erreur,
rien sur la sortie standard et aucun rapport d'ASan.

### P1 : flux, puissance, rafales, budget mémoire

**Lisez en flux** : un tampon de taille fixe, rempli par `fread` dans une boucle. Jamais le
fichier entier en mémoire.

`puissance` : la moyenne de p sur tous les échantillons, en dBFS.

`rafales` trouve les émissions dans un bruit dont le niveau **change** : un seuil fixe ne marche
pas. L'algorithme de référence :

1. Découpez le signal en blocs de B = fe / 1000 échantillons (1 ms, division entière) ; le
   dernier bloc incomplet est ignoré. La puissance d'un bloc est la moyenne de ses p.
2. Le **plancher de bruit** est la moyenne des 100 dernières puissances de blocs **sans
   émission**, gardées dans un **tampon circulaire** de 100 valeurs. Les 100 premiers blocs ne
   servent qu'à le remplir.
3. Ensuite, un bloc est **actif** si sa puissance dépasse 10 fois le plancher (+10 dB). Un bloc
   inactif entre dans le tampon ; un bloc actif n'y entre pas.
4. Une rafale commence au premier bloc actif et finit au premier bloc inactif qui suit.
   L'instant d'un bloc, en secondes, est l'indice de son premier échantillon divisé par fe. Une
   rafale encore active à la fin du fichier finit à la fin du dernier bloc complet. Sa
   puissance est la moyenne de ses blocs, en dBFS.
5. Rangez les rafales dans un **tableau dynamique** dont la capacité double quand il est plein.
   Au palier 5, ce tableau viendra de votre arène (`arene_agrandir`).

Le test vérifie `puissance` (à 0,05 dB près) et `rafales` (nombre exact, début et fin à 3 ms,
puissance à 1 dB) sur plusieurs fichiers, puis le **budget** : les deux commandes sur un `.sdr`
de 256 Mio, par `antidrone_rapide`, dans **16 Mio** d'espace d'adressage (`ulimit -v 16384`).
Un programme vide en prend déjà 2,5 Mio. `make test-memoire` lance le budget seul.

### P2 : décoder les paquets d'identification

**Le paquet**, bit par bit, chaque octet poids fort d'abord :

| Bits | Champ | Valeur |
|---|---|---|
| 0 à 7 | préambule : bits alternés qui annoncent le paquet (non vérifié) | 0xAA (1, 0, 1, 0, 1, 0, 1, 0) |
| 8 à 23 | synchro : le mot qui marque le début des données | 0x2DD4 |
| 24 à 31 | L : longueur de la charge utile, en octets | 1 à 64 |
| 32 ... | la charge utile : L octets | |
| puis 16 bits | CRC-16 de L et de la charge utile | |

Le **CRC-16** (variante CCITT-FALSE) porte sur l'octet L puis sur les L octets de la charge
utile. Il se calcule bit par bit :

1. Le registre, sur 16 bits, part de 0xFFFF.
2. Pour chaque octet, faites un OU exclusif entre le registre et l'octet décalé de 8 bits vers
   la gauche.
3. Puis, 8 fois de suite : si le bit de poids fort du registre vaut 1, décalez le registre d'un
   bit vers la gauche, puis faites un OU exclusif avec 0x1021 ; sinon, décalez-le seulement.
   Gardez 16 bits.

**Contrôle** : sur les 9 octets du texte `123456789`, le résultat vaut 0x29B1. Le CRC est
transmis poids fort d'abord.

**La charge utile de position** (type 0x01, L = 21). Ses entiers sont **big-endian**, l'ordre
des réseaux : l'inverse du conteneur `.sdr`. Les positions sont en mètres, par rapport à la
tour de contrôle : x vers l'est, y vers le nord.

| Octets | Champ | Type |
|---|---|---|
| 0 | type | 0x01 |
| 1 à 8 | numéro de série | 8 caractères ASCII imprimables (0x20 à 0x7e), sans `'\0'` |
| 9 à 10 | n° du paquet | entier non signé, 16 bits |
| 11 à 12, 13 à 14 | x, y du drone | entiers signés, 16 bits |
| 15 à 16 | altitude | entier non signé, 16 bits |
| 17 à 18, 19 à 20 | x, y du pilote | entiers signés, 16 bits |

**La démodulation de référence** (la modulation : section 2.2) :

1. S = fe / 25 000 échantillons par bit (25 000 bits par seconde). fe doit être un multiple de
   25 000 et valoir au moins 100 000 Hz (S ≥ 4) : sinon code 6.
2. Lissez p par une **moyenne glissante** sur les W = S / 4 derniers échantillons (tampon
   circulaire). Calculez le plancher de bruit comme au palier 1, à une différence près : un
   bloc n'entre dans le tampon que si aucun de ses échantillons n'est allumé. Un échantillon est
   **allumé** (l'équivalent d'« actif » pour un bloc) quand p lissée dépasse 10 fois le
   plancher. Ne cherchez aucun paquet pendant les 100 premiers blocs.
3. Un paquet **commence** au premier échantillon allumé : son début est l'indice de cet
   échantillon moins W / 2 (division entière). Il **finit** après 2·S échantillons éteints de
   suite, ou à la fin du fichier. Il compte n = (dernier échantillon allumé + 1 − début) / S
   bits (division entière). L'instant affiché est son début divisé par fe.
4. Le bit k occupe les échantillons de début + k·S à début + (k + 1)·S − 1. Sa valeur : le signe
   de la somme des r = i[n−1]·q[n] − q[n−1]·i[n] sur la **moitié centrale** du bit (de
   début + k·S + S/4 à début + k·S + 3S/4 − 1). Somme positive : 1 ; sinon 0.
5. Vérifiez, dans cet ordre, et rejetez le paquet au premier défaut : moins de 24 bits, ou une
   synchro fausse (`synchro`) ; moins de 32 bits (`tronqué`) ; L hors de 1 à 64 (`longueur`) ;
   moins de 32 + 8·L + 16 bits (`tronqué`) ; le CRC (`somme`). Un paquet sain d'un autre type
   que 0x01 est `ignoré`. Un paquet de type 0x01 dont L ne vaut pas 21, ou dont le numéro de
   série contient un caractère non imprimable, est rejeté (`série`).

Ce que garantit le générateur : fe vaut 1 000 000 ou 2 000 000 Hz ; des paquets au moins
15 dB au-dessus du bruit, séparés d'au moins 3 ms ; rien pendant les 150 premières ms.
`./gen_sdr paquets-pieges` fabrique les cas limites : synchro cassée, L à 0 ou à 255, paquet
coupé, CRC faux, série avec un octet de contrôle, type inconnu. **Une longueur mensongère ne
doit jamais vous faire lire hors de vos tampons.**

Le test vérifie `paquets` sur trois scènes `drones` et deux `paquets-pieges` : toutes les
lignes dans l'ordre, chaque champ exact et l'instant à 1 ms près, puis le bilan ; puis le
code 6 avec fe = 1 024 000 Hz.

### P3 : les pistes, une par drone

`pistes` regroupe les paquets valides de type 0x01 par **numéro de série**. Pour chaque drone,
une piste : premier et dernier instant, nombre de paquets, **trajectoire** (la liste de ses
positions), distance parcourue (somme des segments, à plat), altitude maximale, vitesse
maximale (entre deux paquets successifs : longueur du segment divisée par le temps écoulé).

- Retrouvez la piste d'un numéro de série par une **table de hachage** écrite par vous (FNV-1a
  sur les 8 octets, par exemple), qui **double** quand elle est remplie aux trois quarts.
- La trajectoire (n° et position de chaque paquet) est un **tableau dynamique** qui grandit
  avec `realloc`. Elle sert au bonus « leurres » et à votre rapport mémoire. Au palier 5, pistes
  et trajectoires viendront de pools, en morceaux de taille fixe : y penser dès maintenant
  évite de tout réécrire.
- Un drone qui n'a rien émis depuis **10 secondes** est parti : sa piste se **ferme**. À chaque
  paquet valide, fermez d'abord toutes les pistes dont le dernier paquet a commencé plus de
  10 × fe échantillons avant lui (comparaison stricte, en échantillons), dans l'ordre de leur
  premier paquet. Un numéro de série qui revient après la fermeture de sa piste ouvre une
  nouvelle piste. À la fin du fichier, fermez toutes
  celles qui restent, dans le même ordre. **Une piste fermée est affichée, puis libérée** :
  sa mémoire est rendue tout de suite, pas à la fin du programme.

Le test vérifie `pistes` sur trois scènes `drones` (ordre et numéros de série exacts, nombre de
paquets exact, instants à 1 ms près, distance à 1 m près, vitesse à 0,1 m/s près, altitude
exacte), puis la
**mémoire** : `antidrone_compte` mesure le pic de votre tas sur une `foule` de 50 drones, puis
de 500 drones (jamais plus de 20 à la fois). **Le second pic ne doit pas dépasser 1,5 fois le
premier** : une piste fermée qui n'est pas libérée fait grandir le tas avec le nombre de drones
déjà partis.

### P4 : la carte et les alertes

**`carte mission.sdr carte.ppm`** dessine une image PPM de 801 × 801 pixels, au format binaire
`P6` : l'en-tête exact `P6\n801 801\n255\n`, puis 801 × 801 pixels de 3 octets (rouge, vert,
bleu), ligne par ligne, de haut en bas. Un pixel vaut **10 m**, la tour est au centre :

- position (x ; y) en mètres, pixel u = 400 + lround(x / 10.0) en colonne, v = 400 − lround(y / 10.0)
  en ligne (le nord en haut) ; un pixel hors de l'image n'est pas dessiné ;
- dans cet ordre, chaque couche recouvrant la précédente :

| Couche | Dessin | Couleur |
|---|---|---|
| fond | toute l'image | blanc (255, 255, 255) |
| zone interdite | les pixels tels que lround(√((u − 400)² + (v − 400)²)) = 100 : un cercle de 1 km de rayon | rouge (200, 0, 0) |
| traces | chaque paquet valide de type 0x01, dans l'ordre : un carré de 3 × 3 pixels centré sur le drone | noir (0, 0, 0) |
| pilotes | pour chaque piste, dans l'ordre de son premier paquet : une croix droite (+) d'un pixel d'épaisseur, centrée sur la **dernière** position connue de son pilote : les pixels (u + d ; v) et (u ; v + d), pour d de −3 à 3, soit 13 pixels | bleu (0, 0, 200) |
| tour | un carré de 5 × 5 pixels au centre | vert (0, 150, 0) |

L'image tient en mémoire (1,8 Mio) : allouez-la une fois, dessinez, écrivez-la. Ouvrez-la avec
`eog`, `feh` ou GIMP : vous **voyez** vos drones et leurs pilotes.

**`alertes`** : la zone interdite est le disque de 1000 m de rayon centré sur la tour. Une
alerte naît à chaque paquet valide où un drone est dans la zone (distance à plat ≤ 1000 m),
alors que le paquet valide précédent de **sa piste** était dehors, ou que c'est le premier
paquet de la piste. Dans `carte` et `alertes`, un drone est une piste au sens de P3.

Le test vérifie : l'image, **octet pour octet**, sur deux scènes `drones` et une mission
(comparée à celle de la référence) ; la ligne de `carte` ; l'image impossible à créer (code 2)
et une sortie qui ne finit pas par `.ppm` (code 1) ; `alertes` sur trois scènes, lignes exactes
et instants à 1 ms près.

### P5 : la mémoire, votre arène et votre pool

**L'arène.** Écrivez `src/arene.c` selon `src/arene.h` : l'allocateur « bump » de la semaine de
C. Une zone obtenue d'un seul `malloc`, servie de bas en haut, rendue d'un coup.

| Fonction | Contrat |
|---|---|
| `arene_init(a, taille)` | réserve la zone ; base multiple de 16 ; pos et pic à 0 ; renvoie 0, ou −1 si taille vaut 0 ou si la mémoire manque |
| `arene_alloc(a, n)` | renvoie base + pos, puis avance pos de n arrondi au multiple de 16 supérieur. NULL, sans rien changer, si n vaut 0 ou si la place manque. Attention : l'arrondi de n proche de `SIZE_MAX` déborde |
| `arene_agrandir(a, p, anc, nouv)` | p NULL : comme `arene_alloc(a, nouv)`. nouv ≤ anc : renvoie p. p dernier bloc servi : grandit sur place. Sinon : nouveau bloc, copie des anc premiers octets. Place insuffisante : NULL, p intact |
| `arene_vider(a)` | pos revient à 0 ; pic ne change pas |
| `arene_liberer(a)` | rend la zone ; les champs à 0 et base à NULL ; sans effet si base est déjà NULL |

**Le pool.** Une arène ne rend rien avant la fin. Or vos pistes naissent et meurent. Écrivez
`src/pool.c` selon `src/pool.h` : des blocs **de taille fixe**, pris dans l'arène, et une
**liste libre** chaînée **à l'intérieur des blocs libres** eux-mêmes.

| Fonction | Contrat |
|---|---|
| `pool_init(p, a, taille, n)` | prend dans l'arène `a` la place de `n` blocs de `taille` octets (`taille` arrondie au multiple de 16, au moins 16) ; tous libres ; renvoie 0, ou −1 si `taille` ou `n` vaut 0, ou si l'arène manque de place |
| `pool_prendre(p)` | renvoie un bloc libre, ou NULL s'il n'y en a plus |
| `pool_rendre(p, bloc)` | remet le bloc dans la liste libre ; sans effet si bloc est NULL |
| `p->pris`, `p->pic` | le nombre de blocs pris maintenant, et le plus grand nombre atteint |

**Aucun malloc dans la boucle de traitement.** Créez l'arène au démarrage. Tous vos tampons
en viennent ; les pistes, et leurs trajectoires découpées en **morceaux de taille fixe**, viennent
de pools : le tableau dynamique du palier 3 cède la place à des morceaux de taille fixe. Votre
code appelle `malloc`, `calloc` et `realloc` **au plus 4 fois par exécution**, quelle que soit
la taille du fichier (les allocations internes de la libc, dans `fopen` ou `printf`, ne
comptent pas). Arène ou pool plein : code 7.

Ce que garantit le générateur : au plus 32 pistes ouvertes à la fois, 600 paquets par piste et
10 000 rafales par fichier. Votre arène doit tenir, avec le reste, dans le budget de 16 Mio.

**Le rapport.** Écrivez `RAPPORT_MEMOIRE.md`, une à deux pages, avec exactement ces cinq titres :

| Titre | Ce que vous y mettez |
|---|---|
| `## Carte mémoire` | où vit chaque structure d'`antidrone` : pile, tas, arène, pools, données statiques ; un schéma |
| `## Taille des tampons et des pools` | la taille de chacun et pourquoi (pas « parce que ça marche ») |
| `## Pic mémoire mesuré` | le pic d'`antidrone_rapide` sur votre mission et sur une foule (`make classement`), et ce qui le compose |
| `## Une fuite, trouvée et corrigée` | une fuite ou un débordement de votre projet, réel ou provoqué exprès : comment vous l'avez vu (ASan, valgrind), et la correction (lien vers la merge request) |
| `## ASan et l'arène` | ASan voit-il un débordement à l'intérieur de votre arène ? Essayez, expliquez |

Aujourd'hui, `make test-p5` vérifie l'arène et les cinq titres du rapport ; le pool et le
compteur arrivent avec la mise à jour du 13 décembre. Le test complet vérifie `test_arene` et
`test_pool` (blocs alignés et distincts, épuisement, rendu puis
reprise, NULL, compteurs, aucune fuite), puis `antidrone_compte` : `paquets`, `pistes`,
`carte` et `alertes` réussissent sur une petite et une grosse foule avec **le même nombre**
d'appels à malloc, 4 au plus ; enfin les cinq titres du rapport. Le contenu est noté à la lecture.

## 8. Barème

| Partie | Vérifié par | Points |
|---|---|---|
| P0 : format et lecture sûre | `make test-p0` | 2 |
| P1 : flux, rafales, budget mémoire | `make test-p1` | 2,5 |
| P2 : démodulation et paquets | `make test-p2` | 3 |
| P3 : pistes, table de hachage, libération | `make test-p3` | 2,5 |
| P4 : carte et alertes | `make test-p4` | 2 |
| P5 : arène, pool, aucun malloc dans la boucle | `make test-p5` | 1 |
| Rapport mémoire | lecture | 1 |
| Travail d'équipe sous git | le dépôt (section 4) et `make commits` | 2 |
| Lisibilité du code et README du dépôt | lecture | 1 |
| **Projet, note commune** | | **17** |
| Oral | section 10 | 3 |
| Bonus | section 13 | + 2 au plus |

- Chaque palier est noté au prorata de ses tests réussis. La correction relance les tests avec
  d'autres tirages et des tests cachés du même genre.
- Les refus d'utilisation (code 1) ne comptent que si un autre test du même palier réussit.
- Un avertissement empêche la compilation (`-Werror`), donc 0 partout ; un rapport d'ASan,
  d'UBSan ou de LeakSanitizer rend le test KO.
- Travail d'équipe : chacun au moins 30 % des commits (0,5) ; au moins une merge request par
  palier, relue par l'autre (0,5) ; issues et tags de jalons (0,5) ; un historique propre, sans
  binaire, `main` jamais poussée en direct (0,5).
- Lisibilité : fonctions de 40 lignes au plus, noms clairs, commentaires utiles, pas de code
  mort, un README de dépôt qui permet à un inconnu de compiler et de lancer l'outil.
- Un code qui reconnaît les tests ou renvoie des valeurs apprises vaut 0 au palier concerné.
- La note est plafonnée à 20. P0 à P2, un dépôt propre et un oral correct donnent la moyenne.

## 9. Règles

| Sujet | Règle |
|---|---|
| Langage | C11 brut, compilé par `gcc -std=c11 -Wall -Wextra -Werror -Wvla` |
| Bibliothèques | la libc et la libm (`sqrt`, `atan2`, `log10`, `lround`, etc.) ; aucune bibliothèque de traitement du signal ou d'image, aucun code copié |
| Fonctions interdites | `make` refuse : `system`, `popen`, `fork`, la famille `exec`, `dlopen` (on n'appelle aucun autre programme) ; `strdup`, `strndup`, `asprintf`, `getline`, `open_memstream`, `reallocarray` (elles allouent hors du compteur) |
| Pile | pas de VLA (`-Wvla`), pas d'`alloca` |
| Fichiers | ne modifiez ni le `Makefile`, ni `tests/`, ni `src/arene.h`, ni `src/pool.h`, ni `banc/Dockerfile` |
| Explication | chaque ligne doit pouvoir être expliquée par chacun de vous deux |
| Éthique | on analyse des fichiers fabriqués ; jamais d'émission, jamais d'écoute d'un vrai drone |

## 10. L'oral : 30 minutes par binôme

| Temps | Partie | Ce qui est regardé |
|---|---|---|
| 5 min | **Démo** | le jury génère une mission que vous n'avez jamais vue ; vous lancez `info`, `paquets`, `pistes`, `carte` (on ouvre l'image) et `alertes` |
| 10 min | **Présentation à deux** (5 diapositives au plus) | l'architecture et ses modules ; vos structures de données et la carte mémoire ; un bug mémoire trouvé et corrigé ; votre organisation sous git (montrez une merge request et sa relecture) |
| 15 min | **Questions individuelles** (7 minutes chacun) | vous expliquez une fonction écrite **par l'autre** (`git blame`) ; une question de mémoire (où vit ce tampon ? que se passe-t-il si L vaut 255 ?) ; une question du cours (sens de rotation I/Q, dB, Nyquist) |

Notation : démo et présentation, 1 point commun ; questions, 2 points individuels.

## 11. Calendrier et jalons

| Période | Objectif | Jalon, sur `main` |
|---|---|---|
| Semaine 1 (10 au 13 décembre) | dépôt, protection de `main`, issues ; lecture de l'énoncé ; ligne de commande, `info`, les 20 pièges : **P0** | `v0.1`, dimanche 13 décembre |
| Semaine 2 (14 au 20 décembre) | lecture en flux, `puissance`, `rafales`, budget : **P1** ; le CRC et son contrôle | `v0.2`, dimanche 20 décembre |
| Semaines 3 et 4 : fêtes (21 décembre au 3 janvier) | démodulation et `paquets` : **P2** ; table de hachage et `pistes` : **P3** | `v0.3`, dimanche 3 janvier |
| Semaine 5 (4 au 10 janvier) | `carte` et `alertes` : **P4** ; arène, pool, rapport : **P5** ; README, relecture croisée, préparation de l'oral | `v1.0`, dimanche 10 janvier, 23 h 59 |

Pendant les fêtes, avancez à votre rythme, mais n'arrivez pas en janvier sans P2 : la fin est
chargée.

## 12. Méthode et indices

- **Petit à petit.** Une issue, une branche, `make test-pN`, une merge request. Pour un test KO,
  rejouez le tirage avec la graine affichée, et fabriquez le même genre de fichier avec
  `gen_sdr`, dont la vérité vous dit ce qu'il fallait trouver.
- **Boutisme.** Le conteneur est little-endian, les paquets big-endian : écrivez deux petites
  fonctions de lecture, testées une fois pour toutes. Un entier se reconstruit par décalages et
  `|` ; attention au type d'un `uint8_t` décalé.
- **Débordements.** Avant `2 * nb_ech` ou `4 + L + 2`, demandez-vous si le calcul peut déborder,
  et comment le vérifier avant d'effectuer le calcul.
- **Démodulation.** Prenez un paquet sain d'une scène `drones` et affichez r échantillon par
  échantillon : il doit garder le même signe pendant tout un bit. Affichez ensuite les bits :
  le préambule 10101010 doit sauter aux yeux.
- **CRC.** Testez-le d'abord sur `123456789` : 0x29B1. Tant que ce n'est pas bon, inutile
  d'aller plus loin.
- **Table de hachage.** Une capacité puissance de 2, un indice = hachage & (capacité − 1). En
  adressage ouvert, une suppression laisse une « pierre tombale » ; en chaînage, une liste par
  case. Les deux sont acceptés : justifiez votre choix à l'oral.
- **Image.** Vérifiez l'en-tête avec `xxd carte.ppm | head -1`. Dessinez d'abord la tour seule.
- **Pool.** Un bloc libre contient l'adresse du bloc libre suivant : la liste ne coûte aucune
  mémoire en plus. Dessinez-la sur papier avant de la coder.
- **Mémoire.** `valgrind ./antidrone_rapide ...` (valgrind ne marche pas avec ASan), `gdb`,
  `/proc/self/status` (VmPeak, VmHWM) pour le rapport.

## 13. Bonus

Au choix, 1 point chacun, 2 au plus. Listez-les dans le README de votre dépôt.

- **Les leurres.** Un attaquant peut fabriquer de faux paquets. `leurres fichier` signale,
  dans chaque piste : un saut impossible (deux paquets successifs à plus de 100 m/s, soit
  360 km/h) ou un même n° de paquet reçu deux fois avec deux positions (x ; y) du drone
  différentes (un rejeu maquillé). Format : section 5.3. Scène : `./gen_sdr leurres`. Test :
  `make test-bonus`, avec la mise à jour du 13 décembre.
- **Votre my_malloc.** `antidrone` tourne avec l'allocateur de votre projet précédent :
  `make test-bonus-malloc SO=../my_malloc/libmy_malloc.so` relance les paliers 1 à 4 sur
  `antidrone_rapide` avec `LD_PRELOAD`, et tout doit passer.

**Le classement.** `make classement` (mise à jour du 13 décembre) mesure le pic mémoire
d'`antidrone_rapide` sur une grande foule, si tous les tests réussissent. Les pics de tous les
binômes sont affichés en classe à l'oral. Ce classement ne rapporte aucun point.

## 14. Rendu

Au **tag `v1.0`** sur `main`, à la date de rendu, votre dépôt `antidrone` contient :

- le `Makefile`, `tests/` (mis à jour le 13 décembre), `src/arene.h`, `src/pool.h` et
  `banc/Dockerfile` d'origine, et vos sources dans `src/` ;
- votre `README.md` et `RAPPORT_MEMOIRE.md`, à la racine ;
- l'historique complet : issues, merge requests et relectures restent sur GitLab.

Pas de binaire, pas d'enregistrement `.sdr` ou `.cu8`, pas d'image `.ppm` dans le dépôt. Avant de
rendre : `make clean && make test` sur un clone tout frais de votre dépôt.
