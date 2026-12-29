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
| `key TOUCHE [ctrl] [shift] [alt]` | `a` à `z`, `0` à `9`, `f1` à `f12`, `enter`, `escape`, `tab`, `space`, `delete`, `backspace`, `left`, `right`, `up`, `down`, `home`, `end`, `pageup`, `pagedown` |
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
| `set CANAL N` | écrit un nombre dans un canal |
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

## Si le résultat surprend

| Constat | À faire |
|---|---|
| la capture montre un déplacement en cours | augmenter `wait` après `goto` |
| un script affiche un avertissement au lieu de tourner | ajouter `scripts allow` après `open` |
| le clic sélectionne l’élément au lieu de l’actionner | ajouter `edit` pour quitter le mode création |
| `unknown command` dans `stdout.txt` | corriger le nom ou les arguments de la commande |
| `Bridge timed out` | augmenter `-Timeout` |

Les commandes de souris, de clavier et de capture viennent d’[imgui-app](../third/imgui-app/docs/guide.fr.md#tester-linterface-par-script) et marchent dans tout programme construit dessus.
