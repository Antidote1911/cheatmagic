# TODO — vue assembleur

Améliorations du désassembleur (visualiseur mémoire), de la plus rentable à la plus ambitieuse.

## 1. Lisibilité
- [x] **Noms de fonctions** : lire les symboles ELF (`.symtab`, `.dynsym`) et PE (exports), décoder les noms
      Rust (v0 `_R…` et ancien format) et C++ ; afficher `Game::update+39B7` au lieu de `module+offset`,
      avec un trait de séparation au début de chaque fonction.
- [x] **Cibles des `call` résolues** : `call 0x…` → `Game::save_record`, `call [rip+…]` → `free`
      (GOT/PLT sous Linux, table d'imports sous Windows).
- [x] **Opérandes `[rip ± X]` calculés** : adresse réelle et valeur en commentaire
      (`; = 0.0166 (float)`, chaîne de caractères…).

## 2. Navigation
- [x] **Flèches de saut** dans la marge ; destination surlignée quand un saut est sélectionné.
- [x] **Références croisées** : « Qui fait référence à cette adresse ? » (sauts, appels, accès `rip`).
- [x] **Clic sur un registre** : surligne toutes ses occurrences (rax/eax/ax/al ensemble).
- [x] **Recherche** d'instruction par texte dans le module (`+ 0x190`, `cmovb`…).
- [x] **Commentaires et marque-pages** utilisateur, enregistrés dans le fichier `.cmt`.

## 3. Analyse dynamique
- [x] **« Quelles adresses cette instruction accède-t-elle ? »** : point d'arrêt d'exécution, calcul de
      l'adresse visée à chaque passage, liste des adresses distinctes (ajout à la table possible).
- [x] **Registres au dernier passage** : l'adresse et la valeur visées affichées à côté de l'instruction.

## 4. Injection de code
- [x] **Allocation dans le processus** : `mmap` à distance (ptrace) sous Linux, `VirtualAllocEx` sous
      Windows, près du module (sauts `rel32`).
- [x] **Assembleur avec étiquettes et symboles** : `jmp return`, `[monSymbole]`, expressions
      `"module"+offset`, deux passes.
- [x] **Scripts** : `alloc(nom, taille[, près_de])`, `dealloc`, `label(nom)`, instructions assembleur dans
      le script.
- [x] **Modèle « Injection de code »** depuis le désassembleur : détour `jmp` vers la zone allouée, code
      d'origine recopié (sauts et `rip` relogés), retour.

## Docs
- [x] Notice (`gen_manual.py` → `docs/index.html`) et README.

---

# TODO — débogueur

Débogueur intégré, écrit pour CheatMagic (licence MIT conservée). edb-debugger sert de **référence
uniquement** : lecture de ses solutions, aucun code repris.

## C. Débogueur externe
- [x] **Processus › Déboguer avec un débogueur externe** : lance `edb --attach <pid>` (Linux) ou
      `x64dbg -p <pid>` / `x32dbg` (Windows) ; commande réglable (`%p` = PID).

## A. Débogueur intégré
### Cœur (`DebugSession`)
- [x] Session unique par processus, seule propriétaire de l'attachement (ptrace / API de débogage
      Windows), avec un fil dédié et une file de commandes.
- [x] Modèle « tout arrêté » : à chaque arrêt, tous les threads sont stoppés ; reprise propre (signaux
      en attente renvoyés, `int3` franchis pas à pas, RF pour les points d'arrêt matériels).
- [x] Points d'arrêt logiciels (`int3`, sans limite) **masqués** dans les lectures (vue hexa,
      désassembleur, signatures AOB) et préservés par les écritures (patchs, scripts).
- [x] Points d'arrêt matériels (4 registres DR0–DR3) : exécution, écriture, accès.
- [x] Pause, Continuer, Pas à pas détaillé, Pas à pas principal, Pas à pas sortant, Exécuter jusqu'au
      curseur.
- [x] Registres modifiables (+ registres xmm en lecture), threads.
- [x] « Qu'est-ce qui écrit », « Adresses accédées » et la réservation de mémoire (injection) passent
      par la session quand elle est attachée (plus de conflit ptrace).

### Interface
- [x] Barre d'outils Débogueur dans le visualiseur mémoire (F5, F9, F7, F8, Maj+F8, F4…).
- [x] Désassembleur : pastilles des points d'arrêt, ligne de l'instruction courante, suivi de rip.
- [x] Panneaux : registres (modifications en rouge, indicateurs), pile, points d'arrêt, threads.
- [x] Vue hexa : point d'arrêt à l'écriture / à l'accès.

### Avancé
- [x] Points d'arrêt **conditionnels** (`rax == 5 && [rdi+10] > 64`).
- [x] **Trace** : N instructions enregistrées avec leurs registres, parcourables.
- [x] « Placer rip ici ».

### Docs et tests
- [x] Tests de bout en bout sur testgame ; notice, README.

## Débogueur : attacher comme Cheat Engine
- [x] Attacher / détacher depuis la fenêtre principale (menu Processus, Ctrl+D, bouton de la barre d'outils)
- [x] Case « Attacher le débogueur » dans la fenêtre d'ouverture d'un processus
- [x] Lancer sous le débogueur : arrêt au point d'entrée (Linux : après execve, AT_ENTRY ; Windows : CreateProcess DEBUG_ONLY_THIS_PROCESS, lpStartAddress)
- [x] Icônes vectorielles des barres d'outils et des menus

## Comparaison avec Cheat Engine 7.7 (inventaire de ses fenêtres et de son API Lua)
Fait :
- [x] Option « Pas » du scanner (Not)
- [x] Dissection de structures (types devinés, pointeurs dépliables, chemin de pointeurs vers la table)
- [x] Régions mémoire
- [x] Point d'arrêt « modifier les registres à cet endroit » (Change register at this location)
- [x] Speedhack (Linux 64 bits : dlopen distant + détournement de clock_gettime / gettimeofday)

Pas fait (gros chantiers ou propres à Windows) :
- [ ] Speedhack sous Windows et pour les jeux Wine/Proton (injection de DLL, QueryPerformanceCounter / GetTickCount)
- [ ] Moteur Lua et formulaires personnalisés
- [ ] Comparer au premier scan / scans enregistrés, onglets de scan multiples
- [ ] Comparaison de structures (groupes d'adresses, « Find commonalities »)
- [ ] Dissect code (cartographie complète d'un module : appels, sauts, chaînes)
- [ ] Injection de bibliothèque (.so / DLL) choisie par l'utilisateur, création de thread
- [ ] Points d'arrêt sur page entière (protection de page)
- [ ] Gel / reprise d'un thread isolé
- [ ] Mono / .NET, DBVM, Ultimap, outils noyau (hors périmètre)

