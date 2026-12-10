# Le binaire d'événements de TreeLevel (`.tlev`), version 1

La structure d'un fichier HepMC — particules, vertex, attributs —, les nombres en double précision tels que le
générateur les tient, rangés en colonnes par paquets d'événements, chaque paquet comprimé en deflate brut.

Mesures (Pythia 8.310, pp → Z → μμ à 13 TeV, interactions multiples, hadrons, vertex placés, 10/12/2026) :

| | texte HepMC | `.tlev` |
|---|---|---|
| taille, texte du pilote (11 chiffres) | 81,2 Mo | 20,2 Mo (÷ 4,0) |
| taille, texte à 17 chiffres | 60,0 Mo | 12,3 Mo (÷ 4,9) |
| sans zlib (paquets non comprimés) | 81,2 Mo | 39,5 Mo |
| lecture dans TreeLevel (Mac, 4 fils) | 0,72 s | 0,12 s |

Rien n'est perdu : ce sont les mêmes doubles. Les événements relus sont ceux que donne le texte, à l'arrondi du
texte près.

## Qui l'écrit, qui le lit

- **Écrit** par le pilote de Pythia (`Backends/pythia/TreeLevelEvents.h`, `--out …​.tlev`) et par le moteur, qui
  convertit à la fin du tirage le texte de Herwig, Sherpa, WHIZARD, CalcHEP et du passage sans gerbe.
- **Lu** par TreeLevel sur Mac et iPad (`FeynCore/Events/TreeLevelEvents.swift`). TreeLevel pour Windows doit
  avoir son lecteur avant de le demander.
- **Demandé** par l'hôte : le moteur n'écrit du binaire que si le nom de sortie du travail (`job.json`, clé
  `output`) finit par `.tlev`. Il l'annonce dans ses capacités : `"eventFormats" : ["hepmc", "tlev"]`. Un hôte
  qui ne voit pas la clé demande `events.hepmc`, comme avant.
- **Reconnu au contenu**, jamais au nom : un moteur ancien à qui l'on demande `events.tlev` y écrit du texte, et
  le lecteur doit alors lire du texte. Les quatre premiers octets disent `TLEV` ou non.

Le texte HepMC reste le format d'échange (import, export). Celui-ci ne sert qu'entre TreeLevel et ses outils.

## Disposition

Tout est petit-boutiste. `u8`, `u16`, `u32` : entiers sans signe ; `i32` : entier signé ; `f64` : double IEEE 754.

### En-tête du fichier (8 octets)

| octets | contenu |
|---|---|
| 4 | `TLEV` (0x54 0x4C 0x45 0x56) |
| u16 | version : 1. Un lecteur refuse une version plus grande que la sienne. |
| u16 | 0 (réservé) |

### Enregistrements

Ils se suivent jusqu'à la fin du fichier. Chacun : une tête de 20 octets, puis `écrits` octets.

| octets | contenu |
|---|---|
| u8 | sorte : `B`, `R`, `S` ou `E` (ASCII) |
| u8 | compression : 0 aucune, 1 deflate brut |
| u16 | 0 |
| u32 | octets bruts (après décompression) |
| u32 | octets écrits (ceux qui suivent) |
| u32 | événements (sorte `B`), 0 sinon |
| u32 | particules (sorte `B`), 0 sinon |

Sortes :

- `B` : un paquet d'événements (ci-dessous). Écrit comprimé ; un écrivain sans zlib l'écrit non comprimé.
- `R` : informations du tirage, texte UTF-8, une ligne par information (les lignes `N`, `T`, `C` de HepMC2).
- `S` : la section efficace finale, `f64` valeur puis `f64` erreur, en pb. Elle prime sur celle des événements.
- `E` : la fin. Sans elle, le fichier est coupé (tirage interrompu, copie inachevée) : on rend les paquets entiers
  qui précèdent et l'on dit la lecture incomplète.

Une sorte inconnue s'ignore (elle vient d'une version plus récente). Les têtes suffisent à compter événements et
particules sans rien décomprimer : c'est ainsi que l'on prévoit la mémoire (≈ 200 octets par particule).

