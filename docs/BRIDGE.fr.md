# Piloter Evisto par un script : le bridge

Le bridge joue un fichier texte dans Evisto comme le ferait une personne : ouvrir, cliquer, taper, changer de diapo, prendre des captures. Il sert à vérifier une présentation après un changement, ou à refaire toutes ses captures d’un coup.

*English: [BRIDGE.en.md](BRIDGE.en.md).*

## Premier script

Écrivez `jeu.txt`, une commande par ligne :

```text
# Trois explorations, puis une sauvegarde
open {project}
scripts allow
edit
goto 16
wait 60
# trois clics sur Explore, un sur Save
click 564 358 3
click 645 358
wait 5
shot {out}/saved.png
```

Lancez-le depuis le dossier `application` du dépôt :

```powershell
.\tools\bridge.ps1 -Script jeu.txt -Presentation samples\python-examples
```

La commande affiche le dossier où se trouve `saved.png` :

![Saved games](images/bridge.png)

## Ce que fait `bridge.ps1`

- Il copie la présentation et Evisto dans un dossier temporaire : l’original et vos réglages ne changent pas.
- `{project}` devient le chemin de la copie, `{out}` celui du dossier. Le script doit ouvrir `{project}`.
- Les connexions réseau et matérielles sont refusées, et un fichier remplace le presse-papiers.
- La fin du script ferme Evisto.

| Paramètre | Défaut | Rôle |
|---|---|---|
| `-Script` | | le fichier de commandes |
| `-Presentation` | | un `.evo`, un dossier ou son `presentation.json` |
| `-Renderer` | `vulkan` | `vulkan` ou `opengl` |
| `-Width`, `-Height` | 1600, 900 | taille de la fenêtre, donc des captures |
| `-Timeout` | 90 | secondes avant l’arrêt forcé |
| `-Exe` | `bin\Release\evisto.exe` | un autre exécutable |
| `-PassThru` | | renvoie les chemins au lieu d’un message |

Le dossier contient aussi `data\log.txt`, le journal d’Evisto, et `stdout.txt`, ce que les commandes affichent.

Sans PowerShell, `evisto --script FICHIER` joue le même fichier avec vos propres réglages et vos vrais fichiers ; écrivez alors les chemins en entier.

Sans PowerShell mais avec Python : `python tools/bridge.py jeu.txt samples/python-examples` (options `--renderer`, `--width`, `--height`, `--timeout`, `--exe`, `--reference`).

## Vérifier le résultat

| Commande | Effet |
|---|---|
| `expect CANAL VALEUR` | échec si le canal n’a pas cette valeur |
| `waitfor CANAL VALEUR [IMAGES]` | attend cette valeur, 600 images au plus, puis échec |

Les échecs et les commandes inconnues sont résumés avec leur numéro de ligne, et le lanceur échoue. `-Reference DOSSIER` compare chaque PNG du dossier à la capture de même nom, à 2 niveaux près par pixel. Prenez la capture pendant `present` : le mode création affiche le chemin de la copie temporaire.

`set` écrit un nombre, `true`, `false` ou un texte. `click`, `rclick` et `drag` acceptent `ctrl`, `shift` et `alt` en fin de ligne.

## Écrire un script

- Une ligne qui commence par `#` est un commentaire.
- Chaque commande prend une image ou quelques-unes ; `wait 60` en laisse passer 60, environ une seconde.
- Attendez après `goto`, pour que le déplacement se termine, et avant `shot`.
- Les positions sont en pixels depuis le coin en haut à gauche de la fenêtre. Prenez une première capture pour les relever, et gardez la même taille de fenêtre.
- Diapos et éléments sont numérotés à partir de 1. Un texte avec des espaces se met entre guillemets.

## Souris, clavier et captures

| Commande | Effet |
|---|---|
| `wait N` | attend N images |
| `click X Y [N]` | clic gauche, N fois |
| `rclick X Y` | clic droit |
| `move X Y` | place la souris |
| `drag X1 Y1 X2 Y2` | glisse avec le bouton gauche |
| `wheel N` | molette, vers le haut si N est positif |
| `type TEXTE` | tape le texte, jusqu’au bout de la ligne |
| `key TOUCHE [ctrl] [shift] [alt]` | `a` à `z`, `0` à `9`, `f1` à `f12`, `enter`, `escape`, `tab`, `space`, `delete`, `backspace`, `left`, `right`, `up`, `down`, `home`, `end`, `pageup`, `pagedown`, `minus`, `equal`, `kpadd`, `kpsub` |
| `shot FICHIER.png` | capture de la fenêtre, sans guillemets autour du chemin |
| `log TEXTE` | écrit le texte dans `stdout.txt` |
| `quit` | ferme Evisto |

## Fichiers et autorisations

| Commande | Effet |
|---|---|
| `open CHEMIN` | ouvre une présentation |
| `new` | nouvelle présentation |
| `save [CHEMIN]` | enregistre |
| `scripts allow` | autorise les scripts Python de la présentation ; `deny` les refuse |
| `connections allow` | autorise ses connexions ; `deny` les refuse. Les appareils branchés réagissent alors pour de vrai |
| `exportpdf FICHIER [slides]` | PDF ; `slides` pour une page par diapo |
| `exportpng DOSSIER [slides]` | images PNG dans ce dossier |
| `record movie FICHIER [H] [FPS] auto` | film de la présentation, de H pixels de haut |

