import html, sys
out=[]; toc=[]
def E(s): return s
def bi(fr,en,tag='span',cls=''):
    c=f' class="{cls}"' if cls else ''
    return f'<{tag}{c} lang="fr">{fr}</{tag}><{tag}{c} lang="en">{en}</{tag}>'
def p(fr,en): out.append(bi(fr,en,'p'))
def h2(id,fr,en):
    toc.append((id,fr,en,2)); out.append(f'</section><section id="{id}"><h2>{bi(fr,en)}</h2>')
def h3(id,fr,en):
    toc.append((id,fr,en,3)); out.append(f'<h3 id="{id}">{bi(fr,en)}</h3>')
def note(kind,fr,en): out.append(f'<div class="note {kind}">{bi(fr,en,"p")}</div>')
def cell(c): return c if isinstance(c,str) else bi(*c)
def table(heads,rows,cls=''):
    out.append(f'<div class="tw"><table class="{cls}"><thead><tr>'+''.join(f'<th>{cell(h)}</th>' for h in heads)+'</tr></thead><tbody>')
    for r in rows: out.append('<tr>'+''.join(f'<td>{cell(c)}</td>' for c in r)+'</tr>')
    out.append('</tbody></table></div>')
def ul(items,ordered=False):
    t='ol' if ordered else 'ul'
    out.append(f'<{t}>'+''.join(f'<li>{bi(fr,en)}</li>' for fr,en in items)+f'</{t}>')
def code(s,cap=None):
    if cap: out.append(f'<div class="cap">{bi(*cap)}</div>')
    out.append('<pre><code>'+html.escape(s.strip('\n'))+'</code></pre>')
def fig(src,fr,en): out.append(f'<figure><img src="{src}" alt="{html.escape(en)}"><figcaption>{bi(fr,en)}</figcaption></figure>')
def k(s): return f'<kbd>{s}</kbd>'
def c(s): return f'<code>{html.escape(s)}</code>'
import re, os
_inc = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'core', 'i18n_en.inc'), encoding='utf-8').read()
_tr = {m.group(1): m.group(2) for m in re.finditer(r'^\{"((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)"\},', _inc, re.M)}
_missing = []
def en_label(fr):
    if fr in ('Float', 'Double'): return fr  # identiques dans les deux langues
    if fr == 'Arrondi': return 'Rounded'
    """Libellé anglais tel qu'il apparaît dans le logiciel (table src/core/i18n_en.inc)."""
    if ' › ' in fr: return ' › '.join(en_label(x) for x in fr.split(' › '))
    for key, strip in ((fr, ''), ('&' + fr, ''), (fr + ' :', ':'), (fr + '…', '…')):
        if key in _tr:
            v = _tr[key].replace('&', '')
            return v[:-len(strip)].rstrip() if strip and v.endswith(strip) else v
    _missing.append(fr)
    return fr
def ui(fr, en=None):  # libellé d'interface, dans la langue de la page
    return f'<span class="ui">{bi(html.escape(fr), html.escape(en_label(fr)))}</span>'

# ------------------------------------------------------------------ contenu
h2('intro','Présentation','Overview')
p("<strong>CheatMagic</strong> est un éditeur de mémoire pour Linux et Windows. Il sert à retrouver une valeur d'un jeu (vie, munitions, or…) dans la mémoire du processus, à la modifier ou la geler, à remonter jusqu'au code qui la modifie, puis à emballer le tout dans un petit <em>trainer</em> autonome.",
  "<strong>CheatMagic</strong> is a memory editor for Linux and Windows. It finds a game value (health, ammo, gold…) in the process memory, lets you change or freeze it, traces the code that writes it, and finally packs everything into a small standalone <em>trainer</em>.")
note('warn',"À utiliser sur vos jeux <strong>solo</strong> uniquement. Tricher en ligne nuit aux autres joueurs et les anti-triches détectent ce type d'outil.",
     "Use it on <strong>single-player</strong> games only. Cheating online hurts other players, and anti-cheat systems detect this kind of tool.")
note('info',f"L'interface existe en français et en anglais. Elle suit la langue du système ; pour la changer : {ui('Aide › Langue')}, ou l'option <code>--lang fr|en|auto</code>. Le changement s'applique au prochain démarrage. Les trainers générés suivent eux aussi la langue du système de celui qui les lance. Les captures d'écran de cette notice montrent l'interface française.",
     f"The interface is available in French and English. It follows the system language; to change it: {ui('Aide › Langue')}, or the <code>--lang fr|en|auto</code> option. The change applies on the next start. Generated trainers also follow the system language of whoever runs them. Screenshots in this manual show the French interface.")
fig('main-window.png',"La fenêtre principale : résultats du scan à gauche, panneau de scan à droite, table de triche en bas.","The main window: scan results on the left, scan panel on the right, cheat table at the bottom.")
p("Le principe est toujours le même :","The workflow is always the same:")
ul([("<strong>Ouvrir</strong> le processus du jeu.","<strong>Open</strong> the game process."),
    ("<strong>Scanner</strong> la mémoire pour une valeur, puis affiner jusqu'à n'avoir que quelques adresses.","<strong>Scan</strong> memory for a value, then narrow down to a handful of addresses."),
    ("<strong>Ajouter</strong> la bonne adresse à la table, la modifier ou la geler.","<strong>Add</strong> the right address to the table, then edit or freeze it."),
    ("La rendre <strong>stable</strong> (pointeur ou script) pour qu'elle survive au redémarrage du jeu.","Make it <strong>stable</strong> (pointer or script) so it survives a game restart."),
    ("<strong>Générer un trainer</strong> si vous voulez un exécutable à part.","<strong>Generate a trainer</strong> if you want a separate executable.")],True)

h2('install','Installation et permissions','Installation and permissions')
h3('build-linux','Compiler sous Linux','Building on Linux')
code('''# Arch : sudo pacman -S qt6-base capstone cmake mingw-w64-gcc
# Debian/Ubuntu : sudo apt install qt6-base-dev libcapstone-dev cmake g++ mingw-w64
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/cheatmagic''')
p("Capstone est facultatif (sans lui, pas de désassembleur). MinGW-w64 est facultatif aussi : il sert à produire le stub de trainer Windows depuis Linux.",
  "Capstone is optional (without it there is no disassembler). MinGW-w64 is optional too: it builds the Windows trainer stub from Linux.")
h3('build-win','Compiler sous Windows','Building on Windows')
code('''vcpkg install capstone
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake -DCMAKE_PREFIX_PATH=C:/Qt/6.x/msvc2022_64
cmake --build build --config Release
windeployqt build/Release/cheatmagic.exe''')
h3('perms','Accès à la mémoire des autres processus','Access to other processes\' memory')
p("Sous Linux, le réglage par défaut (Yama <code>ptrace_scope=1</code>) n'autorise un programme à lire que la mémoire de ses propres enfants. Quatre façons de faire, au choix :",
  "On Linux, the default setting (Yama <code>ptrace_scope=1</code>) only lets a program read the memory of its own children. Pick one of four options:")
table([("Méthode","Method"),("Commande","Command"),("Remarque","Notes")],[
 [("Capacité sur le binaire","Capability on the binary"),c("sudo setcap cap_sys_ptrace=eip build/cheatmagic"),("Recommandé. À refaire après chaque recompilation.","Recommended. Redo after every rebuild.")],
 [("Lancer en root","Run as root"),c("sudo ./build/cheatmagic"),("Simple, mais toute l'interface tourne en root.","Simple, but the whole UI runs as root.")],
 [("Désactiver la restriction","Disable the restriction"),c("echo 0 | sudo tee /proc/sys/kernel/yama/ptrace_scope"),("Vaut pour tout le système, jusqu'au redémarrage.","System-wide, until reboot.")],
 [("Lancer le jeu depuis CheatMagic","Start the game from CheatMagic"),ui("Processus › Lancer un exécutable…","Process › Launch an executable"),("Le jeu devient un enfant de CheatMagic : aucun droit particulier.","The game becomes a child of CheatMagic: no special rights needed.")]])
p("Sous Windows, lancez CheatMagic en administrateur si le jeu tourne lui-même avec des droits élevés.",
  "On Windows, run CheatMagic as administrator if the game itself runs elevated.")
h3('cli','Ligne de commande','Command line')
code('''cheatmagic [--pid PID] [--lang fr|en|auto] [table.cmt | table.ct]

./build/cheatmagic --pid $(pgrep -n testgame) examples/testgame.cmt''')

h2('process','Ouvrir un processus','Opening a process')
ul([(f"{ui('Processus › Ouvrir un processus…')} ou {k('Ctrl')}+{k('P')} : liste filtrable par nom, PID ou chemin.", f"{ui('Processus › Ouvrir un processus…','Process › Open a process')} or {k('Ctrl')}+{k('P')}: a list you can filter by name, PID or path."),
    (f"{ui('Processus › Lancer un exécutable…')} : démarre le jeu depuis CheatMagic. Un <code>.exe</code> est lancé avec Wine sous Linux.", f"{ui('Processus › Lancer un exécutable…','Launch an executable')}: starts the game from CheatMagic. On Linux a <code>.exe</code> is started through Wine."),
    (f"{ui('Processus › Mettre en pause')} ou {k('Ctrl')}+{k('Shift')}+{k('P')} : fige le jeu (utile pour scanner une valeur qui bouge vite). Le même raccourci le relance.", f"{ui('Processus › Mettre en pause','Pause')} or {k('Ctrl')}+{k('Shift')}+{k('P')}: freezes the game (handy when a value changes fast). The same shortcut resumes it."),
    (f"{ui('Processus › Lancer sous le débogueur…')} : démarre le jeu déjà sous le débogueur intégré, arrêté sur son point d'entrée, avant la première instruction de son code. Pratique pour poser des points d'arrêt sur le chargement ou les valeurs de départ ; {k('F9')} le lance.", f"{ui('Processus › Lancer sous le débogueur…')}: starts the game already under the built-in debugger, stopped at its entry point, before the first instruction of its code. Handy to set breakpoints on loading or starting values; {k('F9')} runs it."),
    (f"{ui('Processus › Attacher le débogueur')} ({k('Ctrl')}+{k('D')}), le bouton {ui('Débogueur')} de la barre d'outils, le bouton {ui('Attacher le débogueur')} du visualiseur mémoire, ou la case {ui('Attacher le débogueur')} de la fenêtre d'ouverture : attache le débogueur intégré au jeu ouvert (il continue de tourner) et affiche ses panneaux.", f"{ui('Processus › Attacher le débogueur')} ({k('Ctrl')}+{k('D')}), the toolbar {ui('Débogueur')} button, the memory viewer's {ui('Attacher le débogueur')} button, or the {ui('Attacher le débogueur')} box of the open dialog: attaches the built-in debugger to the open game (it keeps running) and shows its panels."),
    (f"{ui('Processus › Détacher')} : lâche le jeu sans le fermer.", f"{ui('Processus › Détacher','Detach')}: lets go of the game without closing it.")])
p("Les jeux Windows lancés par Wine ou Proton sont reconnus : CheatMagic affiche le nom du <code>.exe</code> et son architecture (32 ou 64 bits). La barre du haut rappelle le processus attaché, son PID et s'il est en pause.",
  "Windows games running under Wine or Proton are recognised: CheatMagic shows the <code>.exe</code> name and its architecture (32 or 64-bit). The top bar shows the attached process, its PID and whether it is paused.")

h2('scan','Le scanner','The scanner')
p("Le scanner cherche dans la mémoire du jeu toutes les adresses qui contiennent ce que vous demandez. Un premier scan en trouve souvent des milliers ; on affine ensuite en faisant changer la valeur dans le jeu.",
  "The scanner searches the game's memory for every address holding what you ask for. A first scan often returns thousands of hits; you then narrow them down by making the value change in the game.")