**Deflate brut** : RFC 1951, sans en-tête zlib ni somme de contrôle. `COMPRESSION_ZLIB` d'Apple ;
`deflateInit2(…, -15, …)` / `inflateInit2(…, -15)` de zlib ; `System.IO.Compression.DeflateStream` de .NET.

Un paquet tient 1 000 événements ou 200 000 particules au plus (13 Mo bruts) ; un lecteur ne doit pas compter
dessus.

### Un paquet (`B`), décomprimé

Notations : E événements, P particules, V vertex, I entrées de vertex, O naissances propres, en tout dans le
paquet. Les colonnes se suivent dans cet ordre, sans bourrage.

```
u32 E   u32 P   u32 V   u32 I   u32 O   u32 N (octets des noms)
u32[E]  particules de chaque événement
u32[E]  vertex de chaque événement
u32[E]  naissances propres de chaque événement
f64[E]  poids
i32[E]  numéro du processus (signal_process_id), 0 = absent
u8[E]   drapeaux : 1 = MeV (sinon GeV), 2 = cm (sinon mm), 4 = nom de processus présent, 8 = section efficace présente
f64[E]  section efficace de l'événement (pb), 0 si absente
f64[E]  son erreur
N octets  les noms des événements qui en ont (drapeau 4), dans l'ordre : u16 longueur puis UTF-8
i32[P]  parent        (voir plus bas)
i32[P]  PDG
i32[P]  statut HepMC
f64[P]  px    f64[P]  py    f64[P]  pz    f64[P]  E    f64[P]  masse
i32[P]  flow1         (0 = absent)
i32[P]  flow2         (0 = absent)
i32[P]  pythia_status (0 = absent)
u32[V]  nombre d'entrées de chaque vertex
u8[V]   1 si le vertex est placé
f64[V]  x    f64[V]  y    f64[V]  z    f64[V]  t      (0 si non placé)
i32[I]  les entrées des vertex, à la suite : numéros de particules
u32[O]  la particule de chaque naissance propre
f64[O]  x    f64[O]  y    f64[O]  z    f64[O]  t
```

Les colonnes `[P]`, `[V]`, `[I]`, `[O]` mettent bout à bout celles des événements du paquet : l'événement k occupe
les lignes qui suivent celles des événements 0…k−1.

### Numéros, dans chaque événement

- Les particules sont numérotées 1…n dans leur ordre ; les vertex −1, −2, … dans le leur.
- `parent` est le sommet de production HepMC : un vertex (< 0), ou une particule (> 0, le raccourci HepMC d'une
  mère unique), ou rien (0, une particule incidente).
- Les entrées d'un vertex sont des numéros de particules (> 0).
- Une naissance propre est l'attribut HepMC `production` : là où la particule naît quand ce n'est pas la position
  de son vertex (les hadrons d'une corde). Elle prime sur la position du vertex.
- Positions et longueurs dans l'unité des drapeaux (mm ou cm), le temps en c·t dans la même unité.

C'est exactement ce que dirait l'Asciiv3 de HepMC3 : `P id parent pdg px py pz E m statut`,
`V id 0 [entrées] @ x y z t`, `A id flow1|flow2|pythia_status|production …`, `W poids`, `U GEV MM`,
`A 0 signal_process_id|signal_process_name|GenCrossSection …`. Un lecteur qui sait déjà assembler ce texte
(mères, collision, positions) n'a qu'à remplir les mêmes structures.

## Robustesse

Un lecteur ne plante jamais sur un fichier abîmé : il borne chaque compte par ce qui reste à lire, vérifie que les
comptes par événement s'additionnent aux totaux du paquet, et que la décompression rend exactement `octets bruts`.
Un paquet incohérent est une erreur ; un fichier coupé rend ce qui précède la coupure.

Les essais de FeynCore (`TreeLevelEventsTests`) le vérifient sur des fichiers coupés et abîmés au hasard.

## Vérifier un lecteur

`feyn tlev entrée.hepmc sortie.tlev` (TreeLevel-Apple) convertit et compare ; `feyn same-events A B` compare deux
fichiers quelconques, texte ou binaire. Un lecteur nouveau doit rendre, sur un même tirage, les événements du texte
à 1e-9 relatif près.
