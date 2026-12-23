# CheatMagic

🇬🇧 [English version](README.md)

**Éditeur de mémoire et générateur de trainers pour Linux et Windows**, en C++20 / Qt 6, inspiré de
[Cheat Engine](https://www.cheatengine.org/). Tout le code est original.

CheatMagic sert à trouver et modifier des valeurs (vie, munitions, or…) dans la mémoire d'un jeu,
à remonter jusqu'au code qui les modifie, puis à **générer un petit trainer autonome** (un seul
exécutable, sans dépendance) qui applique ces cheats par raccourcis clavier.

📖 **[Notice d'utilisation complète](https://antidote1911.github.io/cheatmagic/)** (français / English,
thème clair ou sombre) : types de scan et de valeur, flottants, options mémoire, pointeurs, vue
hexadécimale, scripts, trainers, tutoriel pas à pas.

![Fenêtre principale](docs/main-window.png)

> ⚠️ À utiliser sur vos jeux **solo** uniquement. Tricher en ligne nuit aux autres joueurs et peut
> entraîner un bannissement : les anti-triches détectent ce type d'outil.

## Fonctionnalités

| Fonction | Détails |
|---|---|
| **Scanner de valeurs** | Octet, 2/4/8 octets, float, double, texte (UTF-8 / UTF-16, avec ou sans casse), tableau d'octets avec jokers (`48 8B ?? 05`, demi-octets `4?`). |
| **Types de scan** | Valeur exacte, plus grande / plus petite que, entre, valeur initiale inconnue, a augmenté / diminué (de…), a changé / n'a pas changé. Arrondi des flottants : arrondi, tronqué, exact. Entiers **signés ou non signés** (affichage et comparaisons). |
| **Options mémoire** | Plage d'adresses, inscriptible / exécutable (oui / non / indifférent), scan rapide avec alignement, pause du jeu pendant le scan, **restriction à un module**. |
| **Option « Pas »** | Inverse la recherche : toute valeur sauf 100, hors de l'intervalle, a changé ↔ n'a pas changé. |
| **Speedhack** | Accélère ou ralentit le jeu (×0,05 à ×50) : bibliothèque `libcmspeed.so` chargée dans le jeu en cours de partie (dlopen distant), qui détourne `clock_gettime` / `gettimeofday`. Temps continu, sans retour en arrière. Jeux Linux 64 bits natifs. |
| **Dissection de structures** | Mémoire lue comme une suite de champs typés devinés (pointeurs dépliables, entiers, flottants, textes), mise à jour en direct ; ajout d'un champ à la table avec son chemin de pointeurs. Liste des **régions mémoire** (protections, fichiers). |
| **Annuler le scan** | Retour au résultat précédent. |
| **Table de triche** | Gel des valeurs (normal, autoriser les hausses, autoriser les baisses), modification de valeur, affichage hexa, signé / non signé, expressions d'adresse, scripts. **Groupes** imbriqués et repliables, dont la case active tout le contenu. Raccourcis : Espace pour (dés)activer, Suppr pour supprimer. |
| **Expressions d'adresse** | Compatibles CE : `game.exe+1F00`, `"libfoo.so.6"+10`, `[[game.exe+10]+28]+8`, symboles, `#100` (décimal). |
| **Scan de pointeurs** | Chemins statiques `module+décalage -> … -> cible`, multithread, élagage des impasses, filtrage après redémarrage du jeu, export / import. |
| **« Qu'est-ce qui écrit / accède à cette adresse ? »** | Points d'arrêt **matériels** (DR0–DR7) : ptrace sous Linux, API de débogage sous Windows (y compris jeux 32 bits WOW64). Liste des instructions, nombre de passages, registres. |
| **Visualiseur mémoire** | Éditeur hexa (édition directe, octets modifiés en rouge) + désassembleur x86/x64 (Capstone) : noms de fonctions (symboles ELF/PE, noms Rust et C++ décodés), cibles des `call` et imports résolus, valeurs des opérandes `[rip ± X]`, flèches de saut, surlignage des registres, références croisées, recherche d'instruction, commentaires et marque-pages enregistrés dans la table. Modifier une instruction (mini-assembleur intégré ou octets), NOP, restauration. « Quelles adresses cette instruction accède-t-elle ? ». |
| **Débogueur intégré** | Points d'arrêt logiciels (`int3`, invisibles pour les lectures et préservés par les patchs) et matériels (exécution, écriture, accès), **conditionnels** (`rax == 5 && [rdi+10] > #100`) ; pause, continuer, pas à pas détaillé / principal / sortant, exécuter jusqu'au curseur, placer rip ; registres modifiables (+ xmm), pile avec adresses de retour, threads ; **trace** de N instructions avec leurs registres ; **modifier les registres à cet endroit** (le point d'arrêt change des registres et laisse le jeu continuer). **Lancer sous le débogueur** (arrêt au point d'entrée) ou attacher depuis la fenêtre principale. Linux (ptrace) et Windows (API de débogage). Lancement d'un débogueur externe (edb, x64dbg) sur le jeu ouvert. |
| **Signatures AOB** | Génère une signature unique pour une instruction (adresses relatives remplacées par `??`) et **crée automatiquement un script** (NOP ou instruction modifiée) robuste aux mises à jour. |
| **Scripts de patch** | Syntaxe proche de l'Auto Assembler : `[ENABLE]`/`[DISABLE]`, `aobscan`, `aobscanmodule`, `aobscanregion`, `define`, `registersymbol`, `db/dw/dd/dq`, `dd (float)1.5`, `nop N`, `readmem`, **injection de code** (`alloc`, `dealloc`, `label`, instructions assemblées, modèle généré depuis le désassembleur). Un `[DISABLE]` vide **restaure automatiquement** les octets d'origine. Écritures transactionnelles (tout ou rien). |
| **Tables** | Format JSON `.cmt` + **import des tables Cheat Engine `.ct`** (adresses, pointeurs, types, signe, arborescence des groupes). |
| **Processus** | Liste filtrable, pause / reprise, **lancement d'un exécutable** depuis CheatMagic (et des `.exe` via Wine), détection des jeux Wine/Proton (nom du `.exe` et architecture PE 32/64 bits). |
| **Trainer autonome** | Voir ci-dessous. |