ul([(f"Choisissez le {ui('Type de valeur')} et le {ui('Type de scan')}, tapez la valeur, cliquez {ui('Premier scan')}.", f"Pick the {ui('Type de valeur','Value type')} and the {ui('Type de scan','Scan type')}, enter the value, click {ui('Premier scan','First scan')}."),
    ("Retournez dans le jeu et faites changer la valeur (prenez un coup, dépensez de l'or…).","Go back to the game and make the value change (take a hit, spend gold…)."),
    (f"Tapez la nouvelle valeur et cliquez {ui('Scan suivant')}. Seules les adresses qui correspondent encore sont gardées.", f"Enter the new value and click {ui('Scan suivant','Next scan')}. Only addresses that still match are kept."),
    ("Répétez jusqu'à obtenir quelques résultats, puis double-cliquez sur une ligne pour l'ajouter à la table.","Repeat until a few results remain, then double-click a row to add it to the table.")],True)
table([("Bouton","Button"),("Rôle","What it does")],[
 [ui("Premier scan","First scan"),("Lance une nouvelle recherche dans toute la mémoire choisie. Devient « Nouveau scan » ensuite, pour repartir de zéro.","Starts a fresh search over the selected memory. Becomes “New scan” afterwards, to start over.")],
 [ui("Scan suivant","Next scan"),("Filtre les résultats actuels avec une nouvelle condition.","Filters the current results with a new condition.")],
 [ui("Annuler le scan","Undo scan"),("Revient aux résultats d'avant le dernier « Scan suivant » (un seul niveau).","Goes back to the results before the last “Next scan” (one level).")],
 [ui("Stop"),("Interrompt un scan en cours. Les résultats précédents sont conservés.","Interrupts a running scan. Previous results are kept.")]])
note('tip',"La liste n'affiche que les premiers résultats quand il y en a trop ; le compteur « Trouvés » donne le total réel. La colonne de valeur se met à jour en direct : une adresse dont la valeur suit ce que vous voyez dans le jeu est un bon candidat.",
     "The list only shows the first results when there are too many; the “Found” counter gives the real total. The value column refreshes live: an address whose value tracks what you see in the game is a good candidate.")

h2('valuetypes','Type de valeur','Value type')
p("Le type dit comment interpréter les octets en mémoire. Si vous ne savez pas, commencez par <strong>4 octets</strong> : c'est le cas le plus courant pour les entiers. Une valeur affichée avec des décimales, ou une barre de vie, est souvent un <strong>Float</strong>.",
  "The type tells how to interpret the bytes in memory. When in doubt, start with <strong>4 bytes</strong>: it is the most common size for integers. A value shown with decimals, or a health bar, is often a <strong>Float</strong>.")
table([("Type","Type"),("Taille","Size"),("Valeurs acceptées","Accepted values"),("Usage typique","Typical use"),("Exemple de saisie","Example input")],[
 [ui("Octet","Byte"),"1",("−128 à 255","−128 to 255"),("Drapeaux, petits compteurs, niveau de difficulté","Flags, small counters, difficulty level"),c("3")],
 [ui("2 octets","2 bytes"),"2",("−32 768 à 65 535","−32,768 to 65,535"),("Vieux jeux, objets en inventaire","Older games, inventory counts"),c("999")],
 [ui("4 octets","4 bytes"),"4",("−2 147 483 648 à 4 294 967 295","−2,147,483,648 to 4,294,967,295"),("Vie, munitions, or, score : le choix par défaut","Health, ammo, gold, score: the default choice"),c("1500")],
 [ui("8 octets","8 bytes"),"8",("entier 64 bits","64-bit integer"),("Grosses sommes d'argent, expérience, identifiants","Large amounts of money, experience, IDs"),c("12000000000")],
 [ui("Float"),"4",("décimal simple précision","single-precision decimal"),("Barres de vie, positions, vitesses, minuteries","Health bars, positions, speeds, timers"),c("87.5")],
 [ui("Double"),"8",("décimal double précision","double-precision decimal"),("Moteurs récents, jeux en JavaScript / C# / Lua","Recent engines, JavaScript / C# / Lua games"),c("1234.25")],
 [ui("Texte","Text"),("variable","variable"),("UTF-8 / ASCII","UTF-8 / ASCII"),("Nom du personnage, textes d'interface","Character name, UI strings"),c("Héros")],
 [ui("Texte Unicode","Unicode text"),("variable","variable"),("UTF-16","UTF-16"),("Textes des jeux Windows","Strings in Windows games"),c("Hero")],
 [ui("Tableau d'octets","Array of bytes"),("variable","variable"),("octets hexa, jokers","hex bytes, wildcards"),("Retrouver une instruction ou une structure (signature AOB)","Locating an instruction or a structure (AOB signature)"),c("48 8B ?? 05 4?")]])
note('info',f"Les entiers acceptent une valeur signée ou non signée. Une valeur hors limites est <strong>refusée</strong> : taper 300 en Octet affiche une erreur au lieu de chercher autre chose. Cochez {ui('Hexa')} pour saisir en hexadécimal (<code>FF</code> au lieu de <code>255</code>).",
     f"Integers accept a signed or an unsigned value. An out-of-range value is <strong>rejected</strong>: entering 300 as a Byte reports an error instead of searching for something else. Tick {ui('Hexa','Hex')} to type hexadecimal (<code>FF</code> instead of <code>255</code>).")
h3('sign','Entiers signés ou non signés','Signed or unsigned integers')
p(f"Les mêmes octets se lisent de deux façons : <code>FF FF FF FF</code> vaut -1 en signé et 4294967295 en non signé. La case {ui('Signé')} choisit la lecture. Elle est cochée par défaut, sauf pour {ui('Octet')} (0 à 255), et revient à ce réglage quand vous changez de type.",
  f"The same bytes read two ways: <code>FF FF FF FF</code> is -1 signed and 4294967295 unsigned. The {ui('Signé','Signed')} box picks the reading. It is ticked by default, except for {ui('Octet','Byte')} (0 to 255), and returns to that setting when you change type.")
table([("Ce que la case change","What the box changes"),("Détail","Detail")],[
 [("L'affichage","Display"),("Colonnes « Valeur » et « Précédente » des résultats ; les lignes ajoutées à la table gardent ce choix.","The “Value” and “Previous” result columns; rows added to the table keep that choice.")],
 [("Les comparaisons","Comparisons"),("Plus grande / plus petite que, entre, a augmenté, a diminué. En non signé, une valeur au-delà de 2147483647 (4 octets) reste grande au lieu de devenir négative.","Greater / less than, between, increased, decreased. Unsigned, a value above 2147483647 (4 bytes) stays large instead of turning negative.")],
 [("Les bornes acceptées","Accepted bounds"),("Pour ces comparaisons, la borne doit exister dans le type tel qu'il est lu : « plus grande que 3000000000 » en 4 octets demande de décocher la case.","For those comparisons the bound must exist in the type as read: “greater than 3000000000” on 4 bytes requires unticking the box.")],
 [("Rien pour la valeur exacte","Nothing for exact value"),("Une recherche exacte compare les octets : 255 et -1 trouvent le même octet, quel que soit le réglage.","An exact search compares bytes: 255 and -1 find the same byte, whatever the setting.")]])
p("Dans la table, le réglage se change par clic droit › « Signé ». La colonne Type le précise quand il diffère de l'habitude (« 4 octets, non signé »).",
  "In the table, change it with right-click › “Signed”. The Type column says so when it differs from the usual reading (“4 bytes, unsigned”).")
h3('text','Texte','Text')
p(f"La case {ui('Sensible à la casse')} décide si « hero » retrouve aussi « HERO ». Pour modifier un texte dans la table, la nouvelle valeur ne doit pas dépasser la longueur prévue à l'origine, sinon vous écrasez ce qui suit en mémoire.",
  f"The {ui('Sensible à la casse','Case sensitive')} box decides whether “hero” also finds “HERO”. When editing a string from the table, the new value must not be longer than the original, otherwise you overwrite whatever follows in memory.")
h3('aob','Tableau d\'octets (AOB)','Array of bytes (AOB)')
table([("Écriture","Syntax"),("Signification","Meaning")],[
 [c("48 8B 05"),("Trois octets exacts","Three exact bytes")],
 [c("48 8B ?? 05")+" · "+c("48 8B * 05"),("<code>??</code> ou <code>*</code> : n'importe quel octet","<code>??</code> or <code>*</code>: any byte")],
 [c("4? ?F"),("Joker sur un demi-octet : <code>40</code> à <code>4F</code>, puis tout octet finissant par F","Half-byte wildcard: <code>40</code> to <code>4F</code>, then any byte ending in F")],
 [c("488B??05"),("Forme compacte, sans espaces","Compact form, no spaces")]])

h2('scantypes','Type de scan','Scan type')
p("Certains types ne servent qu'au premier scan, d'autres comparent avec le scan précédent et ne sont donc proposés qu'ensuite.",
  "Some types are for the first scan only; others compare with the previous scan and are therefore offered only afterwards.")
table([("Type de scan","Scan type"),("Quand","When"),("Garde les adresses dont la valeur…","Keeps addresses whose value…"),("Exemple","Example")],[
 [ui("Valeur exacte","Exact value"),("1er et suivants","first & next"),("est égale à la valeur saisie","equals the entered value"),("Vie affichée 100 → tapez <code>100</code>","Health shows 100 → type <code>100</code>")],
 [ui("Plus grande que…","Greater than"),("1er et suivants","first & next"),("est strictement supérieure","is strictly greater"),("Or « plus de 5000 » → <code>5000</code>","Gold “over 5000” → <code>5000</code>")],
 [ui("Plus petite que…","Less than"),("1er et suivants","first & next"),("est strictement inférieure","is strictly smaller"),("Minuterie sous 60 → <code>60</code>","Timer under 60 → <code>60</code>")],
 [ui("Entre … et …","Between"),("1er et suivants","first & next"),("est dans l'intervalle, bornes comprises","lies in the range, bounds included"),("Barre de vie « à peu près à moitié » → <code>40</code> et <code>60</code>","Health bar “about half” → <code>40</code> and <code>60</code>")],
 [ui("Valeur initiale inconnue","Unknown initial value"),("1er seulement","first only"),("— tout est gardé, pour comparer ensuite","— everything is kept, to compare later"),("Barre de vie sans chiffre","Health bar with no number")],
 [ui("A augmenté","Increased"),("suivants","next"),("est plus grande qu'au scan précédent","is greater than at the previous scan"),("Vous venez de ramasser de l'or","You just picked up gold")],
 [ui("A augmenté de…","Increased by"),("suivants","next"),("a augmenté exactement de la valeur saisie","went up by exactly the entered amount"),("+50 d'expérience → <code>50</code>","+50 experience → <code>50</code>")],
 [ui("A diminué","Decreased"),("suivants","next"),("est plus petite qu'au scan précédent","is smaller than at the previous scan"),("Vous venez de prendre un coup","You just took a hit")],
 [ui("A diminué de…","Decreased by"),("suivants","next"),("a baissé exactement de la valeur saisie","went down by exactly the entered amount"),("Un tir consomme 3 balles → <code>3</code>","A shot uses 3 bullets → <code>3</code>")],
 [ui("A changé","Changed"),("suivants","next"),("est différente du scan précédent","differs from the previous scan"),("La valeur a bougé, sens inconnu","The value moved, direction unknown")],
 [ui("N'a pas changé","Unchanged"),("suivants","next"),("est identique au scan précédent","is the same as at the previous scan"),("Vous n'avez rien fait : élimine le bruit","You did nothing: removes noise")]])
p(f"La case {ui('Pas')} inverse la recherche : elle garde tout ce qui <em>ne</em> correspond <em>pas</em>. {ui('Valeur exacte')} 100 + {ui('Pas')} = toute valeur sauf 100 ; {ui('Entre … et …')} + {ui('Pas')} = hors de l'intervalle ; {ui('A changé')} + {ui('Pas')} = n'a pas changé.",
  f"The {ui('Pas')} box inverts the search: it keeps everything that does <em>not</em> match. {ui('Valeur exacte')} 100 + {ui('Pas')} = any value but 100; {ui('Entre … et …')} + {ui('Pas')} = outside the range; {ui('A changé')} + {ui('Pas')} = unchanged.")
