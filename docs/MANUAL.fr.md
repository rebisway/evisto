# Mode d'emploi d'Evisto

*English version: [MANUAL.en.md](MANUAL.en.md).*

Evisto est un outil de présentation où tout l'exposé forme une seule image : les diapos sont posées sur une roue (ou une autre mise en page), et la caméra vole et zoome de l'exposé entier jusqu'à une seule phrase. Ce mode d'emploi décrit chaque fonction. Les scripts ont leurs propres pages : le [tutoriel](SCRIPT-TUTORIAL.fr.md) et la [référence de l'API](PYTHON-API.fr.md).

## Sommaire

1. [Premiers pas](#1-premiers-pas)
2. [La fenêtre](#2-la-fenêtre)
3. [Présenter](#3-présenter)
4. [Le mode création](#4-le-mode-création)
5. [La présentation et ses diapos](#5-la-présentation-et-ses-diapos)
6. [Les widgets](#6-les-widgets)
7. [Liens et infobulles](#7-liens-et-infobulles)
8. [Aide à l'écriture](#8-aide-à-lécriture)
9. [L'écran présentateur](#9-lécran-présentateur)
10. [Export PDF](#10-export-pdf)
11. [Historique et versions](#11-historique-et-versions)
12. [Copier-coller](#12-copier-coller)
13. [Scripts Python](#13-scripts-python)
14. [Thèmes et préférences](#14-thèmes-et-préférences)
15. [Fichiers et dossiers](#15-fichiers-et-dossiers)
16. [Raccourcis](#16-raccourcis)

## 1. Premiers pas

**Installer.** Lancez `Evisto-<version>-setup.exe`, ou décompressez l'archive portable où vous voulez et lancez `evisto.exe`.

**Premier démarrage.** Une fenêtre demande la langue de l'interface, indique si Python 3.12 ou plus a été trouvé (il sert aux scripts des diapos et au correcteur grammatical avancé ; un bouton mène à python.org s'il manque), et si la dernière présentation s'ouvre au démarrage.

**La démo.** **Aide > Exemples > welcome** (ou **Fichier > Ouvrir un dossier** et le dossier `samples/welcome` à côté de `evisto.exe`) : une visite d'Evisto, faite avec Evisto, avec un exemple de chaque fonction. Les autres dossiers de `samples` montrent les autres mises en page : `timeline` (frise), `roadmap` (chemin en S), `cheatsheet` (grille), `trip` (libre, sans forme de diapo) ; `shapes` montre toutes les formes et les dessins SVG et DXF, `python-examples` contient onze scripts en direct.

**Une présentation est un fichier `.evo` ou un dossier.** Les deux contiennent la même chose : `presentation.json` (le texte, les diapos, les widgets) et `assets/` (les images, les vidéos, les sons).

- **Fichier `.evo`** (par défaut, **Enregistrer sous...**) : tout en un seul fichier, facile à envoyer. C'est une archive zip ordinaire. À l'ouverture, Evisto l'extrait dans un dossier temporaire, effacé à la fermeture ; chaque enregistrement réécrit le fichier (4 Go au plus).
- **Dossier** (**Enregistrer dans un dossier...**) : pratique pour modifier les fichiers avec d'autres outils, suivre les versions avec git, ou pour de grosses vidéos, qui ne sont pas recopiées à chaque enregistrement.

**Ouvrir...** prend un fichier `.evo` ou le `presentation.json` d'un dossier ; **Ouvrir un dossier...** prend le dossier. On passe d'un mode à l'autre avec ces deux commandes d'enregistrement : `presentation.json` et `assets/` suivent, pas les autres fichiers du dossier. Mettez donc dans `assets/` les documents que vos liens ouvrent.

## 2. La fenêtre

- **Barre de menus** : Fichier, Édition, Affichage, Aide.
- **Barre d'icônes** (Affichage > Barre d'icônes) : nouveau, ouvrir, enregistrer, annuler, rétablir, mode création, vue d'ensemble, précédent, suivant, zoom arrière, zoom avant, écran présentateur, thème (lune, demi-disque, soleil : un clic passe au thème suivant), journal, préférences. Chaque icône donne son raccourci dans son infobulle.
- **La vue** : la présentation elle-même, sur la couleur de fond des préférences.
- **Le panneau du mode création** à gauche (Ctrl+E), et les **propriétés** du widget sélectionné, de la diapo quand aucun widget ne l'est, ou de la présentation après un clic dans le vide, ancrées à droite (**Affichage > Propriétés**, **F4** ou clic droit). La flèche en haut du panneau les libère dans une fenêtre ou les ancre à nouveau ; son bord gauche le redimensionne.
- **Le journal** (Ctrl+L) : messages d'Evisto, des scripts et erreurs. La flèche à sa droite l'ancre en bas de la fenêtre ou le libère en fenêtre ; son bord haut redimensionne le panneau ancré. **Effacer**, un filtre, et *Erreurs et avertissements seulement*.
- **La ligne d'état** en bas à gauche : le résultat de la dernière action.

## 3. Présenter

**F5** lance le **mode présentation** : les diapos seules, en plein écran, sans barre de titre, menus ni panneaux. L'exposé part de la vue d'ensemble ; **Maj+F5** part de l'étape courante. **Échap** revient à la fenêtre, en mode création. Le pointeur disparaît quand la souris ne bouge plus, et revient au premier mouvement (délai dans les préférences).

| Action | Comment |
|---|---|
| Étape suivante | → , Espace, Page suivante |
| Étape précédente | ← , Page précédente |
| Tout l'exposé | Origine, ou un clic hors des diapos |
| Zoomer | molette, + et -, vers la souris |
| Se déplacer | glisser avec le bouton droit |
| Cadrer une diapo | cliquer dessus quand elle est petite à l'écran |
| Cadrer un widget | cliquer dessus une fois sa diapo grande |
| Suivre un lien | Alt+clic sur le widget |

Une **étape** est une diapo, puis chacun de ses widgets tour à tour (sauf ceux qui ne sont pas des étapes de l'exposé, section 6), puis la diapo suivante. La caméra passe de l'une à l'autre avec la **transition** de la cible : un vol de la caméra, un fondu enchaîné ou une page qui glisse (section 5).

Le **widget actif est mis en valeur** : le reste de l'exposé s'efface derrière un voile, le widget est posé sur une carte avec une ombre, et peut recevoir un cadre ou un halo (section 5). Un widget tourné redresse la caméra quand il est actif.

**Détails cachés.** Le texte garde les mêmes retours à la ligne à tous les zooms : une petite note dans un coin reste illisible de loin et apparaît quand on zoome.

## 4. Le mode création

**Ctrl+E**, l'icône crayon ou **Édition > Mode création**. Une nouvelle présentation s'ouvre dans ce mode.

**Modèles.** **Fichier > Nouveau depuis un modèle** part d'un plan tout prêt, dans la langue de l'interface : *Exposé* (roue), *Chronologie* (ligne), *Fiches* (grille), *Sections* (chemin en S). Le résultat est une nouvelle présentation non enregistrée. Un modèle est un dossier de `templates` à côté de `evisto.exe` contenant un `presentation.json`, où `{{CLE}}` est remplacé par la traduction de la clé : ajoutez-y les vôtres.

Le **panneau** de gauche contient :

- la **liste des diapos** : Ajouter, Dupliquer, Supprimer, ▲ ▼ pour l'ordre ; un clic choisit une diapo et la cadre ; glissez une vignette pour la changer de place. Le bord bas de la liste la redimensionne ;
- la **diapo** : son titre, ses notes (pour l'écran présentateur), sa transition ;
- les **widgets** de la diapo : + Texte, + Image, + Code, + Script, + Forme, + Vidéo/son, le **Crayon**, Dupliquer, Supprimer, ▲ ▼ (l'ordre est celui des étapes et du dessin : le dernier est au-dessus). Un clic sur un widget le sélectionne et ouvre sa fenêtre ; avec Ctrl, il l'ajoute à la sélection ; glissez-le pour changer l'ordre.

**Sur la vue** :

- un **clic** sélectionne une diapo ou un widget sans bouger la vue ; un clic hors des diapos ne sélectionne plus rien ;
- un **double-clic** cadre la diapo ou le widget ; hors des diapos, il montre tout l'exposé ;
- un double-clic (ou **Entrée**) sur un **texte**, un code ou une forme pleine modifie son texte sur place, en Markdown pour un texte ; Échap ou un clic ailleurs termine ;
- **plusieurs widgets** : Ctrl+clic ou Maj+clic ajoute ou retire un widget, **Maj+glisser** depuis un endroit vide entoure les widgets à prendre, Ctrl+A les prend tous. Ils se déplacent, se copient, se dupliquent et se suppriment ensemble ; pour en redimensionner un, sélectionnez-le seul ;
- **Ctrl+G** les groupe : un clic sur l'un les sélectionne tous ; **Ctrl+Maj+G** dégroupe ;
- des **guides** apparaissent quand un bord ou le centre s'aligne sur un autre widget ou sur le centre de la diapo, et le widget s'y accroche ; Ctrl pendant le glissement les ignore ;
- un **clic droit** ouvre le menu : ajouter, modifier, copier, dupliquer, grouper, ordre, aligner et répartir. Un widget seul s'aligne sur la diapo, plusieurs entre eux ;
- **glissez** un widget pour le déplacer ; glissez un bord ou un coin du widget sélectionné pour le redimensionner ;
- la **poignée** au-dessus du widget sélectionné le fait tourner ; avec **Maj**, par pas de 15° ;
- dans la mise en page **Libre**, glissez une diapo par sa partie vide pour la déplacer ;
- **Suppr** supprime la sélection ;
- hors du mode création, **Ctrl+Maj+glisser** déplace aussi un widget.

**Annuler et rétablir** : Ctrl+Z, Ctrl+Y (ou Ctrl+Maj+Z). Le menu Édition indique ce qui sera annulé. Un champ de texte en cours de frappe a sa propre annulation.

## 5. La présentation et ses diapos

**Édition > Propriétés de la présentation**, ou le panneau des propriétés quand rien n'est sélectionné, règle tout l'exposé :

| Propriété | Effet |
|---|---|
| Titre | affiché au centre de la roue et dans la barre de titre |
| Langue des textes | langue de la correction orthographique et grammaticale |
| Mise en page | **Roue** (diapo 1 en haut, sens horaire), **Chemin en S**, **Frise**, **Grille**, **Libre** (vous placez les diapos) |
| Diapos par rangée, Espacement | pour le chemin en S et la grille ; espacement en diamètres de diapo |
| Forme des diapos | **Disque**, **Carré**, ou **Aucune** : seuls les widgets se voient, comme des documents posés sur une table |
| Diamètre des diapos, Rayon de la roue | tailles en unités de présentation ; le rayon est automatique par défaut |
| Couleur des diapos, du titre | |
| Cercle des diapos, sa couleur | le contour de chaque diapo ; 0 pour aucun |
| Lien entre les diapos, sa couleur | le trait qui relie les diapos dans l'ordre ; 0 pour aucun |
| Relier les diapos | mise en page Libre seulement, désactivé par défaut : les traits passent sous les diapos |
| Numéros des diapos | le numéro en bas de chaque diapo |
| Image de fond | une image derrière l'exposé, fixée à l'écran : elle ne bouge ni avec le zoom ni avec la vue. Étirée, remplie (rognée, proportions gardées), en mosaïque ou centrée à sa taille réelle ; son opacité laisse passer la couleur du fond |
| Voile, Ombre, Cadre, Halo (avec leurs couleurs) | la mise en valeur du widget actif ; 0 désactive un effet |
| Transition, Durée | la transition par défaut de l'exposé |

**Transitions.** *Vol de la caméra* déplace la caméra ; *Fondu enchaîné* fait apparaître la nouvelle vue sur l'ancienne ; *Page qui glisse* fait glisser l'ancienne vue (vers la gauche en avançant, vers la droite en reculant). Une diapo ou un widget peut choisir sa propre transition ; *Par défaut* prend celle de la diapo, puis celle de la présentation.

## 6. Les widgets

Chaque widget a un cadre (X, Y, Largeur, Hauteur en unités de diapo, l'origine en haut à gauche de la diapo), un **Angle**, une action **Alt+clic**, une **Infobulle**, une **Transition** et **Étape de l'exposé**. Décochez *Étape de l'exposé* pour un titre ou une décoration : les flèches le sautent, un clic dessus cadre sa diapo, l'export PDF ne lui donne pas de page, et il est grisé dans la liste des widgets.

### Texte

Du Markdown, net à tous les zooms :

- titres `#`, `##`… ; **gras** `**…**`, *italique* `*…*`, `code en ligne` ;
- listes avec `-` ou `1.`, citations avec `>`, tableaux avec `|`, liens `[texte](url)` ;
- un trait horizontal `---`.

Propriétés : police (du dossier `fonts`), taille, couleur, alignement. **Images flottantes** : **Insérer une image...** copie une image dans les assets et l'insère dans le texte ; son `align="left"` ou `"right"` la fait flotter et le texte l'entoure, sa largeur se donne en pixels ou en %.

**Styles de texte.** Un style nomme une police, une taille, une couleur et un alignement partagés par plusieurs textes ; une nouvelle présentation a *Titre*, *Corps* et *Note*. Choisissez-en un dans **Style** ; changer la police, la taille, la couleur ou l'alignement d'un texte stylé met à jour le style et tous les textes qui l'utilisent. **Nouveau style** en crée un depuis le texte courant, **Renommer** et **Supprimer** agissent sur le style choisi (les textes gardent leur aspect). *(aucun)* détache un texte.

### Image

Un fichier des assets (PNG, JPEG, BMP, GIF, TGA), choisi avec **Choisir...** (la présentation doit d'abord être enregistrée : l'image est copiée dans son dossier). **Recadrage** en garde une partie (fractions x, y, l, h), **Rotation** la tourne dans son cadre, et les quatre **coins** se déplacent pour la mettre en perspective (**Annuler la perspective** la remet à plat). **Couleur de fond** remplit les parties transparentes de l'image ; décochée, elles laissent voir la diapo.

### Code

Du code avec ses couleurs : C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell, SQL. Propriétés : langage, taille, le code lui-même (police à chasse fixe).

### Forme

**+ Forme** montre les formes en images : rectangle, ellipse, ligne, flèches, triangle, losange, parallélogramme, trapèze, polygone régulier, étoile, croix, flèches pleines, chevron, bulle, nuage, cœur, cylindre, accolade ; puis les formes libres. Propriétés : type, remplissage (formes fermées), couleur, épaisseur et style du trait (continu, tirets, points), rayon des coins (rectangle, bulle), nombre de côtés ou de branches, et **Proportion** : pointe du triangle ou de la bulle, pente du trapèze, creux de l'étoile, largeur de la croix, longueur des pointes des flèches...

**Texte** : écrit au centre des formes fermées, avec sa taille et sa couleur ; il passe à la ligne tout seul. Pour du gras, des listes ou des images, posez plutôt un widget texte sur la forme.

**Pointes** (lignes, flèches, connecteurs, formes libres ouvertes) : une au départ, une à l'arrivée, au choix : triangle, effilée, ouverte, rond, losange, barre ou aucune ; leur taille suit l'épaisseur du trait.

**Connecteur** (menu **+ Forme**) : glissez d'un widget à un autre ; la ligne suit ensuite les deux widgets quand ils bougent. Près du milieu d'un côté (un point blanc), le bout s'attache à ce côté, sinon il choisit le meilleur ; hors d'un widget, il reste libre. Glissez un bout pour le rattacher ailleurs. **Relier**, au clic droit, joint les widgets sélectionnés, chacun au suivant. Tracé droit, coudé ou courbe.

**Combiner les formes** (clic droit, plusieurs formes fermées sélectionnées) : union, différence (la plus basse moins les autres), intersection, exclusion. Le résultat est une forme libre, qui peut avoir des trous, avec l'aspect de la plus basse. **Décaler le contour**, dans les propriétés, agrandit une forme d'une distance, ou la réduit si elle est négative.

**Convertir en points** transforme un polygone ou une ellipse en forme libre du même aspect, dont les points se modifient à la souris.

**Polygone et courbe** (menu **+ Forme**) : chaque clic sur la diapo pose un point. Double clic ou **Entrée** termine, un clic sur le premier point ferme la forme, **Retour arrière** enlève le dernier point, **Échap** annule. Propriétés : *Fermée* (avec un remplissage) et *Courbe* (une courbe passe par les points, sinon des segments droits).

**Modifier les points** (case des propriétés d'une forme libre) : glissez un point pour le déplacer, un petit rond entre deux points pour en ajouter un ; **Suppr** enlève le point choisi, **Échap** termine.

**Le crayon** (bouton **Crayon**, avec sa couleur et son épaisseur) : en mode création, dessinez à main levée sur une diapo ; chaque trait devient une courbe *Dessin* qui se déplace, se redimensionne, tourne et change de couleur comme les autres.

### Dessin SVG ou DXF

**+ SVG/DXF** copie un dessin dans les assets et le pose en un seul élément, net à tout zoom, avec ses couleurs.

- **SVG** : tracés, trous, dégradés, transparences, feuilles de style simples, textes (dans la police d'Evisto). Ignorés : découpes, masques, filtres, images incorporées ; un motif devient gris. Un SVG compressé (`.svgz`) n'est pas lu.
- **DXF** (texte, pas binaire) : lignes, polylignes, cercles, arcs, ellipses, splines, hachures, textes, blocs et cotes, avec les couleurs et les pointillés des calques. Le blanc devient sombre dans le thème clair. Les hachures à motif sont montrées par un voile.

Propriétés : **Couleur de fond** met une couleur derrière le dessin, transparent sinon ; **Une seule couleur** remplace toutes celles du dessin (cochée d'office pour un dessin tout noir, invisible sur une diapo sombre) ; **Traits fins** donne l'épaisseur des traits qui n'en ont pas dans le fichier.

**Code SVG** : copiez du code `<svg ...>` depuis un éditeur ou une page, puis **Ctrl+V** sur une diapo : il devient un dessin, enregistré dans `assets`.

**Séparer en formes** remplace le dessin par des formes libres et des textes, modifiables un par un (400 au plus). Les dégradés deviennent des couleurs unies. Ces éléments ne sont pas des étapes de l'exposé ; cochez *Étape de l'exposé* pour ceux qui doivent l'être.

### Vidéo et son

**+ Vidéo/son** copie un fichier dans les assets (MP4, MOV, WMV, AVI, MKV, WebM, MP3, WAV, M4A, AAC, WMA, FLAC ; ce qui se lit dépend des codecs de Windows). **Lecture auto.** le lance quand il devient l'étape active et le met en pause quand l'exposé avance ; pendant l'exposé, un clic sur le widget actif lit ou met en pause. **En boucle**, **Volume** et, en mode création, **Lecture** avec un curseur de position. Windows seulement.

### Script

Du code Python qui dessine des contrôles et des courbes en direct : voir la section 13.

## 7. Liens et infobulles

**Alt+clic** sur un widget exécute son action :

- **Ouvrir une adresse web** ;
- **Ouvrir un fichier**, relatif au dossier de la présentation, avec le programme que choisit le système ;
- **Lancer une commande**, dans le dossier de la présentation (démarrer la démo dont vous parlez).

Un fichier ou une commande demande d'abord confirmation, car une présentation peut venir de quelqu'un d'autre ; *Ne plus demander pour cette présentation* lui fait confiance jusqu'à sa fermeture. Une **infobulle** s'affiche quand la souris s'arrête sur le widget.

## 8. Aide à l'écriture

Les champs de texte soulignent les fautes d'orthographe en rouge (dictionnaires Hunspell) et les problèmes de grammaire en bleu ([grammar-engine](https://github.com/rebisway/grammar-engine) avec Python, un jeu de règles plus réduit sans lui). Un clic droit donne les suggestions et peut ignorer une règle ; **Préférences > Règles de grammaire ignorées > Toutes les rétablir** les ramène. Les deux corrections se désactivent dans les préférences. La langue est celle de la présentation.

## 9. L'écran présentateur

**Ctrl+P**, ou **Affichage > Écran présentateur**. Sur un deuxième écran s'il y en a un (sinon dans une fenêtre), il montre le chronomètre, l'heure, l'étape en cours, la suivante et les notes de la diapo en gros caractères. Le public ne voit que la fenêtre principale. **Préférences > Écran présentateur** l'ouvre avec chaque présentation.

## 10. Export PDF

**Fichier > Exporter en PDF** :

- **Une page par étape** : chaque étape de l'exposé, telle que le public la voit ;
- **Une page par diapo** : chaque diapo cadrée entière.

Les pages sont des images de 1920×1080 (format large). Le texte du PDF n'est pas sélectionnable. Les scripts n'y montrent que leur panneau.

## 11. Historique et versions

**Ctrl+H** ou **Édition > Historique** ouvre une fenêtre à deux onglets.

- **Modifications** : chaque changement de la session, nommé d'après ce qu'il a changé (*Diapo 3 : ajout, Texte*, *Propriétés de la présentation*…). Un clic sur une étape y ramène ; les étapes suivantes restent accessibles tant que rien d'autre ne change.
- **Versions** : des copies de la présentation gardées sur le disque, hors de son dossier : à chaque enregistrement, toutes les deux minutes de modifications, à chaque ouverture (ce qui capte un changement fait hors d'Evisto) et avant chaque restauration ; les 100 dernières sont gardées. Choisissez une version pour voir ce que sa restauration changerait, puis **Restaurer cette version**. Une restauration est elle-même une modification : Ctrl+Z l'annule.

## 12. Copier-coller

En mode création, **Ctrl+C**, **Ctrl+X** et **Ctrl+V** (ou le menu Édition) copient, coupent et collent le widget sélectionné, ou la diapo sélectionnée quand aucun widget ne l'est. Un widget se colle dans la diapo sélectionnée, une diapo après la diapo sélectionnée.

Le presse-papiers est celui du système : copiez dans une fenêtre d'Evisto et collez dans une autre. Les images utilisées par le contenu collé sont copiées dans les assets de la présentation cible (qui doit être enregistrée). Un script collé depuis une autre présentation désactive les scripts jusqu'à leur examen.

## 13. Scripts Python

Un **widget script** (**+ Script**) contient du code Python qui dessine, à chaque image, du texte, des boutons, des curseurs, des cases à cocher, des listes, des champs de saisie, des barres de progression, des courbes et des graphiques. Il faut Python 3.12 ou plus. Le champ **Code** contient le code, **Taille** la taille de son texte ; la section **Test** montre les risques repérés dans le code, met l'animation en pause et enregistre une image pour la parcourir pas à pas.

**Sécurité.** Un script s'exécute avec vos droits. Les scripts d'une présentation que vous ouvrez restent désactivés tant que vous ne les autorisez pas dans la fenêtre **Scripts Python** (aussi **Édition > Scripts Python…**), qui liste chaque script avec ses risques et son code. *Toujours autoriser ces scripts tant qu'ils ne changent pas* les retient par leur empreinte SHA-256 ; **Préférences > Scripts de confiance** les liste et les retire.

Apprenez à les écrire avec le [tutoriel](SCRIPT-TUTORIAL.fr.md) ; chaque fonction est dans la [référence de l'API](PYTHON-API.fr.md).

## 14. Thèmes et préférences

**Thèmes** : sombre, intermédiaire (gris) et clair, par l'icône de la barre, **Affichage > Thème** ou les préférences. Les fenêtres se détachent toujours du fond de la présentation. Une couleur de fond que vous avez choisie est gardée quand le thème change.

**Préférences** (Ctrl+, ou **Édition > Préférences**) :

| Préférence | Effet |
|---|---|
| Langue | de l'interface ; *Langue du système* suit Windows |
| Taille du texte de l'interface | appliquée au prochain démarrage |
| Couleur du fond | derrière les diapos |
| Durée des déplacements | de la caméra, en secondes |
| Pas du zoom | facteur d'un cran de molette ou d'un + / - |
| Seuil de clic sur une diapo | sous ce diamètre à l'écran, un clic cadre la diapo entière ; au-dessus, il cadre le widget |
| Thème | sombre, intermédiaire, clair |
| Marge autour du cadrage | espace laissé autour d'une diapo ou d'un widget cadré |
| Masquer le pointeur après | en mode présentation, sans bouger la souris ; 0 : toujours visible |
| Guides d'alignement | l'accrochage des widgets déplacés |
| Taille des vignettes des diapos | dans le panneau du mode création ; 0 : les titres seuls |
| Rouvrir la dernière présentation au démarrage | quand Evisto démarre sans dossier |
| Écran présentateur | s'ouvre avec chaque présentation |
| Correction orthographique, grammaticale | les soulignements des champs de texte |
| Règles de grammaire ignorées | rétablit les règles désactivées depuis un menu |
| Scripts de confiance | les scripts autorisés pour de bon, chacun avec **Retirer** |

## 15. Fichiers et dossiers

| Où | Quoi |
|---|---|
| fichier `.evo` ou dossier de la présentation | `presentation.json`, `assets/` |
| `data/` à côté de `evisto.exe` | `preferences.json`, `log.txt`, `history/` (les versions, un dossier par présentation), `grammar/` (langues ajoutées au moteur de grammaire) |
| `lang/` à côté de `evisto.exe` | les langues de l'interface : un fichier `code.txt` chacune, voir [LANGUAGES.md](LANGUAGES.md) |
| `fonts/` à côté de `evisto.exe` | les polices proposées aux widgets texte |

## 16. Raccourcis

| Touche | Action |
|---|---|
| → / Espace / Page suivante | étape suivante |
| ← / Page précédente | étape précédente |
| ↑ / ↓ | se rapprocher / reculer d'un niveau : vue d'ensemble, diapo en cours, widget |
| Origine ou C | recentrer la vue d'ensemble |
| Molette, + / - | zoom |
| Clic | cadrer une diapo ou un widget ; hors des diapos, la vue d'ensemble |
| Clic / double-clic en mode création | sélectionner / cadrer |
| Alt+clic | suivre le lien d'un widget |
| Glisser avec le bouton droit | déplacer la vue |
| Ctrl+Maj+glisser | déplacer un widget hors du mode création |
| Maj en tournant | pas de 15° |
| Suppr | supprimer le widget sélectionné (mode création) |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Maj+S | nouveau, ouvrir, enregistrer, enregistrer sous |
| F4 | propriétés du widget, de la diapo ou de la présentation |
| F5 / Maj+F5 | présenter en plein écran, depuis le début / depuis l'étape courante |
| Échap | quitter la présentation, retour au mode création |
| Ctrl+E | mode création |
| Ctrl+P | écran présentateur |
| Ctrl+L | journal |
| Ctrl+H | historique |
| Ctrl+Z / Ctrl+Y | annuler / rétablir |
| Ctrl+C / Ctrl+X / Ctrl+V | copier / couper / coller (mode création) |
| Ctrl+A / Ctrl+D | tout sélectionner / dupliquer (mode création) |
| Ctrl+G / Ctrl+Maj+G | grouper / dégrouper (mode création) |
| Entrée | modifier le texte du widget sélectionné (mode création) |
| Ctrl+, | préférences |