### Améliorations par rapport à Cheat Engine

- Natif **Linux** (y compris les jeux Windows sous Wine / Proton) et Windows, interface en français.
- Scans multithread sur tous les cœurs, scan limité à un module.
- Scan « valeur initiale inconnue » des gros jeux : au-delà de 512 Mio, l'instantané de la mémoire
  est placé dans des fichiers temporaires mappés (`~/.cache/cheatmagic`, ou `CHEATMAGIC_TMPDIR`)
  au lieu de la RAM ; ils disparaissent seuls, même en cas de plantage.
- Désactivation automatique sans section `[DISABLE]`, scripts transactionnels.
- Génération de signature AOB + script (NOP ou instruction modifiée) depuis le débogueur ou le désassembleur.
- Trainers **réellement autonomes** et minuscules (binaire statique, aucune DLL), générables pour
  Linux **et** Windows depuis Linux.

## Trainer autonome

Menu **Fichier › Générer un trainer autonome…** (Ctrl+T) : choisissez les entrées de la table, l'action
(geler / définir / ajouter une valeur, activer un script), un raccourci (F1–F12, chiffres, pavé
numérique, lettres, avec ou sans Ctrl / Alt / Maj) et la plateforme cible.

Le trainer est un *stub* précompilé (aucune dépendance) auquel CheatMagic ajoute la configuration.
Au lancement il attend le jeu, s'y attache, et applique les cheats par raccourcis **globaux** ou d'un
clic sur la ligne.

![Trainer](docs/trainer.png)