h3('unknown','Chercher une valeur que l\'on ne voit pas','Finding a value you cannot see')
p("Quand le jeu ne montre aucun chiffre (barre de vie, endurance, position), on procède par élimination :",
  "When the game shows no number (health bar, stamina, position), proceed by elimination:")
ul([(f"{ui('Valeur initiale inconnue')} en {ui('Float')} (ou 4 octets), {ui('Premier scan')}.", f"{ui('Valeur initiale inconnue','Unknown initial value')} as {ui('Float')} (or 4 bytes), {ui('Premier scan','First scan')}."),
    (f"Perdez un peu de vie → {ui('A diminué')}.", f"Lose some health → {ui('A diminué','Decreased')}."),
    (f"Ne faites rien quelques secondes → {ui('N' + chr(39) + 'a pas changé')}. Faites-le plusieurs fois : c'est ce qui élimine le plus.", f"Do nothing for a few seconds → {ui('N' + chr(39) + 'a pas changé','Unchanged')}. Do it several times: this removes the most."),
    (f"Soignez-vous → {ui('A augmenté')}. Alternez jusqu'à n'avoir que quelques adresses.", f"Heal → {ui('A augmenté','Increased')}. Alternate until a few addresses remain.")],True)
note('info',"Un scan « valeur inconnue » garde une copie de toute la mémoire scannée. Au-delà de 512 Mio, CheatMagic la place dans des fichiers temporaires (<code>~/.cache/cheatmagic</code>, ou le dossier donné par <code>CHEATMAGIC_TMPDIR</code>) au lieu de la RAM ; la barre d'état l'indique. Ces fichiers disparaissent seuls. Pour aller plus vite, restreignez le scan à un module ou à une plage.",
     "An “unknown value” scan keeps a copy of all scanned memory. Above 512 MiB, CheatMagic stores it in temporary files (<code>~/.cache/cheatmagic</code>, or the folder given by <code>CHEATMAGIC_TMPDIR</code>) instead of RAM; the status bar says so. These files vanish on their own. To go faster, restrict the scan to a module or a range.")

h2('floats','Flottants : arrondi, tronqué, exact','Floats: rounded, truncated, exact')
p(f"Un nombre à virgule n'est presque jamais stocké tel qu'il est affiché : le jeu montre <code>87.5</code> alors que la mémoire contient <code>87.4962</code>. Le réglage {ui('Flottants')} dit comment comparer, en se basant sur le <strong>nombre de décimales que vous tapez</strong>.",
  f"A decimal number is almost never stored the way it is displayed: the game shows <code>87.5</code> while memory holds <code>87.4962</code>. The {ui('Flottants','Floats')} setting says how to compare, based on the <strong>number of decimals you type</strong>.")
table([("Mode","Mode"),("Règle","Rule"),("Vous tapez","You type"),("Trouvé","Matches"),("Pas trouvé","Does not match")],[
 [ui("Arrondi (par défaut)","Rounded, default"),("la valeur arrondie à ce nombre de décimales donne ce que vous avez tapé","the value rounded to that many decimals gives what you typed"),c("87.5"),"87.46 … 87.54","87.44 · 87.56"],
 [ui("Arrondi","Rounded"),"",c("87"),"86.5 … 87.5","86.4 · 87.6"],
 [ui("Tronqué","Truncated"),("on coupe les décimales en trop, sans arrondir","extra decimals are cut off, no rounding"),c("87.5"),"87.50 … 87.59","87.49 · 87.60"],
 [ui("Tronqué","Truncated"),"",c("87"),"87.0 … 87.99","86.99 · 88.0"],
 [ui("Exact"),("égalité stricte, bit pour bit","strict equality, bit for bit"),c("87.5"),"87.5","87.5000001"]])
ul([("<strong>Arrondi</strong> convient à presque tout : gardez-le par défaut.","<strong>Rounded</strong> suits almost everything: keep it as the default."),
    ("<strong>Tronqué</strong> quand le jeu affiche un entier en coupant les décimales (une vie de 87,9 affichée « 87 »).","<strong>Truncated</strong> when the game shows an integer by cutting decimals (87.9 health displayed as “87”)."),
    ("<strong>Exact</strong> pour les valeurs rondes que vous avez vous-même écrites (1.0, 0.5, 100.0).","<strong>Exact</strong> for round values you wrote yourself (1.0, 0.5, 100.0).")])
note('tip',"Le séparateur décimal peut être un point ou une virgule. Si une valeur affichée « 100 » reste introuvable en 4 octets, essayez Float puis Double : beaucoup de jeux stockent leurs entiers apparents en flottant.",
     "The decimal separator can be a dot or a comma. If a value shown as “100” cannot be found as 4 bytes, try Float then Double: many games store apparent integers as floating point.")

h2('memory','Options du scan mémoire','Memory scan options')
p(f"Le panneau {ui('Options du scan mémoire')} limite <em>où</em> chercher. Bien réglé, il rend les scans plus rapides et les résultats plus propres.",
  f"The {ui('Options du scan mémoire','Memory scan options')} panel limits <em>where</em> to search. Set well, it makes scans faster and results cleaner.")
table([("Option","Option"),("Effet","Effect"),("Conseil","Advice")],[
 [ui("Module"),("Ne scanne que la mémoire d'un module (l'exécutable ou une bibliothèque). « tous les modules et la mémoire » = pas de restriction.","Scans only one module's memory (the executable or a library). “all modules and memory” = no restriction."),("Très utile pour chercher du code (AOB) ou des variables globales. Les données de partie vivent en général dans le tas, hors modules.","Great for code (AOB) or global variables. Game-state data usually lives on the heap, outside modules.")],
 [ui("Plage","Range"),("Adresses de début et de fin, en hexadécimal.","Start and end addresses, in hexadecimal."),("Laissez par défaut sauf si vous connaissez la zone.","Leave the defaults unless you know the area.")],
 [ui("Inscriptible","Writable"),("Coché : seulement la mémoire modifiable. Décoché : seulement la mémoire en lecture seule. Grisé : indifférent.","Ticked: writable memory only. Unticked: read-only memory only. Greyed: either."),("Coché pour des valeurs de jeu (défaut). Grisé ou décoché pour chercher du code ou des constantes.","Ticked for game values (default). Greyed or unticked when looking for code or constants.")],
 [ui("Exécutable","Executable"),("Même principe, pour la mémoire qui contient du code.","Same idea, for memory containing code."),("Coché pour une recherche de signature AOB. Grisé par défaut.","Ticked for an AOB signature search. Greyed by default.")],
 [ui("Scan rapide, alignement","Fast scan, alignment"),("Ne teste que les adresses multiples de l'alignement. « auto » = la taille du type (4 pour 4 octets).","Tests only addresses that are multiples of the alignment. “auto” = the type size (4 for 4 bytes)."),("À garder : les compilateurs alignent les valeurs. Décochez (ou mettez 1) si une valeur reste introuvable, par exemple dans une structure compactée.","Keep it: compilers align values. Untick (or set 1) if a value cannot be found, e.g. in a packed structure.")],
 [ui("Mettre le jeu en pause pendant le scan","Pause the game while scanning"),("Fige le jeu le temps du scan, puis le relance. Si vous l'aviez mis en pause vous-même, il reste en pause.","Freezes the game for the duration of the scan, then resumes it. If you paused it yourself, it stays paused."),("Pour les valeurs qui changent sans arrêt (minuterie, position).","For values that never stop changing (timer, position).")]])

h2('speedhack','Speedhack','Speedhack')
p(f"Le cadre {ui('Speedhack')} accélère ou ralentit le jeu : cochez {ui('Activer')} et choisissez la vitesse (×0,5 pour ralentir un passage difficile, ×2 ou ×5 pour accélérer une attente). Les boutons ×0,5 à ×5 l'activent directement ; décocher rend la vitesse normale.",
  f"The {ui('Speedhack')} box speeds the game up or slows it down: tick {ui('Activer')} and pick the speed (×0.5 to slow down a hard part, ×2 or ×5 to fast-forward a wait). The ×0.5 to ×5 buttons enable it directly; unticking restores normal speed.")
p("Le jeu mesure le temps qui passe en lisant l'horloge du système. Au premier usage, CheatMagic charge dans le jeu sa petite bibliothèque <code>libcmspeed.so</code>, qui détourne <code>clock_gettime</code> et <code>gettimeofday</code> : le temps rendu au jeu s'écoule plus vite ou plus lentement, sans jamais reculer ni sauter quand la vitesse change.",
  "The game measures elapsed time by reading the system clock. On first use, CheatMagic loads its small <code>libcmspeed.so</code> library into the game, which hooks <code>clock_gettime</code> and <code>gettimeofday</code>: the time handed to the game flows faster or slower, never going back or jumping when the speed changes.")
note('info',"Jeux Linux 64 bits natifs uniquement pour l'instant (pas les jeux 32 bits ni ceux lancés par Wine/Proton, ni Windows). Les jeux qui calent leur vitesse sur la synchronisation verticale de l'écran plutôt que sur l'horloge n'en sont pas affectés. Le débogueur intégré doit être détaché le temps du premier chargement.",
     "Native 64-bit Linux games only for now (not 32-bit games, nor Wine/Proton, nor Windows). Games that pace themselves on the screen's vertical sync instead of the clock are not affected. The built-in debugger must be detached during the first load.")

h2('table','La table de triche','The cheat table')
p("La table du bas garde les adresses qui vous intéressent. Chaque ligne a une description, une adresse (ou une expression), un type et la valeur lue en direct.",
  "The bottom table keeps the addresses you care about. Each row has a description, an address (or an expression), a type and the value read live.")
table([("Action","Action"),("Comment","How")],[
 [("Ajouter depuis un scan","Add from a scan"),("Double-clic sur un résultat, ou clic droit › « Ajouter à la table ».","Double-click a result, or right-click › “Add to table”.")],
 [("Ajouter à la main","Add by hand"),(f"{ui('Ajouter une adresse…')} : description, adresse ou expression, type, longueur pour les textes.",f"{ui('Ajouter une adresse…','Add an address')}: description, address or expression, type, length for strings.")],
 [("Modifier la valeur","Change the value"),("Double-clic sur la valeur, ou clic droit › « Modifier la valeur… ». Fonctionne sur plusieurs lignes sélectionnées.","Double-click the value, or right-click › “Change value…”. Works on several selected rows.")],
 [("Geler","Freeze"),(f"Cochez {ui('Actif')} (ou {k('Espace')}) : CheatMagic réécrit la valeur en continu.",f"Tick {ui('Actif','Active')} (or {k('Space')}): CheatMagic keeps rewriting the value.")],
 [("Supprimer","Delete"),(k('Suppr'),k('Del'))],
 [("Réordonner","Reorder"),("Clic droit › Monter / Descendre. La ligne se déplace parmi ses voisines de même niveau, avec son contenu.","Right-click › Monter / Descendre (Move up / down). The row moves among its siblings, along with its content.")],
 [("Signé / non signé","Signed / unsigned"),("Clic droit › « Signé » (entiers). Voir <a href=\"#sign\">Entiers signés ou non signés</a>.","Right-click › “Signed” (integers). See <a href=\"#sign\">Signed or unsigned integers</a>.")],
 [("Afficher en hexadécimal","Show as hex"),("Clic droit › « Afficher en hexadécimal ».","Right-click › “Show as hexadecimal”.")],
 [("Changer le type ou l'adresse","Change type or address"),("Clic droit › Type, ou « Modifier l'adresse ».","Right-click › Type, or “Edit address”.")]])
h3('groups','Groupes','Groups')
p("Un groupe est une ligne d'en-tête qui range d'autres lignes sous elle, y compris d'autres groupes. Il sert à organiser une grande table et à tout activer d'un coup.",
  "A group is a header row that files other rows under it, other groups included. It keeps a large table tidy and lets you enable everything at once.")