## Se déplacer

| Commande | Effet |
|---|---|
| `goto N [K]` | diapo N, ou son élément K |
| `next`, `prev` | étape suivante, précédente |
| `overview` | vue d’ensemble |
| `zoom F` | zoom multiplié par F |
| `edit` | passe du mode création à la lecture, et inversement |
| `present` | démarre la présentation en plein écran |
| `theme light` | thème de l’interface : `light`, `medium` ou `dark` |
| `lang fr-fr` | langue de l’interface |

## Modifier

| Commande | Effet |
|---|---|
| `select N [K]` | sélectionne une diapo ou un élément |
| `add_slide TITRE` | ajoute une diapo |
| `add_widget N TYPE` | ajoute un élément à la diapo N : `text`, `image`, `script`… |
| `addshape N FORME X Y L H` | ajoute une forme |
| `scriptcode N K FICHIER` | remplace le code d’un script |
| `title TEXTE` | titre de la présentation |
| `undo`, `redo` | annule, rétablit |
| `dump` | écrit la présentation en JSON dans `stdout.txt` |

## Lire et écrire les canaux

| Commande | Effet |
|---|---|
| `set CANAL VALEUR` | écrit un nombre, un booléen ou un texte dans un canal |
| `channels FICHIER [TITRE]` | ajoute la valeur de tous les canaux au fichier |

Ce script compare les canaux avant et après, puis exporte les diapos :

```text
open {project}
channels {out}/values.txt avant
set speed 12
wait 5
channels {out}/values.txt apres
exportpdf {out}/slides.pdf slides
wait 120
```

Avec `-PassThru`, un programme PowerShell lit les résultats :

```powershell
$r = .\tools\bridge.ps1 -Script canaux.txt -Presentation samples\python-examples -PassThru
Get-Content "$($r.Directory)\values.txt"
Select-String "ERROR" $r.Log
```

## Autres commandes

N désigne une diapo et K un élément, numérotés à partir de 1.

### Création et fichiers

| Commande | Effet |
|---|---|
| `template NOM` | nouvelle présentation d’après un dossier de modèle |
| `newwindow [M F E T]` | fenêtre de nouvelle présentation, avec numéros de modèle, disposition, forme et thème |
| `library [save\|use\|delete NOM]` | bibliothèque de diapos ; seule, l’ouvre |
| `importlook CHEMIN` | reprend les couleurs et styles d’une présentation |
| `importdoc FICHIER` | importe un fichier PowerPoint ou Impress |
| `import FICHIER` | ajoute un dessin SVG ou DXF |
| `drop FICHIER` | comme un fichier déposé sur la fenêtre |
| `pdf FICHIER [PAGE]` | ajoute une page de PDF ; `pdf page N` change celle sélectionnée |
| `new_table` | nouveau tableau de données |
| `thumbnail FICHIER` | ajoute la vignette d’une présentation |
| `thumbnails` | met à jour les vignettes |
| `widgetfile export\|import FICHIER` | écrit ou lit un fichier de widget |
| `widgetexport` | ouvre la fenêtre d’export de la sélection |
| `widgetsave FICHIER` | exporte avec les textes et l’image de cette fenêtre |
| `widgets [FICHIER\|CATÉGORIE [ID]] [guide]` | bibliothèque de widgets |
| `objects [N]` | médiathèque, sur la catégorie N |
| `object NOM` | ajoute un dessin de la médiathèque |
| `objectlib import\|delete CHEMIN` | importe un dossier, ou supprime |
| `objectlib rename CHEMIN NOM` | renomme |
| `objectlib add FICHIER CATÉGORIE` | ajoute un fichier |
| `modules` | fenêtre des modules |
| `installmodule FICHIER` | installe un module |
| `removemodule NOM` | retire un module |
| `passphrase TEXTE` | définit la phrase secrète des secrets |

### Mise en page et apparence

| Commande | Effet |
|---|---|
| `layout NOM` | `wheel snake line grid free star spiral tree nested rectangle` |
| `shape NOM` | forme des diapos : `disc square none` |
| `columns N` | colonnes de la disposition |
| `title_scale F` | taille du titre, de 0.2 à 10 |
| `transition NOM [S [X1 Y1 X2 Y2]]` | `default fly fade page flip zoom`, durée, courbe de rythme |
| `opening NOM [S]` | `none auto zoom_out grow spin enter appear deal follow unfold drop gather tour` ; `opening play` la joue |
| `highlight VOILE OMBRE CADRE [HALO [ZOOM FLOU]]` | mise en avant du widget courant |
| `angle N K DEG` | tourne un élément |
| `style new\|apply\|delete N K [NOM]` | styles d’un élément ; les textes ont aussi `size V` et `rename NOM` |

### Sélection et édition