L'interface est une fenêtre dans l'esprit des *keygens* d'autrefois : sans bordure (on la déplace
par son en-tête), starfield, barres « copper », scroller sinusoïdal (titre + texte « À propos ») et
oscilloscope de la musique.

- **Musique** : choisissez un module tracker **`.xm`** (ou `.mod` / `.s3m`) dans le dialogue ; il est
  embarqué dans l'exécutable et joué en boucle par [libxm](third_party/libxm). Bouton `♪` pour
  couper le son, option `--mute` pour démarrer en silence. Aucun module n'est fourni : utilisez une
  musique dont vous avez les droits (voir par exemple [The Mod Archive](https://modarchive.org/)).
- **Logo** : une image (PNG transparent conseillé, 560×180 max, réduite sinon) remplace le titre
  en en-tête.
- **Icône** : une image carrée devient l'icône de la fenêtre et, pour Windows, celle du `.exe`
  (les icônes 16 / 32 / 48 / 64 px du stub sont remplacées en place).
- **Couleur d'accent** au choix.
- **Toujours sans dépendance** : le rendu est logiciel. Sous Windows le stub n'utilise que
  GDI + waveOut ; sous Linux il parle le protocole X11 directement sur le socket (XWayland
  compris) et envoie le son à `pacat`, `pw-cat` ou `aplay` s'ils sont présents. Le binaire Linux
  reste 100 % statique.
- **Linux** : `sudo ./mon_trainer` (accès mémoire + raccourcis globaux via `/dev/input`). Sans root,
  les raccourcis fonctionnent quand la fenêtre a le focus. Sans serveur d'affichage, ou avec
  `--console`, le trainer bascule sur l'ancienne interface texte.
- **Windows** : double-clic (en administrateur si le jeu l'exige).

Astuce : utilisez des **pointeurs statiques** ou des **scripts AOB** dans vos trainers, ils restent
valides après un redémarrage du jeu (contrairement aux adresses brutes).

![Visualiseur mémoire](docs/memory-viewer.png)

## Langue

L'interface existe en **français** et en **anglais** et suit la langue du système. Pour la forcer :
menu **Aide › Langue**, ou `cheatmagic --lang fr|en|auto`. Les trainers générés s'affichent eux
aussi dans la langue du système de la personne qui les lance.

Les textes sources sont en français ; l'anglais vient de la table `src/core/i18n_en.inc`
(`scripts/check_i18n.py` vérifie qu'aucune chaîne de l'interface n'est oubliée).

## Installation

- **Arch Linux / Packarch** : paquet `cheatmagic` du dépôt [myrepo](https://github.com/packarch/myrepo).
- **Windows et autres Linux** : archives de la page
  [Releases](https://github.com/Antidote1911/cheatmagic/releases), produites par GitHub Actions.

## Compilation

Prérequis : CMake ≥ 3.21, compilateur C++20 (GCC 11+, Clang 14+, MSVC 2022 — la musique des
trainers demande un compilateur C23 GNU/Clang : GCC 14+ ou MinGW-w64 récent), Qt 6 (Widgets,
Concurrent). Optionnel : [Capstone](https://www.capstone-engine.org/) (désassembleur), MinGW-w64
(pour produire aussi le stub Windows depuis Linux).

### Linux

```bash
# Arch : sudo pacman -S qt6-base capstone cmake mingw-w64-gcc
# Debian/Ubuntu : sudo apt install qt6-base-dev libcapstone-dev cmake g++ mingw-w64
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
sudo setcap cap_sys_ptrace=eip build/cheatmagic   # accès à la mémoire des autres processus
./build/cheatmagic
```

Les stubs de trainer sont produits dans `build/stubs/` (`trainer-stub-linux` et, si MinGW est
présent, `trainer-stub-windows.exe`).

**Permissions** : Linux (Yama `ptrace_scope=1`) n'autorise l'accès à la mémoire que des processus
enfants. Au choix : `setcap` ci-dessus, lancer avec `sudo`, `echo 0 | sudo tee
/proc/sys/kernel/yama/ptrace_scope`, ou lancer le jeu depuis **Processus › Lancer un exécutable**.

### Windows

Avec Qt 6 et (optionnel) Capstone via vcpkg :

```powershell
vcpkg install capstone
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DCMAKE_PREFIX_PATH=C:/Qt/6.x/msvc2022_64
cmake --build build --config Release
windeployqt build/Release/cheatmagic.exe
```

Lancez CheatMagic en administrateur pour les jeux protégés.

### Options CMake

| Option | Défaut | Rôle |
|---|---|---|
| `CHEATMAGIC_BUILD_GUI` | ON | Interface Qt (OFF = cœur + stub uniquement) |
| `CHEATMAGIC_BUILD_TESTS` | ON | Jeu d'exemple `testgame` et test `core_test` |
| `CHEATMAGIC_WINDOWS_STUB` | ON | Sous Linux, compile aussi le stub Windows avec MinGW |

## S'entraîner avec le jeu d'exemple

```bash
./build/testgame              # la vie baisse, l'or monte…
./build/cheatmagic --pid $(pgrep -n testgame) examples/testgame.cmt
```

1. Tapez la vie affichée, **Premier scan** ; attendez qu'elle change, retapez-la, **Scan suivant**.
2. Double-cliquez sur le résultat pour l'ajouter à la table, cochez « Actif » pour la geler.
3. Clic droit › **Qu'est-ce qui écrit à cette adresse ?** → **Créer un script…** → **NOP** → **Créer un script** : invincibilité.
4. Clic droit › **Scan de pointeurs** pour obtenir une adresse stable.
5. **Ctrl+T** pour générer le trainer.

Test automatisé du cœur (scan, pointeurs, débogueur, scripts, trainer) :

```bash
ctest --test-dir build --output-on-failure
```

## Architecture

```
src/core/      cœur sans Qt, partagé par l'interface et les trainers
  process_*    accès mémoire (process_vm_readv/writev + /proc/pid/mem ; Read/WriteProcessMemory)
  scanner      scanner multithread (blocs denses bitmap / clairsemés, annulation)
  snapbuf      instantanés en RAM ou en fichier temporaire mappé
  pointerscan  carte des pointeurs + recherche en profondeur
  watcher      points d'arrêt matériels (ptrace / API de débogage Windows)
  script       moteur de scripts de patch + aobScan
  expression   évaluateur d'adresses compatible CE
  disasm       désassembleur (Capstone) + signatures AOB
  trainer      format des trainers (stub + charge utile + magie "CMTRAIN1")
src/gui/       interface Qt 6
src/trainer/   stub de trainer autonome
  engine       logique (recherche du jeu, raccourcis, gels, scripts)
  gui          interface « keygen » à rendu logiciel
  window_*     fenêtre Win32/GDI et X11 brut (sans Xlib)
  music, audio_*  lecture des modules (libxm) et sortie son
  console      interface texte de repli (Linux)
third_party/   libxm (WTFPL)
examples/      jeu d'entraînement + table d'exemple
tests/         test de bout en bout du cœur
```

## Licence

CheatMagic est distribué sous licence [MIT](LICENSE). Composants tiers inclus dans le dépôt :
[libxm](third_party/libxm) (WTFPL v2) et les glyphes de `src/trainer/font8x16.hpp`, dérivés de
Terminus Font (SIL Open Font License 1.1).

## Feuille de route

- Assembleur x86 intégré (Keystone) pour les scripts d'injection de code (`alloc`, `jmp`, code cave).
- Speedhack, débogueur pas-à-pas complet, dissecteur de structures, scripting Lua.
- Raccourcis globaux dans l'interface principale.
- Trainer : image de fond plein cadre, icône 256 px, fenêtre Wayland native.
- Validation sur Windows réel (le code Windows est compilé et vérifié avec MinGW ; tests en cours).