table([("Action","Action"),("Comment","How")],[
 [("Créer un groupe","Create a group"),(f"Sélectionnez des lignes puis {ui('Nouveau groupe…')}, ou clic droit › « Grouper la sélection… ». Sans sélection, le groupe est créé vide en fin de table.",f"Select rows then {ui('Nouveau groupe…','New group…')}, or right-click › “Group selection…”. With no selection, the group is created empty at the end of the table.")],
 [("Déplacer des lignes","Move rows"),("Clic droit › « Déplacer vers » puis le groupe de destination, ou « (hors de tout groupe) ».","Right-click › “Move to”, then the destination group, or “(out of any group)”.")],
 [("Replier / déplier","Collapse / expand"),("Double-clic sur le groupe, ou clic droit › Replier / Déplier. Les lignes masquées restent gelées.","Double-click the group, or right-click › Collapse / Expand. Hidden rows stay frozen.")],
 [("Tout activer","Enable everything"),(f"La case {ui('Actif')} du groupe gèle toutes ses valeurs et active tous ses scripts. Elle est à moitié cochée si une partie seulement est active.",f"The group's {ui('Actif','Active')} box freezes all its values and enables all its scripts. It is half-ticked when only part of it is active.")],
 [("Renommer","Rename"),("Clic droit › Renommer, ou "+k('F2')+".","Right-click › Rename, or "+k('F2')+".")],
 [("Dissocier","Ungroup"),("Clic droit › « Dissocier le groupe » : l'en-tête disparaît, le contenu remonte d'un niveau.","Right-click › “Ungroup”: the header goes away, the content moves up one level.")],
 [("Supprimer","Delete"),("Supprimer un groupe supprime aussi son contenu (une confirmation est demandée).","Deleting a group deletes its content too (you are asked to confirm).")]])
p("Les groupes des tables Cheat Engine (<code>.ct</code>) sont repris tels quels à l'import. Un trainer ne contient pas de groupes : seules les valeurs et les scripts y sont proposés.",
  "Groups from Cheat Engine tables (<code>.ct</code>) are kept as they are on import. A trainer has no groups: only values and scripts are offered there.")
h3('freeze','Modes de gel','Freeze modes')
table([("Mode","Mode"),("Comportement","Behaviour"),("Exemple","Example")],[
 [ui("Gel normal","Normal freeze"),("La valeur est maintenue telle quelle.","The value is held as is."),("Vie bloquée à 100.","Health locked at 100.")],
 [ui("Autoriser les hausses","Allow increases"),("La valeur peut monter, jamais descendre.","The value may go up, never down."),("L'or ne se dépense plus mais continue de s'accumuler.","Gold is never spent but keeps piling up.")],
 [ui("Autoriser les baisses","Allow decreases"),("La valeur peut descendre, jamais monter.","The value may go down, never up."),("Un compteur d'alerte ou une minuterie qui ne peut que baisser.","An alert meter or a timer that can only go down.")]])
h3('files','Enregistrer et importer','Saving and importing')
p(f"{ui('Fichier › Enregistrer')} écrit une table <code>.cmt</code> (JSON lisible). {ui('Fichier › Ouvrir une table…')} lit aussi les tables Cheat Engine <code>.ct</code> : adresses, pointeurs, types et groupes sont repris ; les scripts Lua et l'assembleur d'injection ne le sont pas. Si le processus nommé dans la table tourne déjà, CheatMagic propose de s'y attacher.",
  f"{ui('Fichier › Enregistrer','File › Save')} writes a <code>.cmt</code> table (readable JSON). {ui('Fichier › Ouvrir une table…','File › Open a table')} also reads Cheat Engine <code>.ct</code> tables: addresses, pointers, types and groups are imported; Lua scripts and code-injection assembly are not. If the process named in the table is already running, CheatMagic offers to attach to it.")

h2('expr','Expressions d\'adresse','Address expressions')
p("Partout où une adresse est attendue (table, visualiseur, scripts, trainer), vous pouvez écrire une expression. Elle est recalculée à chaque lecture.",
  "Wherever an address is expected (table, viewer, scripts, trainer), you can write an expression. It is re-evaluated on every read.")
table([("Expression","Expression"),("Signification","Meaning")],[
 [c("7FF6A1B2C3D4"),("Adresse brute, en hexadécimal. Change à chaque lancement du jeu.","Raw address, in hexadecimal. Changes on every game start.")],
 [c("game.exe+1F00"),("Début du module <code>game.exe</code> plus 0x1F00. Stable d'un lancement à l'autre.","Start of module <code>game.exe</code> plus 0x1F00. Stable across runs.")],
 [c('"libfoo.so.6"+10'),("Guillemets pour un nom de module contenant des points ou des tirets.","Quotes for a module name containing dots or dashes.")],
 [c("[game.exe+10]"),("Les crochets lisent le pointeur stocké à cette adresse.","Brackets read the pointer stored at that address.")],
 [c("[[game.exe+10]+28]+8"),("Chaîne de pointeurs : lire, ajouter 0x28, lire, ajouter 8.","Pointer chain: read, add 0x28, read, add 8.")],
 [c("#100"),("Nombre décimal (100) : tout le reste est en hexadécimal.","Decimal number (100): everything else is hexadecimal.")],
 [c("monSymbole+4"),("Symbole enregistré par un script (<code>registersymbol</code>).","Symbol registered by a script (<code>registersymbol</code>).")]])

h2('pointers','Pointeurs','Pointers')
p("L'adresse trouvée par un scan n'est valable que pour cette partie : au prochain lancement, le jeu range ses données ailleurs. Un <strong>chemin de pointeurs</strong> part d'un endroit fixe (un module) et suit des pointeurs jusqu'à la valeur ; lui reste valable.",
  "The address found by a scan is only valid for this session: on the next start the game puts its data elsewhere. A <strong>pointer path</strong> starts from a fixed place (a module) and follows pointers down to the value; it stays valid.")
code('''game.exe+4060  ──►  0x55D0A1C2E000        (objet « Partie »)
                       +28  ──►  0x55D0A1C31F40   (objet « Joueur »)
                                    +10  =  vie

expression :  [[game.exe+4060]+28]+10''')
h3('ptrscan','Lancer un scan de pointeurs','Running a pointer scan')
ul([(f"Clic droit sur l'adresse dans la table › {ui('Scan de pointeurs pour cette adresse…')} (ou {ui('Outils › Scan de pointeurs…')}).", f"Right-click the address in the table › {ui('Scan de pointeurs pour cette adresse…','Pointer scan for this address')} (or {ui('Outils › Scan de pointeurs…','Tools › Pointer scan')})."),
    (f"Réglez les paramètres ci-dessous, puis {ui('Lancer le scan')}.", f"Set the parameters below, then {ui('Lancer le scan','Start scan')}."),
    ("Les chemins les plus courts sont listés en premier. Double-cliquez sur un chemin pour l'ajouter à la table.","Shortest paths are listed first. Double-click a path to add it to the table.")],True)
table([("Paramètre","Parameter"),("Défaut","Default"),("Rôle","Purpose")],[
 [ui("Adresse cible","Target address"),"—",("L'adresse actuelle de la valeur.","The value's current address.")],
 [ui("Niveau max","Max level"),"5",("Nombre maximal de pointeurs à enchaîner (1 à 10). Plus c'est grand, plus il y a de chemins et plus c'est long.","Maximum number of pointers to chain (1 to 10). Higher means more paths and a longer scan.")],
 [ui("Décalage max (hexa)","Max offset, hex"),"1000",("Distance maximale entre un pointeur et l'adresse visée. Augmentez (2000, 4000) pour les grosses structures.","Largest distance between a pointer and the address it leads to. Raise it (2000, 4000) for big structures.")],
 [ui("Résultats max","Max results"),"200000",("Arrête la recherche au-delà.","Stops the search beyond this.")],
 [ui("Modules de base","Base modules"),("tous","all"),("Limite les points de départ, par exemple à <code>game.exe</code>.","Restricts starting points, e.g. to <code>game.exe</code>.")]])
h3('ptrfilter','Trier les bons chemins','Sorting out the good paths')
p("Un scan renvoie souvent des milliers de chemins, dont beaucoup ne tiennent que par hasard. Pour ne garder que les vrais :",
  "A scan often returns thousands of paths, many of which only hold by chance. To keep the real ones:")
ul([(f"{ui('Enregistrer…')} la liste (fichier <code>.ptr</code>).", f"{ui('Enregistrer…','Save')} the list (<code>.ptr</code> file)."),
    ("Fermez et relancez le jeu, retrouvez la valeur par un scan normal.","Close and restart the game, find the value again with a normal scan."),
    (f"{ui('Charger…')} la liste, puis {ui('Filtrer : pointe vers…')} avec la nouvelle adresse : seuls les chemins qui y mènent encore sont gardés.", f"{ui('Charger…','Load')} the list, then {ui('Filtrer : pointe vers…','Filter: points to')} with the new address: only paths that still lead there are kept."),
    ("Recommencez une ou deux fois. Préférez ensuite un chemin court partant de l'exécutable du jeu.","Repeat once or twice. Then prefer a short path starting from the game executable.")],True)

h2('watch','Qu\'est-ce qui écrit à cette adresse ?','What writes to this address?')
p(f"Clic droit sur une ligne de la table › {ui('Qu' + chr(39) + 'est-ce qui écrit à cette adresse ?')} pose un point d'arrêt <strong>matériel</strong> sur l'adresse. {ui('Qu' + chr(39) + 'est-ce qui accède à cette adresse ?')} fait de même pour les lectures et les écritures.",
  f"Right-click a table row › {ui('Qu' + chr(39) + 'est-ce qui écrit à cette adresse ?','What writes to this address?')} sets a <strong>hardware</strong> breakpoint on the address. {ui('Qu' + chr(39) + 'est-ce qui accède à cette adresse ?','What accesses this address?')} does the same for reads and writes.")
ul([("Jouez pour provoquer l'écriture (prenez un coup). Chaque instruction qui touche l'adresse apparaît avec son nombre de passages.","Play to trigger the write (take a hit). Each instruction touching the address shows up with its hit count."),
    ("Sélectionnez une ligne pour voir les registres au dernier passage : utile pour repérer le registre qui pointe sur la structure du joueur.","Select a row to see the registers at the last hit: useful to spot the register pointing to the player structure."),
    (f"{ui('Voir dans le désassembleur')} ouvre le code autour de l'instruction.", f"{ui('Voir dans le désassembleur','Show in disassembler')} opens the code around the instruction."),
    (f"{ui('Créer un script…')} ouvre la modification de l'instruction : {ui('NOP')} la neutralise (la vie ne baisse plus), ou tapez un autre code ; {ui('Créer un script')} l'ajoute à la table.", f"{ui('Créer un script…')} opens the instruction editor: {ui('NOP')} disables it (health no longer drops), or type other code; {ui('Créer un script')} adds it to the table."),
    (f"{ui('Arrêter')} retire le point d'arrêt. Le jeu continue normalement.", f"{ui('Arrêter','Stop')} removes the breakpoint. The game carries on normally.")])
note('warn',"Neutraliser une instruction touche tout ce qui passe par elle. Si le même code gère la vie des ennemis, ils deviennent invincibles aussi : c'est le signe qu'il faut plutôt geler la valeur par pointeur.",
     "Disabling an instruction affects everything that goes through it. If the same code handles enemy health, they become invincible too: a sign you should freeze the value through a pointer instead.")
note('info',"Sous Linux, ces fonctions passent par ptrace : il faut les mêmes droits que pour lire la mémoire, et un seul débogueur peut être attaché à un processus à la fois.",
     "On Linux these features use ptrace: they need the same rights as reading memory, and only one debugger can be attached to a process at a time.")

h2('viewer','Visualiseur mémoire','Memory viewer')
p(f"{ui('Outils › Visualiseur mémoire')} ou {k('Ctrl')}+{k('M')}. La fenêtre réunit un éditeur hexadécimal et un désassembleur. Le champ {ui('Aller à')} accepte une adresse ou une expression.",
  f"{ui('Outils › Visualiseur mémoire','Tools › Memory viewer')} or {k('Ctrl')}+{k('M')}. The window combines a hex editor and a disassembler. The {ui('Aller à','Go to')} field takes an address or an expression.")