| Commande | Effet |
|---|---|
| `selectmany N K...` | sélectionne plusieurs éléments |
| `copy, cut, paste` | presse-papiers de la sélection |
| `copy_picture` | copie la diapo ou l’élément en image |
| `copy_content` | copie le contenu de l’élément sélectionné |
| `edittext` | édite sur la diapo |
| `align N` | 0 gauche, 1 centre, 2 droite, 3 haut, 4 milieu, 5 bas, 6 répartir en largeur, 7 en hauteur |
| `order N` | 0 premier plan, 1 avancer, 2 reculer, 3 arrière-plan |
| `combine N` | 0 union, 1 différence, 2 intersection, 3 exclusion |
| `grow D` | décale le contour de la forme sélectionnée |
| `split` | sépare un dessin en formes |
| `points` | édite les points |
| `pen [polygon\|curve]` | outil de dessin |
| `connector` | outil connecteur |
| `connect` | relie la sélection |
| `route N` | connecteur : 0 droit, 1 coudé, 2 courbe |
| `heads A B` | extrémités : 0 aucune, 1 triangle, 2 pointe fine, 3 ouverte, 4 cercle, 5 losange, 6 barre |
| `join [A B]` | lie deux diapos |
| `find [TEXTE [PAR]]` | fenêtre rechercher et remplacer |
| `rename ANCIEN NOUVEAU` | renomme un canal ; `renamechannel` affiche en plus le résultat |
| `renamechannels CHERCHÉ PAR` | renomme les canaux de la sélection |
| `duplicatechannels` | duplique avec de nouveaux canaux |
| `hold ctrl\|shift\|left\|right` | maintient cette touche ou ce bouton ; `hold` seul relâche |
| `holdkeys LETTRE...` | maintient ces lettres, relâche les autres |
| `mouse X Y` | envoie une position de souris |

### Présentation, vue et enregistrement

| Commande | Effet |
|---|---|
| `next whole` | étape suivante sans zoom |
| `level N` | monte ou descend d’un niveau (`1` ou `-1`) |
| `view X Y Z` | place la caméra |
| `back` | revient à la présentation précédente |
| `activate N K` | actionne un élément comme en présentation |
| `talkroute [NOM]` | parcours de la présentation |
| `presenter` | écran présentateur |
| `presentershot FICHIER` | capture de l’écran présentateur |
| `rehearse` | lance une répétition |
| `duration S` | durée prévue |
| `ink pen\|highlighter\|eraser\|off` | dessin pendant la présentation |
| `comment [TEXTE]` | ajoute un commentaire, avec une réponse |
| `comments` | liste des commentaires |
| `record start\|play\|pause\|end\|dub\|window` | enregistrement |
| `record seek S` | va à cet instant |
| `record step I S` | durée de l’étape I |
| `record cut A B` | retire les événements de A jusqu’à B exclu |
| `record voice on\|off` | enregistre la voix ou non |
| `record test` | signal de test à la place du micro |
| `record movie FICHIER H FPS [vertical] [nomargins] [auto] [music=FICHIER]` | options du film |
| `exportpng DOSSIER slides L` | images de L pixels de large |

### Scripts, simulation et essais

| Commande | Effet |
|---|---|
| `scripts trust` | autorise et retient ; `scripts` seul ouvre la fenêtre |
| `scripteditor` | ouvre ou ferme l’éditeur |
| `scriptrecord N K` | enregistre une image d’un script |
| `scriptstep N` | va au pas N de l’enregistrement |
| `scriptfile FICHIER` | insère un fichier dans le script |
| `scriptmodule save\|NOM` | enregistre ou ouvre un module de `packages` |
| `editgrab` | bascule la prise de main d’un script en création |
| `algorithm N K reset\|step\|run` | pilote un algorithme |
| `camera test\|list\|on\|off` | caméra ; `test` utilise une image fixe |
| `clipboard FICHIER` | un fichier remplace le presse-papiers |
| `benchmark [N]` | chronomètre N images (600) |

### Fenêtres

| Commande | Effet |
|---|---|
| `prefs, information, properties, widget` | préférences, informations du fichier, propriétés |
| `palette [TEXTE]` | palette de commandes |
| `logwindow, channelspanel` | journal, inspecteur des canaux |
| `connectionswindow, profilewindow, historywindow` | connexions, profil, historique |
| `timeline` | chronologie des apparitions |
| `about` | fenêtre À propos |
| `splash S\|play` | écran d’accueil |
| `welcome done\|reset` | premier démarrage, fait ou non (enregistré dans les préférences) |

## Si le résultat surprend

| Constat | À faire |
|---|---|
| la capture montre un déplacement en cours | augmenter `wait` après `goto` |
| un script affiche un avertissement au lieu de tourner | ajouter `scripts allow` après `open` |
| le clic sélectionne l’élément au lieu de l’actionner | ajouter `edit` pour quitter le mode création |
| `unknown command` dans `stdout.txt` | corriger le nom ou les arguments de la commande |
| `Bridge timed out` | augmenter `-Timeout` |

Les commandes de souris, de clavier et de capture viennent d’[imgui-app](../third/imgui-app/docs/guide.fr.md#tester-linterface-par-script) et marchent dans tout programme construit dessus.