fig('memory-viewer.png',"Le visualiseur mémoire : désassembleur en haut, éditeur hexadécimal en bas.","The memory viewer: disassembler at the top, hex editor at the bottom.")
h3('hex','Vue hexadécimale','Hex view')
ul([("Chaque ligne montre 16 octets, en hexadécimal à gauche et en texte à droite. La barre d'état donne la région mémoire et ses droits.","Each row shows 16 bytes, hex on the left and text on the right. The status bar shows the memory region and its permissions."),
    ("Déplacez le curseur avec les flèches, Page préc. / Page suiv.","Move the cursor with the arrow keys, Page Up / Page Down."),
    ("Tapez des chiffres hexadécimaux pour <strong>écrire directement</strong> dans la mémoire du jeu. Les octets que vous avez modifiés s'affichent en rouge.","Type hex digits to <strong>write straight</strong> into the game's memory. Bytes you changed are shown in red."),
    ("Clic droit : ajouter l'adresse à la table, lancer « Qu'est-ce qui écrit / accède », copier l'adresse ou 16 octets.","Right-click: add the address to the table, start “What writes / accesses”, copy the address or 16 bytes."),
    ("Depuis la table : clic droit › « Parcourir cette zone mémoire » ouvre le visualiseur sur l'adresse. Les valeurs voisines d'une valeur connue (vie max, mana, munitions) sont souvent juste à côté.","From the table: right-click › “Browse this memory region” opens the viewer at the address. Values related to a known one (max health, mana, ammo) are often right next to it.")])
h3('disasm','Désassembleur','Disassembler')
p("Le désassembleur (x86 et x64, via Capstone) montre le code du jeu. Il l'annote pour le rendre lisible :","The disassembler (x86 and x64, through Capstone) shows the game's code. It annotates it to make it readable:")
ul([("<strong>Noms de fonctions</strong> : quand le jeu les contient (symboles ELF, exports PE), l'adresse s'affiche <code>Game::update+39B</code> au lieu de <code>jeu+13EE81</code>, avec un trait au début de chaque fonction. Les noms Rust et C++ sont décodés ; le nom complet est dans la barre d'état.",
     "<strong>Function names</strong>: when the game contains them (ELF symbols, PE exports), the address reads <code>Game::update+39B</code> instead of <code>game+13EE81</code>, with a line at the start of each function. Rust and C++ names are decoded; the full name is in the status bar."),
    ("<strong>Commentaires calculés</strong> : destination des <code>call</code> (<code>→ puts@plt</code>, fonctions importées comprises), adresse et valeur des opérandes <code>[rip ± X]</code> (nombre, flottant, chaîne de caractères).",
     "<strong>Computed comments</strong>: target of each <code>call</code> (<code>→ puts@plt</code>, imported functions included), address and value of <code>[rip ± X]</code> operands (number, float, string)."),
    ("<strong>Flèches de saut</strong> dans la marge de gauche. Quand un saut est sélectionné, sa flèche ressort et sa destination est surlignée.",
     "<strong>Jump arrows</strong> in the left margin. When a jump is selected, its arrow stands out and its target is highlighted."),
    (f"<strong>Clic sur un registre</strong> : toutes ses occurrences sont surlignées, toutes tailles confondues (<code>rax</code>, <code>eax</code>, <code>al</code>…). {k('Échap')} pour effacer.",
     f"<strong>Click on a register</strong>: every occurrence is highlighted, whatever its size (<code>rax</code>, <code>eax</code>, <code>al</code>…). {k('Esc')} to clear."),
    ("<strong>Vos commentaires et marque-pages</strong>, enregistrés dans le fichier <code>.cmt</code> avec la table. Un commentaire remplace le commentaire calculé ; un marque-page est signalé par un trait violet.",
     "<strong>Your comments and bookmarks</strong>, saved in the <code>.cmt</code> file with the table. A comment replaces the computed one; a bookmark shows as a purple mark."),
    (f"<strong>Code modifié</strong> : les instructions changées à la main ({ui('Modifier l\'instruction…')}, NOP) sont surlignées en rouge, celles qu'un script actif de la table a modifiées en orange, avec le nom du script en commentaire. Depuis la table, clic droit sur un script › {ui('Afficher dans le désassembleur','Show in disassembler')} ramène à l'endroit modifié (le script peut être actif ou non).",
     f"<strong>Modified code</strong>: instructions changed by hand ({ui('Modifier l\'instruction…')}, NOPs) are highlighted in red, those changed by an active script from the table in orange, with the script's name as a comment. From the table, right-click a script › {ui('Afficher dans le désassembleur','Show in disassembler')} takes you back to the modified spot (whether the script is active or not).")])
p("Le menu contextuel propose :","The context menu offers:")
table([("Commande","Command"),("Effet","Effect")],[
 [ui("Suivre le saut / l'appel","Follow jump / call"),("Va à la destination d'un <code>jmp</code> ou d'un <code>call</code>. Retour arrière pour revenir.","Goes to the target of a <code>jmp</code> or <code>call</code>. Backspace to return.")],
 [ui("Modifier l'instruction…")+" ("+k("F2")+")",("Remplace l'instruction par du code tapé en assembleur ou en octets (voir ci-dessous).","Replaces the instruction with code typed as assembly or as bytes (see below).")],
 [ui("Remplacer par des NOP","Replace with NOPs"),("Neutralise l'instruction tout de suite (non enregistré dans la table).","Disables the instruction right away (not saved in the table).")],
 [ui("Restaurer le code d'origine","Restore original code"),("Annule vos NOP et vos modifications.","Undoes your NOPs and edits.")],
 [ui("Créer une signature AOB / un script…"),("Calcule une signature unique, à copier ou à transformer en script (NOP ou nouveau code).","Computes a unique signature, to copy or to turn into a script (NOP or new code).")],
 [ui("Créer un script d'injection de code…"),("Prépare un script qui détourne le code vers une zone mémoire réservée, où ajouter vos propres instructions (voir <a href=\"#inject\">Injection de code</a>).","Prepares a script that diverts the code to a reserved memory area, where you add your own instructions (see <a href=\"#inject\">Code injection</a>).")],
 [ui("Compter les exécutions de cette instruction","Count executions of this instruction"),("Montre combien de fois le code passe ici, et les registres. L'adresse visée par l'instruction s'affiche ensuite en commentaire.","Shows how often the code runs through here, with registers. The address the instruction targets then shows as a comment.")],
 [ui("Quelles adresses cette instruction accède-t-elle ?"),("Liste les adresses lues ou écrites par l'instruction, avec leur valeur. Une seule adresse : le code ne sert qu'à cette valeur. Plusieurs : code partagé (joueur et ennemis), à modifier avec prudence.","Lists the addresses the instruction reads or writes, with their value. A single address: the code only serves that value. Several: shared code (player and enemies), to patch with care.")],
 [ui("Références à cette adresse…")+" ("+k("X")+")",("Cherche dans le module les sauts, appels et accès <code>[rip ± X]</code> qui visent l'adresse : qui appelle cette fonction ?","Searches the module for jumps, calls and <code>[rip ± X]</code> accesses that target the address: who calls this function?")],
 [ui("Rechercher une instruction…")+" ("+k("Ctrl")+"+"+k("F")+")",("Cherche un texte dans le code du module, sans tenir compte des espaces ni de la casse : <code>+0x190</code> trouve tout ce qui touche ce champ.","Searches the module's code for text, ignoring spaces and case: <code>+0x190</code> finds everything touching that field.")],
 [ui("Commentaire…")+" ("+k(";")+") · "+ui("Ajouter un marque-page…")+" ("+k("Ctrl")+"+"+k("B")+")",("Annoter le code ; les marque-pages se retrouvent dans le sous-menu "+ui("Marque-pages")+".","Annotate the code; bookmarks are listed in the "+ui("Marque-pages")+" submenu.")],
 [ui("Afficher dans l'éditeur hexa","Show in hex editor"),("Place la vue hexa sur les octets de l'instruction.","Moves the hex view to the instruction's bytes.")],
 [ui("Copier l'instruction","Copy instruction"),"—"]])

p(f"{ui('Modifier l\'instruction…')} ouvre une boîte avec deux champs liés : {ui('Instruction :')} (syntaxe Intel, comme à l'écran) et {ui('Octets :')} (hexadécimal). Taper dans l'un met l'autre à jour, et l'aperçu montre le code tel que le désassembleur le relira. Un code plus court que l'original est complété par des NOP ; plus long, il écrase les instructions suivantes, et la boîte le signale. Plusieurs instructions se séparent par <code>;</code>. Les sauts et appels prennent une adresse absolue, comme à l'écran.",
  f"{ui('Modifier l\'instruction…')} opens a box with two linked fields: {ui('Instruction :')} (Intel syntax, as shown on screen) and {ui('Octets :')} (hexadecimal). Typing in one updates the other, and the preview shows the code as the disassembler will read it back. Code shorter than the original is padded with NOPs; longer code overwrites the following instructions, and the box warns about it. Separate several instructions with <code>;</code>. Jumps and calls take an absolute address, as on screen.")
p(f"{ui('Appliquer')} écrit le code tout de suite ; {ui('Créer un script')} ajoute plutôt à la table un script avec signature AOB, que l'on coche et décoche à volonté. L'assembleur intégré couvre les instructions courantes (<code>mov</code>, <code>add</code>/<code>sub</code>/<code>cmp</code>…, <code>inc</code>/<code>dec</code>, <code>lea</code>, <code>test</code>, sauts, décalages, <code>movzx</code>, <code>cmovcc</code>/<code>setcc</code>, <code>push</code>/<code>pop</code>, flottants SSE comme <code>movss</code> ou <code>subss</code>) ; pour le reste, saisissez les octets.",
  f"{ui('Appliquer')} writes the code right away; {ui('Créer un script')} instead adds a script with an AOB signature to the table, to tick and untick at will. The built-in assembler covers common instructions (<code>mov</code>, <code>add</code>/<code>sub</code>/<code>cmp</code>…, <code>inc</code>/<code>dec</code>, <code>lea</code>, <code>test</code>, jumps, shifts, <code>movzx</code>, <code>cmovcc</code>/<code>setcc</code>, <code>push</code>/<code>pop</code>, SSE floats such as <code>movss</code> or <code>subss</code>); for anything else, type the bytes.")
code('''
chenille-neon+13EE78  41 8B 85 90 01 00 00  mov eax, dword ptr [r13 + 0x190]   ; vies / lives
chenille-neon+13EE7F  31 C9                 xor ecx, ecx
chenille-neon+13EE81  83 E8 01              sub eax, 1      ->  sub eax, 0  (83 E8 00)
chenille-neon+13EE84  0F 42 C1              cmovb eax, ecx
chenille-neon+13EE87  41 89 85 90 01 00 00  mov dword ptr [r13 + 0x190], eax''',("Exemple : vies infinies en changeant un seul octet. Remplacer le sub par des NOP déclencherait le game over : le saut qui suit lit les indicateurs du sub.","Example: infinite lives by changing a single byte. NOPing the sub would trigger game over: the following jump reads the sub's flags."))

h3('dissect','Dissection de structures','Structure dissect')
p(f"{ui('Outils › Dissection de structures…')} ({k('Ctrl')}+{k('Maj')}+{k('D')}), ou {ui('Disséquer comme une structure')} dans le menu de la vue hexa, lit la mémoire autour d'une adresse comme une suite de champs dont le type est deviné : pointeurs, entiers, flottants, doubles, textes. Un pointeur se déplie sur la structure qu'il désigne, autant de niveaux que l'on veut. Les valeurs se mettent à jour en direct, en rouge quand elles changent.",
  f"{ui('Outils › Dissection de structures…')} ({k('Ctrl')}+{k('Maj')}+{k('D')}), or {ui('Disséquer comme une structure')} in the hex view menu, reads the memory around an address as a list of fields whose type is guessed: pointers, integers, floats, doubles, strings. A pointer expands into the structure it points to, as many levels as you like. Values update live, in red when they change.")
ul([("Partez de l'adresse d'une valeur trouvée moins quelques dizaines d'octets, ou d'un pointeur statique (<code>[testgame+4060]</code>) : les champs voisins (mana, or, position…) apparaissent d'un coup.",
     "Start from the address of a found value minus a few dozen bytes, or from a static pointer (<code>[testgame+4060]</code>): neighbouring fields (mana, gold, position…) show up at once."),
    (f"Clic droit sur un champ : {ui('Ajouter à la table')} avec son chemin complet (<code>[[testgame+4060]+28]+10</code>), changer son {ui('Type')}, l'afficher en mémoire. Double-clic sur la valeur pour la modifier.",
     f"Right-click a field: {ui('Ajouter à la table')} with its full path (<code>[[testgame+4060]+28]+10</code>), change its {ui('Type')}, show it in memory. Double-click the value to edit it.")])
p(f"{ui('Outils › Régions mémoire…')} liste toutes les régions du jeu : adresses, taille, protection (<code>rwx</code>), type (image, privée, partagée) et fichier. Double-clic : ouvrir dans le désassembleur (code) ou la vue hexa (données).",
  f"{ui('Outils › Régions mémoire…')} lists all of the game's regions: addresses, size, protection (<code>rwx</code>), type (image, private, shared) and file. Double-click: open in the disassembler (code) or the hex view (data).")

h3('debugger','Débogueur intégré','Built-in debugger')
p("Le visualiseur mémoire contient un débogueur : points d'arrêt, pas à pas, registres et pile, comme dans Cheat Engine. Il s'attache au jeu sans l'arrêter, et le jeu ne s'arrête que sur un point d'arrêt ou une pause. Le plus simple : sélectionner une instruction et appuyer sur "+k("F5")+" ; le débogueur s'attache tout seul et une pastille rouge marque le point d'arrêt.",
  "The memory viewer includes a debugger: breakpoints, stepping, registers and stack, as in Cheat Engine. It attaches to the game without stopping it, and the game only stops on a breakpoint or a pause. The easy way: select an instruction and press "+k("F5")+"; the debugger attaches by itself and a red dot marks the breakpoint.")
table([("Commande","Command"),("Touche","Key"),("Effet","Effect")],[
 [ui("Point d'arrêt"),k("F5"),("Pose ou retire un point d'arrêt sur l'instruction sélectionnée (clic dans la colonne des pastilles aussi).","Sets or removes a breakpoint on the selected instruction (a click in the dot column works too).")],
 [ui("Continuer"),k("F9"),("Reprend jusqu'au prochain point d'arrêt.","Resumes until the next breakpoint.")],
 [ui("Pause"),k("F12"),("Arrête tous les threads du jeu.","Stops all the game's threads.")],
 [ui("Pas à pas détaillé"),k("F7"),("Une instruction ; entre dans les <code>call</code>.","One instruction; enters <code>call</code>s.")],
 [ui("Pas à pas principal"),k("F8"),("Une instruction ; un <code>call</code> s'exécute en entier.","One instruction; a <code>call</code> runs as a whole.")],
 [ui("Pas à pas sortant"),k("Maj")+"+"+k("F8"),("Jusqu'au retour de la fonction en cours.","Until the current function returns.")],
 [ui("Exécuter jusqu'au curseur"),k("F4"),("Jusqu'à l'instruction sélectionnée.","Until the selected instruction.")],
 [ui("Placer rip ici"),"—",("L'instruction sélectionnée sera la prochaine exécutée : saute du code.","The selected instruction runs next: skips code.")],
 [ui("Tracer…"),"—",("Exécute N instructions pas à pas et les liste avec leurs registres : idéal pour suivre d'où vient une valeur.","Single-steps N instructions and lists them with their registers: ideal to follow where a value comes from.")]])
ul([("<strong>Instruction courante</strong> : triangle jaune dans la marge. La pastille d'un point d'arrêt conditionnel est cerclée de violet ; grise quand il est désactivé.",
     "<strong>Current instruction</strong>: yellow triangle in the margin. A conditional breakpoint's dot has a purple ring; grey when disabled."),
    ("<strong>Registres</strong> : modifiés depuis l'arrêt précédent en rouge, ce qu'ils pointent en clair (fonction, module, chaîne), indicateurs décodés (CF ZF SF…), registres xmm en flottants. Double-clic pour modifier une valeur. Le menu « Thread » montre où en est chaque thread.",
     "<strong>Registers</strong>: changed since the previous stop in red, what they point to in plain text (function, module, string), decoded flags (CF ZF SF…), xmm registers as floats. Double-click to edit a value. The “Thread” menu shows where each thread is."),
    ("<strong>Pile</strong> : valeurs à partir de <code>rsp</code> ; les adresses de retour sont reconnues (« retour vers main+1B0 »). Double-clic pour suivre une valeur.",
     "<strong>Stack</strong>: values from <code>rsp</code>; return addresses are recognised (“return to main+1B0”). Double-click to follow a value."),
    ("<strong>Points d'arrêt</strong> : liste avec nombre de passages ; décocher pour désactiver. Une <strong>condition</strong> limite l'arrêt : <code>rax == 5</code>, <code>rdi != 0 &amp;&amp; [rdi+10] &gt; #100</code>, <code>ecx &lt; 3 || edx == 0</code> (registres, <code>[x]</code> pour lire la mémoire, hexadécimal par défaut).",
     "<strong>Breakpoints</strong>: list with hit counts; untick to disable. A <strong>condition</strong> narrows the stop: <code>rax == 5</code>, <code>rdi != 0 &amp;&amp; [rdi+10] &gt; #100</code>, <code>ecx &lt; 3 || edx == 0</code> (registers, <code>[x]</code> to read memory, hexadecimal by default)."),
    (f"<strong>Sur les données</strong> : dans la vue hexa, {ui('Point d\'arrêt à l\'écriture (4 octets)')} ou {ui('Point d\'arrêt à l\'accès (4 octets)')} arrête le jeu juste après l'instruction qui touche la valeur.",
     f"<strong>On data</strong>: in the hex view, {ui('Point d\'arrêt à l\'écriture (4 octets)')} or {ui('Point d\'arrêt à l\'accès (4 octets)')} stops the game right after the instruction touching the value.")])
p(f"<strong>Modifier les registres à cet endroit</strong> (clic droit dans le désassembleur, ou {ui('Modifier les registres…')} dans la liste) : au lieu d'arrêter le jeu, le point d'arrêt change des registres puis le laisse continuer. Exemple sur le <code>mov [rdi+10], eax</code> qui écrit la vie : <code>eax = #9999</code> et la vie reste à 9999, sans patch du code. <code>rip = rip + 3</code> saute l'instruction. La condition du point d'arrêt s'applique aussi.",
  f"<strong>Change registers at this location</strong> (right-click in the disassembler, or {ui('Modifier les registres…')} in the list): instead of stopping the game, the breakpoint changes registers then lets it run. Example on the <code>mov [rdi+10], eax</code> writing health: <code>eax = #9999</code> and health stays at 9999, without patching the code. <code>rip = rip + 3</code> skips the instruction. The breakpoint condition also applies.")
note('info',"Les points d'arrêt ordinaires sont des <code>int3</code> écrits dans le code, sans limite de nombre : ils restent invisibles pour la vue hexa, le désassembleur et les signatures AOB, et les patchs ou scripts les conservent. Les points d'arrêt matériels (exécution, écriture, accès) n'écrivent rien mais sont limités à 4, partagés avec « Qu'est-ce qui écrit ». Tant que le débogueur est attaché, les surveillances et l'injection de code passent par lui.",
     "Ordinary breakpoints are <code>int3</code> written into the code, with no limit: they stay invisible to the hex view, the disassembler and AOB signatures, and patches or scripts keep them. Hardware breakpoints (execute, write, access) write nothing but are limited to 4, shared with “What writes”. While the debugger is attached, watches and code injection go through it.")
note('tip',f"Pour un débogueur complet à part, {ui('Processus › Déboguer avec un débogueur externe')} lance edb (Linux) ou x64dbg (Windows) sur le jeu ouvert ; la commande se règle dans {ui('Processus › Choisir le débogueur externe…')} (<code>%p</code> = PID). CheatMagic lit la mémoire sans s'attacher : les deux outils travaillent ensemble, mais n'attachez pas le débogueur intégré en même temps.",
     f"For a full separate debugger, {ui('Processus › Déboguer avec un débogueur externe')} starts edb (Linux) or x64dbg (Windows) on the open game; set the command in {ui('Processus › Choisir le débogueur externe…')} (<code>%p</code> = PID). CheatMagic reads memory without attaching: both tools work together, but do not attach the built-in debugger at the same time.")

h2('scripts','Signatures AOB et scripts','AOB signatures and scripts')
p("Modifier du code avec une adresse fixe casse à la première mise à jour du jeu. Une <strong>signature AOB</strong> décrit l'instruction par ses octets, en remplaçant par <code>??</code> ce qui change d'une version à l'autre ; le script la recherche à chaque activation.",
  "Patching code at a fixed address breaks on the first game update. An <strong>AOB signature</strong> describes the instruction by its bytes, replacing what varies between versions with <code>??</code>; the script searches for it each time it is enabled.")
p(f"Le plus simple : depuis « Qu'est-ce qui écrit » ou le désassembleur, {ui('Créer un script…')}, puis {ui('NOP')} ou un nouveau code, et {ui('Créer un script')}. CheatMagic génère la signature et le script. Pour en écrire un à la main : {ui('Nouveau script…')} sous la table. Le bouton {ui('Vérifier')} teste la section [ENABLE] sans rien écrire.",
  f"The easy way: from “What writes” or the disassembler, {ui('Créer un script…')}, then {ui('NOP')} or new code, and {ui('Créer un script')}. CheatMagic generates the signature and the script. To write one by hand: {ui('Nouveau script…','New script')} below the table. The {ui('Vérifier','Check')} button tests the [ENABLE] section without writing anything.")
code('''[ENABLE]
aobscanmodule(DMG, testgame, 89 47 10 85 C0)   // cherche la signature dans le module
registersymbol(DMG)                            // rend DMG utilisable ailleurs
DMG:
  nop 3                                        // remplace 3 octets par des NOP

[DISABLE]
DMG:
  db 89 47 10                                  // remet les octets d'origine
unregistersymbol(DMG)''',("Exemple : invincibilité par NOP de l'écriture de la vie","Example: invincibility by NOPing the health write"))
table([("Élément","Element"),("Syntaxe","Syntax"),("Rôle","Purpose")],[
 [("Sections","Sections"),c("[ENABLE]")+" "+c("[DISABLE]"),("Ce qui s'exécute quand on coche / décoche. Un [DISABLE] vide restaure automatiquement les octets d'origine.","What runs when you tick / untick. An empty [DISABLE] restores the original bytes automatically.")],
 [("Adresse","Address"),c("game.exe+1234:")+" "+c("[[base]+10]+8:")+" "+c("DMG:"),("Les lignes suivantes s'écrivent à partir de là.","The following lines are written from there.")],
 [("Octets","Bytes"),c("db 90 90")+" · "+c("dw 1")+" · "+c("dd #100")+" · "+c("dq 0"),("Écrit 1, 2, 4 ou 8 octets par valeur. <code>#</code> = décimal.","Writes 1, 2, 4 or 8 bytes per value. <code>#</code> = decimal.")],
 [("Flottant","Float"),c("dd (float)1.5"),("Écrit un float.","Writes a float.")],
 [("NOP","NOP"),c("nop 6"),("Écrit 6 octets <code>90</code>.","Writes 6 <code>90</code> bytes.")],
 [("Copie","Copy"),c("readmem(adresse, taille)"),("Recopie des octets lus ailleurs.","Copies bytes read from elsewhere.")],
 [("Recherche","Search"),c("aobscan(nom, 48 8B ?? 05)"),("Cherche le motif dans toute la mémoire exécutable.","Searches the pattern in all executable memory.")],
 ["",c("aobscanmodule(nom, game.exe, motif)"),("Cherche dans un seul module : plus rapide et plus sûr.","Searches a single module: faster and safer.")],
 ["",c("aobscanregion(nom, début, fin, motif)"),("Cherche entre deux adresses.","Searches between two addresses.")],
 [("Symboles","Symbols"),c("define(nom, expr)")+" · "+c("registersymbol(nom)")+" · "+c("unregistersymbol(nom)"),("Nomme une adresse ; un symbole enregistré est utilisable dans la table et les autres scripts.","Names an address; a registered symbol can be used in the table and in other scripts.")],
 [("Commentaires","Comments"),c("// …")+" · "+c("{ … }"),""]])
note('info',"Les nombres sont en hexadécimal par défaut, comme dans Cheat Engine, y compris dans les instructions (<code>sub eax, 10</code> retire 16 ; <code>#10</code> = décimal). Les écritures d'un script sont transactionnelles : si l'une échoue, celles déjà faites sont annulées et la mémoire réservée est libérée.",
     "Numbers are hexadecimal by default, as in Cheat Engine, including in instructions (<code>sub eax, 10</code> subtracts 16; <code>#10</code> = decimal). A script's writes are transactional: if one fails, those already done are rolled back and reserved memory is freed.")

h3('inject','Injection de code','Code injection')
p("Remplacer une instruction ne permet d'écrire que dans la place qu'elle occupe. Pour ajouter du code (une condition, un calcul), le script réserve une zone de mémoire exécutable dans le jeu, y place le nouveau code, et remplace l'instruction d'origine par un saut vers cette zone. À la fin, le code revient juste après l'instruction détournée.",
  "Replacing an instruction only lets you write within the space it takes. To add code (a condition, a calculation), the script reserves an executable memory area in the game, puts the new code there, and replaces the original instruction with a jump to that area. At the end, the code jumps back right after the diverted instruction.")
p(f"Dans le désassembleur, clic droit › {ui('Créer un script d\'injection de code…')} prépare tout : la signature, la zone réservée près du module, le détour, et une copie du code d'origine (sauts et accès <code>[rip ± X]</code> recalculés). Il reste à écrire vos instructions à l'endroit indiqué.",
  f"In the disassembler, right-click › {ui('Créer un script d\'injection de code…')} sets everything up: the signature, the reserved area near the module, the detour, and a copy of the original code (jumps and <code>[rip ± X]</code> accesses recomputed). All that is left is to write your instructions at the marked spot.")
code('''[ENABLE]
// Injection de code à testgame+13B6
aobscanmodule(cm_inject_13B6, testgame, 89 47 10 85 C0 7E 03)
alloc(newmem, 1000, cm_inject_13B6)   // mémoire exécutable près du code
label(code)
label(return)

newmem:
  mov eax, #100                       // ajouté : la vie repart à 100

code:                                 // code d'origine recopié
  mov dword ptr [rdi + 0x10], eax
  test eax, eax
  jmp return

cm_inject_13B6:
  jmp newmem                          // détour (5 octets)
return:
registersymbol(cm_inject_13B6)

[DISABLE]
cm_inject_13B6:
  db 89 47 10 85 C0
unregistersymbol(cm_inject_13B6)
dealloc(newmem)''',("Exemple : le modèle généré pour l'écriture de la vie de testgame, complété d'une ligne. La vie repart à 100 à chaque dégât.","Example: the template generated for testgame's health write, plus one line. Health goes back to 100 on every hit."))
table([("Élément","Element"),("Syntaxe","Syntax"),("Rôle","Purpose")],[
 [("Mémoire","Memory"),c("alloc(nom, taille[, près_de])"),("Réserve de la mémoire exécutable, près d'une adresse ou d'un module pour que les sauts tiennent sur 5 octets.","Reserves executable memory, near an address or module so jumps fit in 5 bytes.")],
 ["",c("dealloc(nom)"),("Libère la zone à la désactivation.","Frees the area on disable.")],
 [("Étiquettes","Labels"),c("label(nom)")+" · "+c("nom:"),("Déclare puis place une étiquette, utilisable avant sa définition.","Declares then places a label, usable before its definition.")],
 [("Instructions","Instructions"),c("mov eax, [monSymbole]")+" · "+c("jmp return"),("Toute ligne qui n'est pas une commande est assemblée. Opérandes : registres, nombres, symboles, étiquettes, expressions <code>\"jeu\"+1234</code>.","Any line that is not a command is assembled. Operands: registers, numbers, symbols, labels, <code>\"game\"+1234</code> expressions.")]])
note('warn',"Sous Linux, réserver de la mémoire passe par ptrace : une surveillance « Qu'est-ce qui écrit » ne doit pas être active au même moment. Les jeux Linux 32 bits ne sont pas pris en charge pour l'injection.",
     "On Linux, reserving memory goes through ptrace: a “What writes” watch must not be active at the same time. 32-bit Linux games are not supported for injection.")

h2('trainer','Générer un trainer','Generating a trainer')
p(f"{ui('Fichier › Générer un trainer autonome…')} ou {k('Ctrl')}+{k('T')} transforme la table en un exécutable unique, sans dépendance, à donner tel quel. Il attend le jeu, s'y attache et applique les cheats par raccourcis clavier globaux ou d'un clic.",
  f"{ui('Fichier › Générer un trainer autonome…','File › Generate a standalone trainer')} or {k('Ctrl')}+{k('T')} turns the table into a single executable with no dependencies, ready to hand over. It waits for the game, attaches to it and applies cheats through global hotkeys or a click.")
fig('trainer.png',"Un trainer généré : liste des cheats, état, scroller et oscilloscope de la musique.","A generated trainer: cheat list, state, scroller and music oscilloscope.")
table([("Champ","Field"),("Rôle","Purpose")],[
 [ui("Titre","Title"),("Affiché en grand, et nom du fichier proposé.","Shown in large type, and the suggested file name.")],
 [ui("Processus du jeu","Game process"),("Nom de l'exécutable à attendre, par exemple <code>game.exe</code>.","Name of the executable to wait for, e.g. <code>game.exe</code>.")],
 [ui("À propos","About"),("Texte libre (auteur, version du jeu) qui défile dans le scroller.","Free text (author, game version) that runs in the scroller.")],
 [ui("Musique","Music"),("Module tracker <code>.xm</code>, <code>.mod</code> ou <code>.s3m</code> joué en boucle. Facultatif. Utilisez une musique dont vous avez les droits.","Tracker module <code>.xm</code>, <code>.mod</code> or <code>.s3m</code>, looped. Optional. Use music you have the rights to.")],
 [ui("Logo"),("Image affichée en en-tête à la place du titre (560×180 max, transparence gérée). Facultatif.","Image shown in the header instead of the title (560×180 max, transparency supported). Optional.")],
 [ui("Icône","Icon"),("Image carrée : icône de la fenêtre et du <code>.exe</code> Windows. Facultatif.","Square image: window icon and Windows <code>.exe</code> icon. Optional.")],
 [ui("Couleur d'accent","Accent colour"),("Couleur du cadre, des touches et du scroller.","Colour of the frame, key badges and scroller.")],
 [ui("Plateforme cible","Target platform"),("Linux (binaire statique) ou Windows (<code>.exe</code>). Les deux se génèrent depuis Linux si MinGW était présent à la compilation.","Linux (static binary) or Windows (<code>.exe</code>). Both can be generated from Linux if MinGW was available at build time.")]])
p("Pour chaque entrée de la table, choisissez si elle est incluse, son action, son raccourci (F1–F12, chiffres, pavé numérique, lettres) et, si vous voulez, des modificateurs (Ctrl, Alt, Maj, seuls ou combinés) :",
  "For each table entry, choose whether it is included, its action, its hotkey (F1–F12, digits, numpad, letters) and, if you wish, modifiers (Ctrl, Alt, Shift, alone or combined):")
note('info',"Une lettre ou un chiffre seul se déclenche dès que vous le tapez en jeu : donnez-lui un modificateur. Un raccourci ne part que si les modificateurs enfoncés sont <strong>exactement</strong> ceux choisis : F1 ne réagit pas à Ctrl+F1, et inversement.",
     "A bare letter or digit fires whenever you type it in game: give it a modifier. A hotkey only fires when the modifiers held are <strong>exactly</strong> the chosen ones: F1 does not react to Ctrl+F1, and vice versa.")
table([("Action","Action"),("Effet à chaque appui","Effect on each press"),("Exemple","Example")],[
 [ui("Geler / dégeler","Freeze / unfreeze"),("Écrit la valeur et la maintient ; un second appui relâche.","Writes the value and holds it; a second press releases.")," "+bi("Vie bloquée à 999","Health locked at 999")],
 [ui("Définir la valeur","Set value"),("Écrit la valeur une fois.","Writes the value once."),bi("Munitions à 99","Ammo to 99")],
 [ui("Ajouter la valeur","Add value"),("Ajoute la valeur à celle en mémoire (négatif pour retirer).","Adds the value to the one in memory (negative to subtract)."),bi("+1000 or","+1000 gold")],
 [ui("Activer / désactiver le script","Enable / disable script"),("Bascule un script de la table.","Toggles a table script."),bi("Invincibilité par NOP","NOP invincibility")]])
note('warn',"Un trainer bâti sur des adresses brutes cesse de marcher dès que le jeu redémarre. N'y mettez que des <strong>pointeurs statiques</strong> ou des <strong>scripts AOB</strong>.",
     "A trainer built on raw addresses stops working as soon as the game restarts. Only include <strong>static pointers</strong> or <strong>AOB scripts</strong>.")
h3('trainer-run','Utiliser le trainer','Using the trainer')
table([("Système","System"),("Lancement","How to run"),("Remarques","Notes")],[
 ["Windows",("Double-clic (en administrateur si le jeu l'exige).","Double-click (as administrator if the game requires it)."),("Raccourcis globaux, actifs en jeu.","Global hotkeys, active in game.")],
 ["Linux",c("sudo ./mon_trainer"),("Root donne l'accès mémoire et les raccourcis globaux. Sans root, les raccourcis ne marchent que si la fenêtre du trainer a le focus.","Root gives memory access and global hotkeys. Without root, hotkeys only work while the trainer window has focus.")]])
ul([("La fenêtre n'a pas de bordure : déplacez-la en la tirant par son en-tête. Boutons réduire et fermer en haut à droite.","The window has no border: drag it by its header. Minimise and close buttons are at the top right."),
    ("Cliquez sur une ligne pour déclencher le cheat ; la molette fait défiler la liste au-delà de douze cheats.","Click a row to trigger the cheat; the wheel scrolls the list beyond twelve cheats."),
    ("Le bouton <code>♪</code> coupe ou relance la musique.","The <code>♪</code> button mutes or resumes the music.")])
table([("Option","Option"),("Effet","Effect")],[
 [c("--mute"),("Démarre sans musique.","Starts without music.")],
 [c("--console"),("Linux : interface texte dans le terminal. Utilisée automatiquement s'il n'y a pas de serveur d'affichage.","Linux: text interface in the terminal. Used automatically when there is no display server.")],
 [c("CHEATMAGIC_SCALE=2"),("Linux : force l'agrandissement de la fenêtre (1 à 4). Par défaut ×2 sur les écrans très haute définition.","Linux: forces the window scale (1 to 4). Defaults to ×2 on very high-resolution screens.")]])
note('info',"Sous Linux le son passe par <code>pacat</code>, <code>pw-cat</code> ou <code>aplay</code> : l'un des trois doit être installé (c'est le cas sur presque tous les bureaux). La fenêtre utilise X11, donc XWayland sous Wayland.",
     "On Linux, sound goes through <code>pacat</code>, <code>pw-cat</code> or <code>aplay</code>: one of them must be installed (true on almost every desktop). The window uses X11, hence XWayland under Wayland.")

h2('tutorial','Tutoriel complet avec le jeu d\'exemple','Full tutorial with the sample game')
p("Le dépôt contient <code>testgame</code>, un petit jeu en console fait pour s'entraîner : la vie baisse, l'or monte, le mana est un float.",
  "The repository ships <code>testgame</code>, a small console game made for practice: health drops, gold rises, mana is a float.")
code('''./build/testgame                                    # dans un premier terminal
./build/cheatmagic --pid $(pgrep -n testgame)       # dans un second''')
h3('tut1','1. Trouver la vie (valeur exacte)','1. Find health (exact value)')
ul([(f"{ui('Type de valeur')} : 4 octets. {ui('Type de scan')} : Valeur exacte.", f"{ui('Type de valeur')}: 4 bytes. {ui('Type de scan')}: Exact value."),
    (f"Tapez la vie affichée par le jeu, {ui('Premier scan')}.", f"Type the health shown by the game, {ui('Premier scan','First scan')}."),
    (f"Attendez qu'elle change, tapez la nouvelle valeur, {ui('Scan suivant')}. Deux ou trois passes suffisent.", f"Wait for it to change, type the new value, {ui('Scan suivant','Next scan')}. Two or three passes are enough."),
    ("Double-cliquez sur le résultat restant : il arrive dans la table.","Double-click the remaining result: it lands in the table.")],True)
h3('tut2','2. Geler et modifier','2. Freeze and edit')
ul([(f"Double-cliquez sur la valeur, mettez <code>999</code>. Cochez {ui('Actif')} : la vie ne bouge plus.", f"Double-click the value, enter <code>999</code>. Tick {ui('Actif','Active')}: health no longer moves."),
    ("Décochez pour la suite du tutoriel.","Untick it for the rest of the tutorial.")],True)
h3('tut3','3. Trouver le mana (valeur inconnue, float)','3. Find mana (unknown value, float)')
ul([(f"{ui('Nouveau scan')}, {ui('Type de valeur')} : Float, {ui('Type de scan')} : Valeur initiale inconnue, {ui('Premier scan')}.", f"{ui('Nouveau scan','New scan')}, {ui('Type de valeur','Value type')}: Float, {ui('Type de scan')}: Unknown initial value, {ui('Premier scan','First scan')}."),
    (f"Alternez {ui('A augmenté')} / {ui('A changé')} quand le mana bouge et {ui('N' + chr(39) + 'a pas changé')} juste après un scan, jusqu'à quelques résultats.", f"Alternate {ui('A augmenté','Increased')} / {ui('A changé','Changed')} when mana moves and {ui('N' + chr(39) + 'a pas changé','Unchanged')} right after a scan, down to a few results.")],True)
h3('tut4','4. Rendre la vie invincible (script)','4. Make health invincible (script)')
ul([(f"Clic droit sur la vie › {ui('Qu' + chr(39) + 'est-ce qui écrit à cette adresse ?')}.", f"Right-click health › {ui('Qu' + chr(39) + 'est-ce qui écrit à cette adresse ?','What writes to this address?')}."),
    (f"Quand l'instruction apparaît, sélectionnez-la et cliquez {ui('Créer un script…')}, puis {ui('NOP')} et {ui('Créer un script')}, enfin {ui('Arrêter')}.", f"When the instruction shows up, select it and click {ui('Créer un script…')}, then {ui('NOP')} and {ui('Créer un script')}, finally {ui('Arrêter','Stop')}."),
    ("Cochez le script dans la table : la vie cesse de baisser. Décochez : le code d'origine revient.","Tick the script in the table: health stops dropping. Untick: the original code is back.")],True)
h3('tut5','5. Obtenir une adresse stable (pointeurs)','5. Get a stable address (pointers)')
ul([(f"Clic droit sur la vie › {ui('Scan de pointeurs pour cette adresse…')}, {ui('Lancer le scan')}.", f"Right-click health › {ui('Scan de pointeurs pour cette adresse…','Pointer scan for this address')}, {ui('Lancer le scan','Start scan')}."),
    ("Ajoutez un chemin court partant de <code>testgame</code>, enregistrez la liste.","Add a short path starting from <code>testgame</code>, save the list."),
    ("Relancez <code>testgame</code>, rattachez-vous : la ligne « pointeur » affiche toujours la bonne vie, l'adresse brute non.","Restart <code>testgame</code>, re-attach: the “pointer” row still shows the right health, the raw address does not.")],True)
h3('tut6','6. Générer le trainer','6. Generate the trainer')
ul([(f"{k('Ctrl')}+{k('T')}. Gardez le pointeur de vie (Geler / dégeler, F1) et le script (F2). Ajoutez une musique <code>.xm</code> si vous voulez.", f"{k('Ctrl')}+{k('T')}. Keep the health pointer (Freeze / unfreeze, F1) and the script (F2). Add an <code>.xm</code> tune if you like."),
    (f"{ui('Générer le trainer')}, puis <code>sudo ./Trainer_testgame</code>. Appuyez sur F1 dans le jeu.", f"{ui('Générer le trainer','Generate trainer')}, then <code>sudo ./Trainer_testgame</code>. Press F1 in the game.")],True)
p("La table <code>examples/testgame.cmt</code> contient la solution : pointeurs pour la vie, le mana, l'expérience, l'or et le nom du héros, plus le script d'invincibilité.",
  "The table <code>examples/testgame.cmt</code> holds the solution: pointers for health, mana, experience, gold and the hero's name, plus the invincibility script.")

h2('keys','Raccourcis clavier','Keyboard shortcuts')
table([("Raccourci","Shortcut"),("Action","Action")],[
 [k('Ctrl')+'+'+k('P'),("Ouvrir un processus","Open a process")],
 [k('Ctrl')+'+'+k('Shift')+'+'+k('P'),("Mettre le jeu en pause / le reprendre","Pause / resume the game")],
 [k('Ctrl')+'+'+k('M'),("Visualiseur mémoire","Memory viewer")],
 [k('Ctrl')+'+'+k('T'),("Générer un trainer","Generate a trainer")],
 [k('Ctrl')+'+'+k('N')+' · '+k('Ctrl')+'+'+k('O')+' · '+k('Ctrl')+'+'+k('S'),("Nouvelle table · Ouvrir · Enregistrer","New table · Open · Save")],
 [bi(k('Espace'),k('Space')),("Activer / désactiver les lignes sélectionnées de la table","Toggle the selected table rows")],
 [bi(k('Suppr'),k('Del')),("Supprimer les lignes sélectionnées","Delete the selected rows")],
 [bi("Double-clic","Double-click"),("Résultat : ajouter à la table · Valeur : la modifier · Groupe : replier / déplier","Result: add to table · Value: edit it · Group: collapse / expand")]])

h2('faq','Dépannage','Troubleshooting')
table([("Symptôme","Symptom"),("Cause probable et solution","Likely cause and fix")],[
 [("« Accès refusé à la mémoire du processus »","“Access denied to the process memory”"),("Droits insuffisants sous Linux : voir <a href=\"#perms\">Accès à la mémoire</a>.","Insufficient rights on Linux: see <a href=\"#perms\">Access to memory</a>.")],
 [("Le premier scan ne trouve rien","The first scan finds nothing"),("Mauvais type : essayez Float, Double, puis 2 et 8 octets. Décochez « Scan rapide ». Vérifiez que « Inscriptible » est coché ou grisé.","Wrong type: try Float, Double, then 2 and 8 bytes. Untick “Fast scan”. Check that “Writable” is ticked or greyed.")],
 [("Il reste des dizaines de résultats identiques","Dozens of identical results remain"),("Le jeu garde des copies (affichage, sauvegarde). Modifiez-les une à une, ou utilisez « Qu'est-ce qui écrit » pour trouver la vraie.","The game keeps copies (display, save data). Change them one by one, or use “What writes” to find the real one.")],
 [("La valeur modifiée revient aussitôt","The edited value snaps back"),("Vous avez changé une copie d'affichage, ou le jeu la recalcule. Gelez-la, ou cherchez la valeur source.","You changed a display copy, or the game recomputes it. Freeze it, or look for the source value.")],
 [("L'adresse ne marche plus après redémarrage","The address stops working after a restart"),("Normal pour une adresse brute : faites un <a href=\"#pointers\">scan de pointeurs</a>.","Expected for a raw address: run a <a href=\"#pointers\">pointer scan</a>.")],
 [("« Désassembleur indisponible »","“Disassembler unavailable”"),("CheatMagic a été compilé sans Capstone : installez-le et recompilez.","CheatMagic was built without Capstone: install it and rebuild.")],
 [("Le script ne s'active pas","The script will not enable"),("La signature n'est plus trouvée (jeu mis à jour) ou trouvée plusieurs fois. Recréez-la depuis le désassembleur.","The signature is no longer found (game updated) or found several times. Recreate it from the disassembler.")],
 [("Les raccourcis du trainer ne marchent pas en jeu (Linux)","Trainer hotkeys do not work in game (Linux)"),("Lancez-le avec <code>sudo</code> : les raccourcis globaux lisent <code>/dev/input</code>.","Run it with <code>sudo</code>: global hotkeys read <code>/dev/input</code>.")],
 [("Le trainer est muet (Linux)","The trainer is silent (Linux)"),("Aucun de <code>pacat</code>, <code>pw-cat</code>, <code>aplay</code> n'est installé, ou le fichier n'est pas un module tracker.","None of <code>pacat</code>, <code>pw-cat</code>, <code>aplay</code> is installed, or the file is not a tracker module.")],
 [("Le jeu plante après une modification","The game crashes after a change"),("Texte trop long, mauvais type (8 octets écrits sur une valeur de 4) ou NOP sur une instruction partagée. Relancez le jeu et vérifiez le type.","String too long, wrong type (8 bytes written over a 4-byte value) or a NOP on shared code. Restart the game and check the type.")]])

h2('license','Licence','Licence')
p("CheatMagic est distribué sous licence MIT. Il inclut libxm (WTFPL v2) pour la musique des trainers et des glyphes dérivés de Terminus Font (SIL OFL 1.1).",
  "CheatMagic is released under the MIT licence. It bundles libxm (WTFPL v2) for trainer music and glyphs derived from Terminus Font (SIL OFL 1.1).")

if _missing: print('libellés sans traduction :', sorted(set(_missing)), file=sys.stderr)
body='\n'.join(out); body=body[len('</section>'):]+'</section>'
nav=''.join(f'<a class="l{lvl}" href="#{i}">{bi(fr,en)}</a>' for i,fr,en,lvl in toc)
CSS=open(sys.argv[1]).read(); JS=open(sys.argv[2]).read()
print(f'''<!DOCTYPE html>
<html lang="fr" data-lang="fr" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CheatMagic — Notice / Manual</title>
<meta name="description" content="CheatMagic user manual: memory scanner, cheat table, pointers, scripts and standalone trainers. Notice d'utilisation complète.">
<link rel="icon" href="icon.svg" type="image/svg+xml">
<script>{JS.split("//--split--")[0]}</script>
<style>{CSS}</style>
</head>
<body>
<header class="top">
  <button id="menu" aria-label="Menu">☰</button>
  <a class="brand" href="#intro"><img src="icon.svg" alt="" width="28" height="28"> CheatMagic <small>{bi("Notice d'utilisation","User manual")}</small></a>
  <span class="grow"></span>
  <div class="seg" role="group" aria-label="Langue / Language"><button data-set-lang="fr">FR</button><button data-set-lang="en">EN</button></div>
  <button id="theme" aria-label="Thème / Theme"></button>
  <a class="gh" href="https://github.com/Antidote1911/cheatmagic">GitHub</a>
</header>
<div class="layout">
<nav id="nav">{nav}</nav>
<main>
{body}
<footer>{bi("CheatMagic · licence MIT","CheatMagic · MIT licence")}</footer>
</main>
</div>
<script>{JS.split("//--split--")[1]}</script>
</body>
</html>''')
