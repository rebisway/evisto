# Manuel d'Evisto

*English version: [MANUAL.en.md](MANUAL.en.md).*

Evisto réunit dans un même outil l'exposé, le tableau de bord, la simulation et le pilotage d'appareils. Vos diapos montrent des textes et des images, et peuvent aussi calculer, mesurer, réagir et commander pendant que vous parlez.

| Vous voulez | Evisto propose |
|---|---|
| présenter | des diapos sur une roue, une frise, une grille, une spirale, un arbre ou librement, une caméra qui passe de la vue d'ensemble à une phrase, un écran présentateur, des répétitions chronométrées et des annotations à main levée |
| créer | du Markdown écrit sur la diapo, des formes et des connecteurs, des dessins SVG et DXF, des tableaux et des graphiques, du code coloré, des images, de la vidéo et du son |
| simuler et contrôler | des instruments, des commandes, des blocs logiques et de régulation, des algorithmes dessinés et une inspection des canaux qui les relient |
| brancher du réel | MQTT, HTTP, Modbus, port série, MIDI, manettes, entrées et sorties audio |
| programmer | des scripts Python qui dessinent et calculent dans les diapos |
| organiser un projet | des diagrammes de Gantt et des tableaux kanban partageant les mêmes tâches |
| faire participer | des formulaires, des quiz, des sondages et des votes en direct |
| diffuser | un fichier `.evo` unique, des exports PDF, images et vidéo, et un exposé enregistré qui se rejoue seul |

![De l'exposé entier à une diapo, puis à l'un de ses éléments](images/navigation.gif)

Cinq [tutoriels](TUTORIALS.fr.md) construisent pas à pas des tableaux de bord, des simulations et des diapos connectées. Les scripts Python ont leur propre [tutoriel](SCRIPT-TUTORIAL.fr.md) et leur [référence](PYTHON-API.fr.md).

## Sommaire

1. [Bien démarrer](#1-bien-démarrer)
2. [Se repérer](#2-se-repérer)
3. [Présenter](#3-présenter)
4. [Créer des diapos](#4-créer-des-diapos)
5. [Régler la présentation](#5-régler-la-présentation)
6. [Les widgets](#6-les-widgets)
7. [Formes et dessins](#7-formes-et-dessins)
8. [Des diapos interactives](#8-des-diapos-interactives)
9. [Liens et infobulles](#9-liens-et-infobulles)
10. [Orthographe et grammaire](#10-orthographe-et-grammaire)
11. [Historique et versions](#11-historique-et-versions)
12. [Partager et exporter](#12-partager-et-exporter)
13. [Thèmes et préférences](#13-thèmes-et-préférences)
14. [Clavier et souris](#14-clavier-et-souris)
15. [Travailler avec un assistant](#15-travailler-avec-un-assistant)

## Manuels par domaine

- [Simulation et logique](domains/simulation.fr.md)
- [Audio et MIDI](domains/audio.fr.md)
- [Instrumentation et données](domains/instrumentation.fr.md)
- [Édition](domains/edition.fr.md)

## 1. Bien démarrer

Lancez `Evisto-<version>-setup.exe`, ou décompressez l'archive portable et ouvrez `evisto.exe`. La première fois, Evisto vous demande votre langue, propose d'ouvrir vos fichiers `.evo` d'un double-clic et vérifie si Python 3.12 ou plus récent est installé. Python anime les diapos interactives et le correcteur grammatical avancé ; un bouton vous mène à python.org si besoin.

La visite guidée **Aide > Exemples > welcome** présente l'ensemble des fonctions. Le même menu propose d'autres exemples. Chacun a son **guide** : un bouton sur sa première diapo l'ouvre dans une fenêtre, avec des images, ce qu'il faut essayer et, pour les scripts, leur fonctionnement.

| Exemple | Contenu |
|---|---|
| `timeline`, `roadmap`, `cheatsheet`, `trip` | les différentes mises en page |
| `survey` | un formulaire construit à la souris, sans Python |
| `blocks` | les blocs de signal sur des courbes : limites, analyse et contacts |
| `instruments` | cadrans, afficheurs et LED pilotés par un formulaire ou un script |
| `home` | capteurs et lampe d'une maison, par MQTT |
| `tutorials` | le résultat de chaque [tutoriel](TUTORIALS.fr.md) |
| `plant` | une station de pompage simulée, puis raccordée à un automate Modbus |
| `lab` | pendule, ressort, traceur de fonction, figures de Lissajous et mécanismes |
| `studio` | clavier de piano, table de mixage et clavier MIDI |
| `project` | une réunion de lancement : diagramme de Gantt, tableau kanban, horloge, risques qui apparaissent un par un et compte à rebours |
| `network` | la mise en page en étoiles : quatre centres, chacun avec ses diapos autour, et des liens entre elles |
| `nested` | la mise en page imbriquée : des idées dans des idées, un zoom dans chacune |
| `planets` | la mise en page en spirale, avec des diapos de tailles différentes et une couchée sur le côté |
| `orchestra` | la mise en page en arbre |
| `shapes` | formes, connecteurs, dessin à main levée, SVG et DXF |
| `data` | des tableaux et des graphiques, tirés de fichiers CSV ou saisis dans la présentation |
| `forms` | un devis, un quiz noté, un budget, un questionnaire et ses résultats |
| `interactive` | géométrie, physique, fractales et deux jeux |
| `signals` | deux générateurs de fonctions, un multiplexeur et un oscilloscope |
| `heating` | le chauffage d'une pièce, un bloc par diapo |
| `japanese` | les quatre saisons du Japon, en japonais : dessins animés, graphique et quiz de lecture |
| `python-examples` | des scripts courts pour apprendre |

Pour commencer votre propre exposé, choisissez **Fichier > Nouvelle présentation...** (**Ctrl+N**). La fenêtre montre chaque choix en image : un **Modèle**, vide ou prêt à l'emploi, puis sa **Mise en page**, la **Forme des diapos** et le **Thème de couleurs** ; **=** conserve le réglage du modèle. Le **Résultat**, à droite, donne un aperçu de la présentation avant de cliquer sur **Créer**. Remplacez ensuite les textes par les vôtres :

| Modèle | Contenu |
|---|---|
| **Exposé**, **Sections**, **Chronologie**, **Fiches** | un plan simple pour chaque mise en page |
| **Pitch** | problème, solution, marché, chiffres clés, équipe, besoins |
| **Projet** | objectifs, calendrier, budget en direct, risques, prochaines étapes |
| **Rapport d'activité** | chiffres clés, graphique qui suit son tableau, temps forts |
| **Réunion** | ordre du jour, décisions, et une liste d'actions qui compte ce qui est fait |
| **Leçon** | objectifs, idée, exemple, exercice et quiz |
| **Quiz** | vos questions, le score et un mot d'encouragement |
| **Analyse SWOT** | forces, faiblesses, opportunités, menaces |
| **Planning Gantt** | le plan des semaines, une diapo par phase, les jalons, les risques, les prochaines étapes |
| **Tableau kanban** | le tableau de l'équipe, les règles, ce qui bloque, ce qui est fait, les prochaines étapes |
| **Carte d'idées** | une idée et six branches qui restent reliées quand vous les déplacez |

![Pitch, projet, rapport, réunion, leçon et carte d'idées](images/templates.png)

## 2. Se repérer

- **La barre d'icônes** : nouveau, ouvrir, enregistrer, annuler, rétablir, mode création, vue d'ensemble, étape précédente et suivante, zoom, écran présentateur, enregistrement, thème, journal et préférences. Passez la souris sur une icône pour voir son raccourci.
- **La vue** : votre présentation, au centre de la fenêtre.
- **Le panneau de création**, à gauche : la liste des diapos, puis les widgets de la diapo en cours. **Ctrl+E** l'affiche ou le masque.
- **Les propriétés**, à droite : les réglages de ce qui est sélectionné, que ce soit un widget, une diapo ou toute la présentation. **F4** les affiche ou les masque. La flèche en haut du panneau le détache dans une fenêtre.
- **Le journal** : les messages d'Evisto et de vos scripts. **Ctrl+L** l'ouvre.
- **L'inspecteur des canaux** (**Ctrl+I**) : valeurs en direct, courbes et réglages des canaux ; voir [L'inspecteur des canaux](#linspecteur-des-canaux).

![Le mode création : diapos et widgets à gauche, propriétés à droite](images/editor-medium.png)

### L'inspecteur des canaux

Un **canal** est une valeur nommée que des widgets écrivent et que d'autres lisent.

```
 curseur ──┐                                             ┌── cadran
 capteur ──┼──►  arbitrage  ──►  cadence et seuil  ──►  canal ──┼── courbe
 script  ──┘                                             └── condition
```

**Ctrl+I** ouvre l'inspecteur dans un onglet à côté du journal, en création comme en présentation (il est masqué au démarrage de celle-ci). Tirez son bord supérieur pour le redimensionner.

#### Liste des canaux

Chaque ligne donne la valeur, le type, l'unité, les widgets qui écrivent et lisent le canal, et son **État** : valeur hors type, aucune source, plusieurs sources, emploi à la fois comme nombre et comme audio ou MIDI, boucle de blocs sans mémoire. **Problèmes seulement** ne garde que ces cas. Un double clic montre le widget du canal ; un clic affiche ses derniers changements et ses réglages.

| Réglage | Effet |
|---|---|
| **Forcer** | le canal garde la valeur saisie jusqu'à ce que vous le libériez |
| **initiale** | valeur prise à l'ouverture et à chaque redémarrage ; la flèche ronde y revient tout de suite |
| Crayon | renomme le canal dans les widgets, conditions, textes, algorithmes et noms entre guillemets des scripts |

Les boutons du haut mettent la simulation en pause, l'avancent pas à pas, changent sa vitesse et remettent les valeurs initiales.

#### Plusieurs sources

**Arbitrage** choisit la valeur du canal : dernier écrit, priorité, minimum, maximum ou somme. **Sources** liste qui écrit quoi et règle l'ordre de priorité. Chaque source garde sa dernière valeur ; le retour à la valeur initiale les oublie.

```
 pompe A : 30 ──┐     dernier écrit → la plus récente
                ├──►  minimum → 30    maximum → 50    somme → 80
 pompe B : 50 ──┘     priorité → la première source de la liste
```

#### Cadence et seuil

**Cadence max** limite le nombre de changements par seconde : la dernière valeur est publiée dès que le délai est passé. **Seuil** ignore les variations plus petites d'un nombre. 0 : aucune limite.

```
 seuil 1 :   20,0   20,3   20,8   21,2
 canal   :   20,0   20,0   20,0   21,2
```

#### Courbes

Cochez **Tracer** sur des canaux puis passez à **Courbes** (dix dernières minutes).

| Commande | Effet |
|---|---|
| Pause | zoom, déplacement, deux curseurs de mesure |
| Export | échantillons en CSV |
| **Échelles** | gain et décalage d'une voie, à l'affichage seulement |
| **Déclenchement** | cale la vue sur un front montant ou descendant au niveau de la ligne jaune, à tirer à la souris |
| **Unique** | pause à la première capture |

## 3. Présenter

Appuyez sur **F5** pour présenter en plein écran depuis le début, ou sur **Maj+F5** pour partir de l'endroit où vous êtes. **F5** vous ramène à la fenêtre ; **Échap** reste aux widgets. **F11** montre le widget en cours seul, aussi grand que l'écran le permet, et F11 à nouveau rend la diapo.

Deux réglages des propriétés de la présentation agissent au lancement. Avec **Démarrage automatique**, l'exposé commence dès que la présentation est ouverte, après la demande d'autorisation des scripts s'il y en a une. Avec **Script en plein écran**, un exposé qui ne contient qu'un seul widget script commence sur ce widget, comme avec **F11**. Dans les deux cas, **F5** revient à la fenêtre.

Les flèches font l'essentiel du travail. **→** passe à l'étape suivante : une diapo, puis chacun de ses widgets, puis la diapo d'après. **←** revient en arrière. Une télécommande fonctionne de la même façon. **Alt+→** passe aussi à l'étape suivante, mais sans zoomer : les widgets apparaissent l'un après l'autre et toute la diapo reste en vue ; **←** les retire de la même façon. Pour obtenir cela avec **→** ou une télécommande, cochez **Étapes sans zoom** dans les propriétés de la diapo ; **↑** zoome alors sur le widget en cours. Le PDF et les images PNG montrent eux aussi la diapo entière.

Vous êtes pressé ? **Espace** passe directement à la diapo suivante, et **Ctrl+Espace** à la précédente.

À tout moment, vous pouvez prendre du recul et montrer au public où il en est :

| Pour... | Faites ceci |
|---|---|
| montrer tout l'exposé | appuyez sur **Origine** ou **C**, ou cliquez en dehors des diapos |
| vous rapprocher ou vous éloigner d'un niveau | appuyez sur **↑** ou **↓** |
| zoomer librement | tournez la molette |
| déplacer la vue | glissez avec le bouton droit |
| aller droit à une diapo ou à un widget | cliquez dessus |
| ouvrir le lien d'un widget | **Alt+clic** |

Le widget en cours ressort pendant que le reste s'estompe. Le texte reste net quel que soit le zoom : glissez une note dans un coin et dévoilez-la quand la question se pose.

### Dessiner sur les diapos

Pendant l'exposé, appuyez sur **P** pour le stylo, **H** pour le surligneur ou **E** pour la gomme, et dessinez sur les diapos à la souris. Une petite barre en bas de l'écran permet de choisir la couleur et l'épaisseur, d'annuler le dernier trait (**Ctrl+Z**), de tout effacer ou de fermer l'outil. Tant qu'un outil est actif, un clic ne fait pas avancer l'exposé ; les flèches, si. **Échap** range d'abord l'outil, et un second appui quitte l'exposé.

![Un titre surligné et une diapo entourée, avec la barre des annotations](images/annotations.png)

Les traits suivent les diapos quand la vue se déplace, et le public les voit. Ils ne sont pas enregistrés avec la présentation, sauf si vous appuyez sur **Garder** : ils deviennent alors des formes libres sur les diapos où ils commencent. La gomme efface un trait entier quand elle passe dessus. L'écran présentateur a aussi un bouton **Stylo**. Quand un exposé est enregistré, les traits le sont avec lui : la relecture et la vidéo les redessinent aux mêmes moments, et les effacent quand vous l'avez fait.

### L'écran présentateur

**Ctrl+P** ouvre une seconde fenêtre rien que pour vous, sur l'autre écran s'il y en a un. Elle affiche le temps écoulé, l'heure, l'étape en cours, la suivante et vos notes en grands caractères. Les touches utiles pendant l'exposé y sont rappelées ; le bouton **Raccourcis** les masque.

![L'écran présentateur](images/presenter.png)

### Commentaires de relecture

**Affichage > Ajouter un commentaire** (**Ctrl+Alt+M**) épingle une note sur la diapo en cours, signée de votre nom et datée. Faites glisser la bulle à l'endroit dont elle parle ; cliquez dessus pour lire le commentaire, répondre, le marquer **Réglé** ou le supprimer. **Affichage > Commentaires** les liste tous, diapo par diapo : un clic vous amène à l'un d'eux. Les commentaires sont enregistrés avec la présentation, donc qui l'ouvre peut les lire et y répondre, mais ils ne se voient qu'en mode création : jamais pendant un exposé, dans un PDF, les images ou une vidéo.

Son bouton **Disposition** choisit ce qu'il montre (chronomètre et heure, vue suivante, notes), la largeur de la vue actuelle et la taille des notes. Ces choix sont gardés dans les préférences.

### Répéter

**Affichage > Répéter l'exposé** (**Ctrl+F5**) lance l'exposé depuis le début et chronomètre chaque diapo. Quand vous le quittez, une fenêtre montre le temps de chaque diapo, les plus longues en rouge, et celui de tout l'exposé. Donnez à la présentation une **durée prévue** dans ses propriétés : la fenêtre dit combien de temps il reste ou combien il y a de trop, et l'écran présentateur l'affiche à côté du chronomètre. Les temps sont gardés avec la présentation. Pendant les exposés suivants, l'écran présentateur montre le temps passé sur la diapo en cours, celui de la répétition, et votre avance ou votre retard sur la répétition.

### Enregistrer un exposé

Enregistrez votre exposé une fois, avec votre voix si vous le souhaitez, et Evisto le refait tout seul : sur un stand, sur l'écran d'un hall, ou pour les absents.

![Un exposé enregistré qui se déroule tout seul, puis mis en pause](images/playback.gif)

1. Ouvrez **Affichage > Enregistrement...** (**Maj+F6**) et cliquez sur **Enregistrer**. La présentation démarre en plein écran.
2. Présentez comme d'habitude. Vos étapes, leur rythme, les mouvements de la vue et vos gestes dans les diapos interactives sont enregistrés.
3. Appuyez sur **F5** pour terminer, puis enregistrez la présentation : l'enregistrement est conservé avec elle.

**F6** lance la lecture. Pendant ce temps :

| Pour... | Faites ceci |
|---|---|
| mettre en pause ou reprendre | appuyez sur **Espace**, ou cliquez |
| passer à l'étape précédente ou suivante | appuyez sur **←** ou **→** |
| aller à un moment précis | mettez en pause, puis glissez le curseur de la barre |
| quitter | appuyez sur **Échap** |

Cochez **En boucle** pour recommencer à la fin, et **Montrer le pointeur** pour voir la souris bouger comme la vôtre.

Une étape dure trop longtemps ? La fenêtre **Enregistrement** liste toutes les étapes : tapez une autre **Durée**, et la suite de l'exposé se décale.

Pour **monter** l'enregistrement, ouvrez le bouton **...** d'une étape : **Couper cette étape**, **Commencer ici** ou **Finir après cette étape**. La suite est avancée et la narration reste calée sur ses étapes. **Annuler la coupe** reprend la dernière.

![Les étapes d'un enregistrement et leurs durées](images/recorder.png)

#### Ajouter votre voix

Dans la fenêtre **Enregistrement**, cochez **Enregistrer ma voix**, choisissez votre micro et dites quelques mots : la barre verte montre qu'il vous entend. Votre voix est alors enregistrée avec l'exposé, et l'accompagne à la lecture.

Vous préférez parler après coup ? Cliquez sur **Enregistrer la narration** : l'exposé enregistré se déroule et vous le commentez au fur et à mesure. **Espace** met les deux en pause, le temps de reprendre votre souffle, et **Échap** termine. La prise ne vous plaît pas ? Recommencez la narration, les étapes ne changent pas.

Vos paroles restent attachées à l'étape où vous les avez dites, même si vous changez sa durée. La narration est enregistrée avec la présentation.

#### En faire une vidéo

Transformez l'exposé enregistré en une vidéo que tout le monde peut regarder, sur un téléphone ou sur un site. Choisissez **Fichier > Exporter en vidéo...**, ou **Vidéo...** dans la fenêtre **Enregistrement**, puis une taille (jusqu'à 3840 x 2160), un nombre d'images par seconde et le nom du fichier.

![La vidéo en cours d'écriture, avec l'image et le temps restant](images/video.png)

Evisto rejoue l'exposé image par image et écrit un fichier MP4. Tout y est : les mouvements de la vue, les diapos interactives, les vidéos, les sons et votre voix. **Échap** annule.

#### Une vidéo verticale pour les réseaux sociaux

Cochez **Vidéo verticale (9:16)** pour obtenir une image faite pour les téléphones (1080 x 1920 par exemple), le format d'Instagram, de TikTok et de YouTube Shorts. C'est votre présentation telle quelle : aucune autre mise en page à construire.

- **Durées automatiques.** Sans enregistrement, chaque diapo reste le temps de lire son texte, et les éléments qui apparaissent l'un après l'autre se partagent ce temps. Avec un enregistrement, cochez **Durées automatiques** pour l'ignorer.
- **Musique.** **Choisir...** prend un fichier audio (MP3, WAV, M4A) qui joue sous la vidéo, en boucle jusqu'à la fin.
- **Marges de sécurité.** Les diapos restent à l'écart du haut, du bas et du bord droit, là où ces applications placent leur titre, leur légende et leurs boutons.

L'exemple `timeline` est livré avec un enregistrement : ouvrez-le et appuyez sur **F6**. Pendant la lecture, les formulaires se remplissent comme vous l'aviez fait, puis retrouvent leur contenu à la fin.

## 4. Créer des diapos

Appuyez sur **Ctrl+E** pour passer en mode création. Dans le panneau de gauche, ajoutez une diapo, puis garnissez-la de textes, d'images, de code, de formes, de dessins, de vidéos ou de scripts.

![Une forme que l'on déplace : les guides signalent les alignements](images/editing.gif)

### Partir d'un modèle

**Ajouter** ouvre une bibliothèque de diapos : titre, programme, liste, colonnes, comparaison, problème et solution, chiffres clés, citation, image et texte, étapes, frise chronologique, équipe, SWOT, tableau, actions, camembert, courbe, code, question de quiz, formulaire, à retenir, questions, et d'autres plus libres : documents éparpillés, kanban, photos instantanées, notes adhésives, carte mentale, pyramide, cycle, liste de contrôle, offres, matrice des priorités, cercles qui se recoupent, carte citation, diagramme de Gantt, tableau kanban avec étiquettes et responsables. Cliquez sur l'une d'elles, ou sur **Vide**, et elle se place après la diapo en cours. Les vignettes ont déjà la forme, la couleur et les styles de texte de votre présentation : ce que vous voyez est ce que vous obtenez.

![La bibliothèque : chaque modèle prend l'apparence de la présentation](images/library.png)

Ajoutez les vôtres : faites un clic droit sur une diapo et choisissez **Enregistrer comme modèle**. Elle est gardée avec ses images et proposée dans toutes vos présentations, sous **Mes modèles**. Un clic droit dessus permet de la supprimer. Si un modèle contient un script, Evisto vous le montre avant de l'exécuter, comme d'habitude.

### Reprendre une présentation PowerPoint ou Impress

**Fichier > Importer PowerPoint ou Impress...** (ou le dépôt d'un fichier `.pptx` ou `.odp` sur la fenêtre) transforme une présentation PowerPoint ou LibreOffice Impress en présentation Evisto : une diapo pour chaque diapo de l'original, avec ses textes (gras, italique, listes à puces, liens, tableaux), ses images, ses formes, ses traits, ses flèches et ses notes de l'orateur. Les diapos masquées restent masquées. Chaque page garde ses couleurs et ses proportions sur une diapo carrée, et l'exposé passe de diapo en diapo. Le résultat s'ouvre comme une nouvelle présentation, à côté du fichier d'origine et sous le même nom en `.evo` : enregistrez-la pour la garder. Les fichiers `samples/office/quarterly-review.pptx` et `quarterly-review.odp` permettent d'essayer.

### Sélectionner et déplacer

- **Cliquez** pour sélectionner, **double-cliquez** pour zoomer sur une diapo ou un widget.
- **Glissez** un widget pour le déplacer, ou tirez sur ses bords et ses coins pour le redimensionner. La poignée ronde au-dessus le fait tourner ; avec **Maj**, il tourne par pas de 15°.
- Des **guides** roses apparaissent quand le widget s'aligne sur un autre ou sur le centre de la diapo, et il s'y accroche. Maintenez **Ctrl** pour le déplacer librement.
- Double-cliquez sur un texte, du code ou une forme fermée, ou appuyez sur **Entrée**, pour **écrire directement sur la diapo**. Appuyez sur **Échap** quand vous avez fini.

### Travailler sur plusieurs widgets

Maintenez **Ctrl** ou **Maj** en cliquant pour ajouter des widgets à la sélection, ou glissez avec **Maj** pour les entourer. **Ctrl+A** sélectionne toute la diapo.

Vous pouvez alors les déplacer, les copier, les dupliquer ou les supprimer ensemble. **Ctrl+G** les groupe, pour les reprendre tous d'un seul clic, et **Ctrl+Maj+G** les sépare. Le menu du clic droit permet aussi de les aligner, de les espacer régulièrement et de choisir lesquels passent devant.

Dans les propriétés, la taille, l'angle et les réglages de **Comportement** que vous modifiez s'appliquent à tous les widgets sélectionnés. Les valeurs affichées sont celles de l'un d'eux.

**Copier le style** puis **Coller le style** (clic droit) donnent à d'autres widgets la transition, l'apparition et la mise en valeur d'un widget, et à ceux du même type ses couleurs et tailles. Une **Grille** (Préférences, onglet d'édition : son pas en unités de diapo) se dessine en mode création et attire les bords déplacés ; **Ctrl** déplace librement.

Des **guides** se posent par un clic droit sur la diapo (*Guide vertical ici*, *Guide horizontal ici*) ; on les déplace à la souris, les bords des widgets s'y accrochent, et un guide tiré hors de la diapo disparaît.

Avec plusieurs widgets sélectionnés, **Canaux : chercher** et **Remplacer par** renomment d'un coup les canaux qu'ils utilisent, partout dans la présentation ; sans texte à chercher, le remplacement devient un préfixe.

Un cadre entoure la sélection. Tirez un **coin** pour tout agrandir ou réduire en gardant les proportions, textes et contours compris. Tirez un **bord** pour étirer l'ensemble dans un sens, les textes gardant leur taille. La poignée ronde fait tout tourner autour du centre, par pas de 15° avec **Maj**. Les flèches entre widgets suivent, et les widgets verrouillés restent à leur place.

![Quatre widgets reliés, tournés ensemble](images/group.png)

### Afficher, masquer, verrouiller

Chaque diapo et chaque widget a deux réglages, dans ses propriétés, dans le menu du clic droit et dans les listes du panneau, où un œil et un cadenas apparaissent au passage de la souris :

- **Visible** : décochez-le pour garder quelque chose en réserve. L'élément reste visible en transparence pendant que vous travaillez, et disparaît de l'exposé et du PDF. C'est idéal pour une diapo de secours : les flèches la sautent, et le bouton d'un script peut toujours l'ouvrir.
- **Verrouillé** : cochez-le pour protéger ce qui est terminé. Vous pouvez encore le sélectionner et le copier, et un fond ou un logo reste en place pendant que vous travaillez autour. Verrouiller une diapo protège tout son contenu.

![La deuxième diapo est masquée, la forme sélectionnée est verrouillée](images/visible-locked.png)

**Les calques** regroupent des widgets dans toute la présentation : saisissez le même nom dans la propriété **Calque** de chacun. Au-dessus de la liste des widgets, chaque calque a son œil et son cadenas ; un calque masqué disparaît des diapos, de l'exposé et des exports, un calque verrouillé ne se modifie plus. Un clic sur son nom sélectionne ses widgets sur la diapo.

### Organiser les diapos

Glissez les vignettes pour changer l'ordre des diapos, et glissez les widgets dans leur liste pour changer l'ordre dans lequel ils sont montrés. Cet ordre détermine aussi ce qui passe au premier plan.

Chaque diapo a un titre, des notes pour l'écran présentateur et une transition. Décochez **Étape de l'exposé** pour un titre ou une décoration, et les flèches iront droit à l'essentiel.

Un **parcours** est un exposé plus court ou destiné à un autre public. Écrivez son nom dans **Parcours** sur chaque diapo qui en fait partie (plusieurs noms se séparent par des virgules), puis choisissez-le dans **Affichage > Parcours** avant de présenter : l'exposé ne montre que ces diapos. Exemple : le parcours `short` de `samples/trip`.

L'exposé s'arrête sur les widgets dans l'ordre de leur liste. Pour en changer sans toucher à l'ordre de dessin, utilisez les flèches de **Ordre des étapes** dans les propriétés de la diapo ; **Ordre de la liste** y revient. Exemple : la diapo « Mood » de `samples/trip`.

**Affichage > Ligne de temps des apparitions** montre, étape par étape, les widgets de la diapo qui arrivent avec un effet. Glissez une barre pour retarder son apparition après l'étape, tirez son bout pour en régler la durée ; **Jouer**, ou le numéro d'une étape, la rejoue sur place.

## 5. Régler la présentation

Cliquez en dehors des diapos avec les propriétés ouvertes, ou choisissez **Édition > Propriétés de la présentation**.

**Thème de couleurs.** Toute une palette en un clic : Evisto, Nuit, Océan, Forêt, Coucher de soleil, Noir et blanc, Papier ou Clair. Les diapos, leur bordure, les titres, les textes et les accents des formes, graphiques et horloges prennent les couleurs du thème, et gardent leur sens : ce qui était bleu reste le premier accent, un texte reste lisible. Une couleur que vous avez choisie vous-même ne change pas.

**Reprendre d’une présentation...**, sous le thème, copie les couleurs et les styles d’une autre présentation : choisissez son dossier.

![Frise, feuille de route, aide-mémoire et placement libre](images/layouts.png)

**Étoiles.** Avec cette mise en page, la première diapo est un centre, et les diapos qui la suivent se placent autour d'elle, reliées par un trait. Cochez **Centre** sur une diapo pour commencer une autre étoile : les diapos suivantes, jusqu'au prochain centre, se rassemblent autour d'elle, et les centres sont reliés entre eux, comme un réseau. Les étoiles ne se chevauchent jamais et aucun trait ne traverse une diapo. La distance d'un centre à ses diapos est le rayon de la roue. L'ordre de l'exposé reste celui des diapos.

![Quatre étoiles reliées par leurs centres](images/network.png)

**Spirale.** La première diapo est au milieu et les suivantes s'enroulent autour, de plus en plus loin. Elle convient à un exposé qui part d'une idée et l'élargit.

**Arbre.** La première diapo est en haut, et le **Niveau** des autres dit où elles s'accrochent : une diapo de niveau 1 va sous la première, une diapo de niveau 2 sous la dernière diapo de niveau 1 qui la précède, et ainsi de suite, comme les titres d'un plan. Cochez **Pousser vers la droite** dans les propriétés de la présentation pour coucher l'arbre.

**Imbriquée.** Le même plan que l'arbre, mais chaque diapo se place à l'intérieur de celle dont elle dépend : les diapos de niveau 1 tournent dans la partie basse de la première, celles qui dépendent de l'une d'elles tournent à l'intérieur de celle-ci, et ainsi de suite. Passer d'une étape à la suivante fait entrer dans la diapo, puis ressortir. Laissez libre le haut d'une diapo pour son propre titre : les diapos qu'elle contient prennent le reste. L'exemple `nested` la montre.

![Les planètes en spirale, l'orchestre en arbre](images/spiral-tree.png)

**Vos propres liens.** En plus du trait qui suit la mise en page, vous pouvez relier deux diapos quelconques : une cause et son effet, deux idées qui se répondent, un retour au début. Faites un clic droit sur une diapo, choisissez **Relier à une autre diapo**, puis cliquez sur l'autre. Le trait passe derrière les diapos qu'il rencontre.

![Trois liens en tirets entre des diapos d'étoiles différentes](images/free-links.png)

Cliquez sur un lien pour régler sa courbure, sa couleur, son épaisseur, son style et ses pointes dans les propriétés de la diapo d'où il part. Il reste attaché quand vous changez l'ordre des diapos ou la mise en page. Le même panneau liste aussi les liens qui arrivent à une diapo, et un clic vous mène à l'autre bout.

**Placement d’une diapo.** Dans les propriétés d’emplacement, choisissez **Lié** (par défaut) pour suivre la mise en page de la présentation ou **Libre** pour déplacer la diapo à la souris, régler ses coordonnées X/Y, son échelle et son angle. Une diapo libre n’occupe aucune place dans la disposition automatique des autres diapos ; elle garde son ordre de présentation et ses liens. Par exemple, placez une diapo de synthèse au centre d’un cercle de chapitres. Dans une présentation en mise en page libre, ce réglage est sans effet. Une diapo libre a aussi sa **Largeur** et sa **Hauteur** (par exemple 2133 × 1200 pour du 16:9) ; d'une autre taille que les autres, elle est rectangulaire même si les diapos sont des disques.

**Taille et angle d'une diapo.** Quelle que soit la mise en page, les propriétés d'une diapo contiennent son **Échelle** et son **Angle**. À 200 %, la diapo est deux fois plus grande dans la vue d'ensemble, avec tout ce qu'elle porte, et ses voisines lui font de la place. La vue tourne et zoome pour rejoindre chaque diapo : le public la voit toujours droite et en grand, et c'est le mouvement entre les deux qu'il remarque.

| Réglage | Son rôle |
|---|---|
| **Titre** | s'affiche au centre de la roue et dans la barre de titre |
| **Langue des textes** | celle des correcteurs d'orthographe et de grammaire |
| **Mise en page** | un carré ou un rectangle (par défaut), une roue, un chemin en S, une frise, une grille, un placement libre à la souris, des étoiles, une spirale, un arbre ou des diapos imbriquées |
| **Forme des diapos** | carrés (par défaut), disques, ou aucune : les widgets sont alors posés comme des papiers sur une table |
| **Couleurs, contour, numéros** | l'aspect des diapos |
| **Lien entre les diapos** | le trait qui les relie dans l'ordre ; les vôtres sont dans les propriétés de chaque diapo |
| **Image de fond** | reste immobile derrière l'exposé, avec une opacité réglable |
| **Voile, flou, agrandissement, ombre, cadre, halo** | la façon dont le widget en cours ressort |
| **Transition** | un vol de caméra, un fondu enchaîné, une page qui glisse, une carte qui se retourne ou un zoom à travers |
| **Rythme** | la façon dont le mouvement démarre et s'arrête |
| **Reprendre au début à la fin** | après la dernière étape, l'exposé revient à la première diapo |
| **Ensuite** | la présentation qui suit la dernière étape, comme le chapitre suivant ; `suite.evo#3` commence à sa troisième diapo |
| **Avant** | la présentation qui s'ouvre quand vous reculez avant la première diapo, à sa dernière diapo |

Une diapo ou un widget peut avoir sa propre transition ; sinon, c'est celle de la présentation qui s'applique.

**Construire une diapo pas à pas.** Donnez à un widget une **Apparition** dans ses propriétés : il reste caché jusqu'à ce que l'exposé l'atteigne, puis apparaît en fondu, monte par le bas, glisse par la gauche ou par la droite, grossit ou rebondit. Un widget qui n'est pas une étape de l'exposé, comme une image ou une flèche, vient avec l'étape qui le suit, ou avec sa diapo si aucune étape ne suit. En reculant, il disparaît de nouveau. Le PDF et les images PNG suivent : chaque étape montre ce qui est déjà apparu.

![Une carte qui se retourne, un zoom à travers la diapo, puis une page qui glisse](images/transitions.gif)

Avec **Carte qui se retourne**, l'image pivote et l'étape suivante apparaît au dos. Avec **Zoom à travers**, la vue plonge dans l'étape en cours et ressort sur la suivante. En revenant en arrière, le même mouvement se joue dans l'autre sens.

Le **Rythme** vaut pour toutes les transitions et pour les vols de caméra de l'exposé. Choisissez une courbe toute prête (régulier, accélère, ralentit, doux aux deux bouts, dépasse puis se pose) ou tirez les deux poignées pour dessiner la vôtre. Survolez la courbe : un point se déplace à ce rythme.

### Mettre un widget en valeur

Quand l'exposé arrive sur un widget, le reste s'estompe et le widget se détache sur une carte. Dans les propriétés de la présentation, dosez les effets à votre goût : un **voile** assombrit le reste, le **flou** l'estompe, l'**agrandissement** rapproche un peu le widget, et une **ombre**, un **cadre** ou un **halo** le souligne.

![Un paragraphe devant une diapo floue](images/highlight.png)

Pour donner à un widget son propre effet, cochez **Effet personnalisé** dans ses propriétés. Les mêmes réglages y apparaissent, à partir de ceux de la présentation : un cadre rouge autour d'un avertissement, un flou marqué derrière un chiffre clé.

### Soigner l'entrée

Les premières secondes donnent le ton. Dans les propriétés de la présentation, choisissez une **Ouverture** et appuyez sur **F5** : tout l'exposé arrive à l'écran en mouvement.

![Une roue qui ralentit, des diapos qui suivent leur chemin, des papiers distribués sur une table, des diapos qui tombent en place](images/openings.gif)

| Ouverture | Effet |
|---|---|
| **Adaptée à la mise en page** | l'effet qui va le mieux avec votre mise en page, quelle qu'elle soit |
| **Zoom arrière** | le titre en gros plan, puis tout l'exposé à mesure que la vue recule |
| **Un point qui grandit** | un point lointain qui devient la présentation |
| **Tourne et ralentit** | les diapos tournent, puis s'arrêtent à leur place |
| **Arrive par la gauche** | les diapos glissent sous le titre |
| **Diapo après diapo** | chaque diapo apparaît à son tour |
| **Diapos distribuées** | les diapos partent du milieu l'une après l'autre, comme des cartes |
| **Suit le chemin** | les diapos entrent à la file et suivent leur chemin, parfait avec un chemin en S |
| **Se déploie depuis le centre** | l'exposé s'ouvre comme une fleur |
| **Tombe en place** | les diapos tombent du haut et rebondissent légèrement |
| **Se rassemble de tous côtés** | les diapos accourent de tous les bords de l'écran |
| **Survole les diapos** | un passage rapide au-dessus de chaque diapo, puis tout l'exposé |

Réglez sa durée (un survol de nombreuses diapos mérite 8 à 10 secondes), et cliquez sur **Aperçu** pour la voir sans quitter le mode création. Pressé ? Appuyez sur **→** : l'ouverture laisse la place à la première diapo.

## 6. Les widgets

### La bibliothèque de widgets

**+ Widget**, dans le panneau de création, ouvre la bibliothèque : tous les widgets de la liste qui suit (PDF, vidéo, objet, caméra, script, formulaire, vote, horloge, présentation, miniature, données, QR code...) s'y trouvent, avec un aperçu, une description et une recherche. Double-cliquez sur un widget, ou utilisez **Ajouter à la diapo**. Les panneaux se redimensionnent en glissant leurs séparateurs, et le bouton en haut à droite agrandit ou réduit la fenêtre.

L'étoile sous l'aperçu range un widget dans **Favoris** ; **Récents** garde les derniers ajoutés.

- **Evisto** : les widgets intégrés, rangés en *Contenu*, *Médias*, *Interactif* et *Données*, puis par type pour bâtir un tableau de bord ou une simulation pièce par pièce : *Instruments* (chaque type à part : cadran, afficheur, thermomètre...), *Commandes* (interrupteur, bouton poussoir, curseur, bouton rotatif, sélecteur), *Simulation* (chaque bloc de calcul, roues dentées, physique) et *Entrées / sorties* (connexions à de vrais appareils). Chacun montre sa petite image dans la liste.
- **Exemples** : des widgets livrés sous forme de fichiers `.evw`, à utiliser tels quels ou comme point de départ :
  - *Quiz*, *Traceur de fonctions*, *Tirage au sort*, et *Roue et boutons*, une roue pilotée par trois formes de la diapo ;
  - *Débit SNMP d'un port*, *Occupation des disques* et *Ping de machines*, pour les réseaux. Ils démarrent en **simulation**, pour montrer quelque chose sans réseau : décochez **Simulate** (les scripts sont en anglais), puis saisissez l'adresse, la communauté SNMP ou les machines à tester.
- **Importés** : vos fichiers `.evw`. **Importer un fichier...** les range dans la bibliothèque, et le clic droit permet de les supprimer.

Un fichier de widget montre son image, son nom et sa description dans la langue de l'interface, et son auteur. **Mode d'emploi** ouvre ses explications. Avant d'ajouter un widget qui contient des scripts, dépliez **Code des scripts** : Evisto montre ce que chaque script atteint (réseau, fichiers, autres programmes) et ses lignes numérotées, comme à l'ouverture d'une présentation.

Un widget ajouté depuis un fichier garde son mode d'emploi : sélectionnez-le, le bouton **Mode d'emploi** est dans ses propriétés.

#### Créer son propre widget

Sélectionnez les widgets qui le composent (un script, et les formes qui le pilotent par exemple), puis **Exporter comme widget...** dans la bibliothèque, ou **Édition > Exporter la sélection en fichier de widget...**. Une fenêtre demande :

- son **nom**, une **description** et un **mode d'emploi** en Markdown, pour chaque langue tour à tour : choisissez la langue en haut, écrivez, puis passez à une autre. Toutes les langues écrites voyagent dans le fichier, qui se partage ensuite sans dépendre des traductions d'Evisto. Un ✓ marque les langues déjà écrites. Le commentaire en tête d'un script fournit un premier jet du mode d'emploi ;
- son **auteur** et sa **version** ;
- son image, prise sur la diapo telle que le widget apparaît maintenant. **Recapturer** la reprend, **Choisir une image...** en utilise une à vous.

**Garder dans ma bibliothèque** l'écrit parmi vos widgets ; **Enregistrer sous...** écrit le fichier où vous voulez, pour le partager.

### Texte

Le texte s'écrit en Markdown : `# Titre`, `**gras**`, `*italique*`, `` `code` ``, listes avec `-` ou `1.`, citations avec `>`, tableaux avec `|`, liens avec `[texte](adresse)`.

![Du Markdown sur une diapo](images/markdown.png)

**Insérer une image...** place une image dans le texte, qui s'écoule autour. Choisissez son côté avec `align="left"` ou `align="right"`, et sa largeur en pixels ou en pourcentage.

**Les formules** s'écrivent comme en LaTeX entre deux `$$`, sur leur ligne : `$$ x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a} $$`. Fractions `\frac{a}{b}`, racines `\sqrt{x}`, exposants `x^2`, indices `a_n`, lettres grecques (`\pi`, `\Omega`) et les signes `\sum \int \le \ge \pm \to \times`. Entre deux `$` simples, la formule prend place dans la phrase : `l'énergie $E = mc^2$`.

Les **styles** gardent votre exposé homogène. Donnez à un texte le style *Titre*, *Corps* ou *Note*, ou créez les vôtres. Changez la police, la taille ou la couleur d'un texte, et tous ceux du même style suivent.

Les formes, instruments, commandes, blocs et codes ont aussi leurs styles : **Nouveau style**, dans les propriétés, retient leurs couleurs et leurs tailles. Choisissez ce style sur d’autres widgets du même type ; modifier l’un d’eux les met tous à jour.

### Image

Les images PNG, JPEG, BMP, GIF et TGA sont copiées dans la présentation. Vous pouvez les recadrer (**Recadrer…** dans les propriétés : tirez les bords, l'intérieur ou un nouveau rectangle), leur donner un **Masque** (ellipse, coins arrondis, hexagone, étoile, bord fondu) et une **Opacité**, les faire tourner, ou déplacer leurs quatre coins pour les mettre en perspective. Donnez une **couleur de fond** à une image transparente, ou laissez la diapo apparaître derrière.

**+ PDF** (ou un fichier `.pdf` déposé sur la fenêtre) place dans la diapo une page d'un fichier PDF, sous forme d'image. Le fichier est copié dans la présentation ; la page se choisit dans les propriétés du widget (**Page du PDF**), et plusieurs widgets sur une diapo montrent plusieurs pages. Le fichier `samples/office/quarterly-review.pdf` permet d'essayer.

### Code

Choisissez le langage et Evisto colore le code : C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell ou SQL.

![Du code sur une diapo](images/code.png)

### Vidéo et son

Ajoutez une vidéo ou un son : il démarre tout seul quand vient son étape, et se met en pause quand vous avancez. Cliquez dessus pour l'arrêter ou le relancer. Vous pouvez aussi régler son volume et le faire tourner en boucle. Evisto lit les formats pris en charge par Windows, dont MP4, MOV, WebM, MP3, WAV et FLAC.

### QR code

Faites ouvrir une page au public sur son propre téléphone : **+ QR code** transforme une adresse, ou n'importe quel texte, en un code à scanner. Saisissez l'adresse dans les propriétés : Evisto dessine le code aussitôt, net à tous les zooms. Choisissez ses couleurs, et sa **tolérance** si vous voulez poser un logo dessus : jusqu'à 30 % du code peut être caché. Un nom entre doubles accolades fonctionne ici aussi : le code peut donc suivre la réponse à un formulaire (`https://example.com/{{choix}}`).

![Un QR code, et l'image d'une caméra avec ses boutons](images/qr-camera.png)

### Vote du public

Posez une question à la salle et regardez les réponses arriver : **+ Vote** place une question, ses réponses et le QR code d'une page. Pendant l'exposé, le public scanne le code avec son téléphone et touche une réponse ; les barres grandissent sur la diapo à mesure que les réponses arrivent. Chaque téléphone répond une fois par question, et la page montre toujours la question de la diapo que vous présentez.

Tout reste dans la salle : la page est servie par Evisto lui-même sur votre réseau local, sans compte ni connexion à Internet. Les téléphones doivent être sur le même Wi-Fi que l'ordinateur. La première fois, Windows peut demander si Evisto a le droit d'utiliser le réseau : autorisez-le sur les réseaux privés. Le port de la page se règle dans les préférences ; s'il est pris par un autre programme, Evisto prend l'un des suivants, et le QR code suit.

Écrivez une réponse par ligne dans les propriétés. Cochez **Cacher les résultats** pour que les premières réponses n'influencent pas les autres : seul leur nombre s'affiche. Les réponses sont enregistrées avec la présentation ; **Effacez les réponses** avant l'exposé suivant.

![Un vote du public : les réponses en barres, et le code à scanner](images/poll.png)

### Horloge, compte à rebours et chronomètre

**+ Horloge** pose l'heure du moment, sur un cadran ou en chiffres, ou bien un **compte à rebours** ou un **chronomètre**. Le compte à rebours et le chronomètre démarrent quand l'exposé atteint leur diapo, et repartent à chaque retour : donnez cinq minutes à un exercice, ou chronométrez une démonstration. L'anneau du compte à rebours se vide avec le temps, et ses chiffres clignotent une fois le temps écoulé. Choisissez les couleurs, l'accent de la trotteuse et de l'anneau, et un fond.

![Un cadran, l'heure en chiffres, un compte à rebours et un chronomètre](images/clocks.png)

### Caméra

**+ Caméra** place une image en direct dans la diapo : votre visage dans un coin, une expérience sous l'objectif, un objet que vous tournez entre vos mains. Donnez-lui la forme d'un rectangle aux coins arrondis ou d'un disque, zoomez, ajoutez une bordure.

La caméra vous attend : appuyez sur **Activer la caméra**, sur l'image elle-même. Passez la souris sur l'image pour retrouver le bouton qui la désactive et, à côté, le bouton **Miroir** : le miroir convient à votre visage, retirez-le pour montrer un texte. La caméra s'arrête aussi quand vous quittez sa diapo, et repart à votre retour. Rien n'est enregistré : l'image n'apparaît ni dans le fichier, ni dans ce que vous exportez.

Si vous avez plusieurs caméras, choisissez-en une dans les propriétés, ou celle de toutes vos présentations dans les préférences. La préférence **Allumer la caméra avec sa diapo** vous épargne le clic.

### Formulaire

Un **formulaire** recueille des réponses sans écrire de code. Ajoutez-en un avec **+ Formulaire**, puis construisez-le dans ses propriétés : **Ajoutez** un champ, choisissez son type (texte, nombre, choix, case à cocher, curseur, bouton ou bouton de copie), donnez-lui un nom et une étiquette, et réglez sa première valeur, sa plage ou ses choix. Les flèches déplacent les champs.

![Un formulaire avec ses champs, et la diapo qui montre les réponses](images/form.png)

Chaque champ garde sa valeur sous son nom. Écrivez ce nom entre doubles accolades dans n'importe quel texte (`{{nom}}`), servez-vous-en dans une condition **Visible** (`news`, `rating >= 8`), ou lisez-le dans un script avec `ui.data["nom"]`. Un bouton ajoute 1 à son nom à chaque appui. Un **bouton de copie** met toutes les réponses dans le presse-papiers, prêtes à coller dans un message ou un tableur. L'exemple `survey` montre le tout.

### Instruments

Les courbes, l'oscilloscope XY, le journal d'alarmes et les programmes visuels continuent de fonctionner quand une autre diapo est affichée.

**+ Instrument** (dans la bibliothèque, *Instruments*) pose un instrument de mesure dessiné par Evisto, net à tous les zooms. Choisissez son **Type** :

| Type | Montre |
|---|---|
| Cadran à aiguille | une vitesse, une pression : échelle graduée, aiguille, valeur dessous |
| Afficheur numérique | les chiffres seuls, en grand, avec leur unité |
| Thermomètre | un tube qui se remplit, avec son échelle |
| Bargraphe | une barre, couchée dans un cadre large, debout dans un cadre haut |
| Jauge circulaire | un arc qui se remplit autour de la valeur |
| LED | un voyant, allumé ou non |
| Multimètre | un boîtier, un écran avec les chiffres et un petit bargraphe |
| Galvanomètre | un cadran clair, une aiguille sur une échelle de 100 degrés et l'unité en grand, comme un voltmètre ou un ampèremètre |
| Cuve | un récipient dont le liquide monte avec la valeur |
| Enregistreur | les 30 dernières secondes en courbe |
| Boussole | une direction sur un tour complet, le nord en haut (de 0 à 360 par défaut) |
| Vumètre | une rangée de segments, verts, puis orange et rouges dans les zones ; avec un **Bus audio**, la crête du son, de -60 à 0 dB |
| 7 segments | les chiffres d'un afficheur sept segments, les segments éteints visibles en transparence |
| Oscilloscope XY | un spot à l'endroit donné par le **Canal X** en largeur et le **Canal Y** en hauteur, sa traînée s'effaçant derrière lui : figures de Lissajous, trajectoires |
| Feu tricolore | rouge dans la zone d'alarme, orange dans celle d'avertissement, sinon vert ; sans zones, 0 vert, 1 orange, 2 rouge |
| Tuyau | du liquide qui y coule aussi vite que la valeur, à l'envers sous 0 : les débits d'un synoptique |
| Pompe | une roue qui tourne aussi vite que la valeur |
| Vanne | ouverte selon la valeur entre le minimum et le maximum, rouge une fois fermée |
| Journal d'alarmes | l'heure de chaque passage de la valeur en zone d'alerte ou d'alarme ; les lignes clignotent jusqu'à ce que le canal d'**Acquittement** passe à 1, par exemple avec un bouton poussoir |
| Afficheur formaté | la valeur dans un texte : `{}` la valeur, `{x}` en hexadécimal, `{b}` en binaire, `{t}` des secondes en heure |
| Indicateur à positions | une liste de noms, celui dont le rang est la valeur est allumé (le premier vaut 0) |
| Table temps réel | une ligne par canal de la liste, avec sa valeur du moment, son unité et la couleur de sa zone |
| Analyseur audio | crête, RMS, témoin d'écrêtage et spectre du **Bus son** choisi (ou relié par un fil) ; le son doit atteindre un haut-parleur ou l'enregistreur |
| Oscilloscope audio | forme d'onde du **Bus son** sur 23 ms, calée sur un front montant ; **Multiplier par** fait le gain |
| Spectrogramme | spectre du **Bus son** au fil des six dernières secondes, de 40 Hz (en bas) à 16 kHz |
| Chronogramme | les canaux de la liste, une voie chacun, sur les quinze dernières secondes |
| Indicateur clé | le chiffre, son écart en % à l’**Objectif** (fixe ou lu dans un canal) et sa courbe des trente dernières secondes |
| Barres d'un tableau | une barre par nombre d'un canal tableau |

La bibliothèque propose aussi des instruments prêts à l'emploi, avec leur unité, leur échelle et leurs zones déjà réglées : voltmètre, ampèremètre, wattmètre, manomètre, compte-tours, compteur de vitesse, hygromètre, niveau de cuve, direction du vent et niveau sonore.

![Les sept instruments](images/instruments.png)

#### La valeur affichée : un canal

Un instrument montre la valeur d'un **canal** : un nom, comme `speed` ou `temperature`, saisi dans sa propriété **Canal**. Le même nom relie des widgets qui ne se connaissent pas :

- **une commande** (voir plus bas) : un interrupteur, un bouton rotatif, un curseur... qui écrit dans le canal ;
- **le champ d'un formulaire** : le champ `speed` d'un formulaire pilote tous les instruments dont le canal est `speed`, sans code ;
- **une valeur écrite par un script** dans `ui.shared` (ou `ui.data`) : `ui.shared["speed"] = 87` fait bouger l'aiguille (voir [la référence Python](PYTHON-API.fr.md)) ;
- plusieurs instruments peuvent lire le même canal, sur la même diapo ou sur d'autres.

Les constantes globales `on` et `true` valent 1, `off` et `false` valent 0. `pi`, `tau` (2π), `e` (nombre d’Euler) et `g` (9,80665 m/s²) sont aussi disponibles. Disponibles dans la liste des canaux, elles restent en lecture seule, y compris si une sortie porte leur nom. Pour les entrées logiques, zéro signifie faux et toute valeur non nulle signifie vrai.

Si plusieurs sorties écrivent dans un canal, la dernière écriture traitée par Evisto l’emporte, quelle que soit sa source. Un bloc ou un générateur qui écrit à chaque image peut donc remplacer une valeur écrite par une commande ou un script.

La flèche à côté du champ propose tous les canaux configurés dans les widgets de la présentation ou déclarés par `ui.register()`, même avant leur première valeur. La ligne en dessous indique la valeur actuelle. Sans canal, ou tant que le canal est vide, l'instrument affiche sa **Valeur fixe**, ce qui permet de mettre la diapo en page avant d'avoir les données. Une valeur `True` ou `False` compte pour 1 ou 0, et un texte qui se lit comme un nombre compte pour ce nombre.

![Des instruments pilotés par un script](images/instruments-script.png)

#### Échelle, chiffres et couleurs

- **Minimum** et **Maximum** : les bouts de l'échelle. Une valeur en dehors reste affichée en chiffres ; l'aiguille s'arrête au bout, et le multimètre affiche *OL*.
- **Décimales**, **Unité** et **Libellé** : l'écriture du nombre, et le nom de l'instrument.
- **Multiplier par** et **Puis ajouter** : la valeur du canal est convertie avant d'être affichée. `100` et `0` changent une fraction en pourcentage, `1.8` et `32` des Celsius en Fahrenheit, `0.001` affiche des milliers.
- **Alerte à partir de** et **Alarme à partir de** : à partir de ces valeurs l'échelle passe à l'orange, puis au rouge, et l'aiguille, la barre ou les chiffres prennent cette couleur. Une alarme plus basse que l'alerte surveille les valeurs qui baissent : une cuve qui se vide, une pression qui chute.
- Une LED s'allume quand sa valeur dépasse **Allumée au-dessus de** : 0,5 l'allume pour une case cochée ou une condition vraie. Choisissez sa **Couleur allumée** : rouge, verte, bleue...
- **Couleur** (textes et échelle), **Aiguille et barre**, et un **Fond**.

Les aiguilles et les barres se déplacent en douceur vers chaque nouvelle valeur.

L'exemple *Instruments* présente les principaux types, pilotés successivement par une valeur fixe, un formulaire et un script qui simule un moteur.

### Commandes

Les **commandes** (catégorie *Commandes* de la bibliothèque) se manipulent à la souris pendant l'exposé, par vous ou par le public. Chacune écrit sa valeur dans le **canal** indiqué dans ses propriétés, et tous les instruments, textes ou scripts qui utilisent ce canal la suivent.

| Type | Écrit |
|---|---|
| Interrupteur | 0 ou 1, à chaque clic |
| Bouton poussoir | 1 tant qu'il est enfoncé, puis 0 ; avec **Reste enfoncé**, alterne entre 1 et 0 à chaque clic |
| Curseur | un nombre entre **Minimum** et **Maximum**, par **Pas** (0 = toute valeur) ; vertical dans un cadre plus haut que large |
| Bouton rotatif | comme le curseur, sur trois quarts de tour |
| Sélecteur | le numéro de la position choisie parmi les **Positions** (un nom par ligne) : 0 pour la première |
| Pas à pas (− +) | un nombre diminué ou augmenté de son pas (1 par défaut) à chaque clic sur − ou + |
| Rangée de boutons | le numéro du bouton enfoncé parmi les **Positions**, côte à côte ou l'un sous l'autre |
| Arrêt d'urgence | 1 une fois enfoncé, jusqu'à ce qu'un second clic le déverrouille |
| Interrupteur à levier | 0 ou 1, levier en haut en position marche |
| Joystick | deux valeurs, **Canal X** en largeur et **Canal Y** en hauteur, entre le minimum et le maximum ; relâché, le manche revient au centre |
| Plage | deux poignées sur une même course : la valeur basse dans **Canal bas**, la haute dans **Canal haut** |
| Logarithmique | option du curseur, du bouton tournant et de la plage : la course suit les rapports (20, 200, 2000), pour un minimum supérieur à 0 |
| Pavé numérique | le nombre tapé, validé par **OK** ; **C** efface la saisie |
| Clavier de piano | la note tenue, en numéro MIDI (60 est le do du milieu), 0 une fois relâchée ; glissez sur les touches pour un glissando. **Note la plus grave** et **Note la plus aiguë** règlent son étendue |
| Table de mixage | un fader par canal listé dans **Tranches**, un par ligne, et un fader général qui écrit le canal de la commande ; chaque tranche a son propre fil |

La bibliothèque propose aussi des commandes prêtes à l'emploi : variateur, thermostat, fader de volume, mode de marche et consigne.

![Un pupitre de commande](images/controls.png)

- **Valeur au départ** : la valeur du canal avant toute manipulation.
- La valeur est gardée avec la présentation, comme les réponses d'un formulaire. Un script la lit avec `ui.data["nom"]`, un texte avec `{{nom}}`, une condition **Visible** avec `nom` ou `nom >= 50`.
- Une nouvelle commande reçoit automatiquement un nom de canal libre (`switch1`, `switch2`…). La flèche → ne s'y arrête pas pendant l'exposé.
- En mode création, un clic sélectionne la commande ; pour l'utiliser, quittez ce mode avec **Ctrl+E**.

La dernière diapo de l'exemple *Instruments* est un pupitre de commande construit de cette façon.

### Fils

En mode création, chaque commande affiche un point de sortie sur son bord droit, chaque instrument un point d'entrée sur son bord gauche, et un fil relie une commande à tous les instruments qui lisent son canal. Un formulaire offre une sortie par champ (sauf le bouton de copie). Un engrenage offre une sortie pour son angle et, s'il tourne seul, une entrée pour sa vitesse. Un widget Physique a un point pour chacun de ses canaux, et un pour sa remise à zéro.

![Des fils entre commandes et instruments](images/wires.png)

- **Brancher** : faites glisser la sortie d'une commande jusqu'à un instrument. L'instrument prend le canal de la commande ; si la commande n'en a pas, un nom lui est attribué.
- **Débrancher** : faites glisser l'entrée d'un instrument vers une zone vide. Pour déplacer le fil, relâchez-le sur un autre instrument.
- Le nom du canal s'affiche à côté de chaque sortie et des entrées qui n'ont pas de source dessinée, ainsi que des entrées des scripts.
- Le menu **Affichage > Fils de canaux** propose **Masqués**, **Permanents** et **Activité**. Le bouton de la barre d'icônes et `Ctrl+W` parcourent ces trois modes. Chaque canal garde sa couleur, y compris entre diapos. En mode Activité, un changement de valeur illumine ses fils, qui s'éteignent progressivement en 500 ms par défaut (réglable dans les préférences de création). Utilisez le mode Permanent pour raccorder des ports. En création, le mode est mémorisé dans les préférences. L'option **Fils pendant l'exposé** du projet détermine le mode initial. Pendant l'exposé, la commande change immédiatement le mode pour la session en cours.

En mode création, un double-clic sur un fil ajoute un point de passage, que l'on fait glisser pour guider le fil ; un double-clic sur ce point le retire. Les préférences choisissent la forme des fils (courbes, droits, à angles droits, autour des widgets) et affichent le nom des canaux dessus, et chaque diapo peut choisir autrement dans ses propriétés. **Autour des widgets** trace à angles droits un fil qui évite les widgets de la diapo ; un fil qui a des points de passage les suit. **Isoler ses fils**, dans l'inspecteur des canaux, estompe tous les autres.

Un **clic sur un fil** montre dans la fenêtre des propriétés celles de ce fil ; son affichage : comme la présentation, toujours affiché, à l'activité ou masqué. Un fil toujours affiché reste visible quand la présentation masque les autres ; un fil masqué reste en filigrane en mode création. **Animation des fils** (Préférences) fait courir des points de la source vers l'entrée tant que le canal change.

Un fil ne fait que représenter un canal : saisir le même nom de canal dans les propriétés de deux widgets les relie de la même façon.

### Blocs de calcul

Les **blocs** (catégorie *Simulation* de la bibliothèque) lisent des canaux et en calculent un nouveau à chaque image, sans code. Leurs entrées sont à gauche et leur sortie à droite, et se relient par des fils comme les commandes et les instruments. Une entrée sans canal utilise la valeur fixe indiquée à côté.

Le widget **Table de vérité** (catégorie Simulation) évalue une fonction logique combinatoire et surligne la combinaison des entrées courantes. Le mode Logique contient les huit portes, les demi-additionneur et additionneur complet, le multiplexeur, le démultiplexeur et le décodeur. Le mode Personnalisé accepte 1 à 6 entrées et 1 à 8 sorties ; cochez les bits de sortie dans la table des propriétés. Les entrées lisent les canaux et les sorties publient 0 ou 1. Voir l’exemple **logic**.

La catégorie **Logique** regroupe les portes, la table de vérité, le relais, les bascules, le registre à décalage et le compteur binaire. Les deux derniers ont 1 à 16 bits configurables, un canal par bit, une sortie numérique non signée N et une réinitialisation asynchrone R.

| Type | Entrées | Écrit |
|---|---|---|
| Générateur | EN (activation facultative) | une onde sinus, carrée, triangle, dent de scie ou au hasard : décalage + amplitude × l'onde, sur sa période ; 0 lorsqu’il est désactivé |
| Relais | Signal, Commande | transmet le Signal lorsque le contact est fermé, sinon 0 ; la Commande active la bobine à toute valeur non nulle (contact NO ou NF) |
| Seuil | A | 1 quand A dépasse le seuil, 0 quand il redescend ; l'hystérésis évite le clignotement |
| Porte logique | A, B | ET, OU, OU exclusif, NON, NAND, NOR, XNOR, BUF : 1 ou 0 (toute valeur non nulle compte pour vrai) |
| Bascule RS, D, JK, T | S/R ou D/CLK/R, J/K/CLK/R, T/CLK/R | RS mémorise de façon asynchrone avec R prioritaire. D, JK et T évoluent au front montant de CLK ; R réinitialise de façon asynchrone. Q et son complément sont des sorties par canaux. |
| Registre à décalage | D, CLK, R | Décale vers le bit de poids fort et mémorise D dans Q0 au front montant de CLK. |
| Compteur binaire | EN, CLK, R | Compte les fronts montants tant que EN est vrai, modulo 2 puissance le nombre de bits. |
| Opération | A, B | A + B, A − B, A × B, A ÷ B, min, max, \|A\| |
| Minuterie | A | retard (1 quand A est vrai depuis la durée), impulsion (1 pendant la durée après que A devient vrai), clignotant |
| Lissage | A | suit A lentement, selon sa constante de temps |
| Intégrateur | A, R | ajoute A × gain chaque seconde, entre ses limites ; R le remet à zéro |
| Compteur | A, R | le nombre de fois où A est devenu vrai ; R le remet à zéro |
| Régulateur PID | SP, PV | la commande qui amène la mesure PV à la consigne SP, entre ses limites (Kp, Ki, Kd) |
| Formule | A, B, C | tout calcul écrit dans **Formule** avec `a`, `b`, `c`, le temps `t`, l'image `dt` et sa dernière valeur `out` : `sqrt(a^2 + b^2)`, `a > 50 ? 1 : 0`, `out + a * dt` |
| Chronomètre | A, R | les secondes tant que A est actif, ou d'un appui sur A au suivant ; R le remet à 0 |
| Oscillateur pendulaire | L, D, R | l'angle en degrés d'un vrai pendule de longueur L (m) amorti par D, lâché de son **Angle de départ** ; R le relâche |
| Ressort | K, M, D | la position d'une masse M (kg) sur un ressort de raideur K (N/m) amorti par D, lâchée de sa **Position de départ** |
| Saturation | A | A gardé entre le minimum et le maximum |
| Zone morte | A | 0 tant que A reste dans la largeur autour de 0, puis A diminué de cette largeur |
| Rampe | A | rejoint A sans dépasser la pente, en unités par seconde |
| Dérivée | A | la variation de A par seconde |
| Moyenne glissante | A | la moyenne de A sur la durée |
| Valeur extrême | A, R | la plus haute ou la plus basse valeur de A ; R repart de A |
| Détecteur de front | A | 1 pendant un pas quand A monte, descend, ou les deux |
| Anti-rebond | A | A quand il est resté stable pendant la durée |
| Retard | A | A tel qu'il était une durée plus tôt ; 0 avant cela |
| Valeur efficace | A | la racine de la moyenne des carrés de A sur la durée (RMS) |
| Échantillonneur-bloqueur | A, T | la valeur de A au moment où T passe à 1, gardée jusqu'à la fois suivante |
| Multiplexeur | A, B, S | A tant que S vaut 0, sinon B |
| Interpolation | A | la valeur lue sur la courbe définie dans **Points** (paires `x:y`), en ligne droite d'un point à l'autre, constante au-delà |
| Fenêtre glissante | A | le maximum, le minimum ou l'écart de A sur la durée indiquée |
| Bruit | A | A plus un bruit aléatoire : uniforme dans l'**Amplitude**, ou gaussien d'écart type égal à elle |
| Tableau | A, B, C | un canal **tableau** : les dernières valeurs de A, prises à intervalle régulier, ou A, B et C côte à côte |
| Lecture de tableau | A, B | d'un tableau A : l'élément de rang B (le premier vaut 0), la taille, la somme, la moyenne, le minimum ou le maximum |
| Conversion | A | A dans une autre unité (°C, °F, K ; degrés, radians ; m/s, km/h ; bar, psi ; rapport, dB) ou arrondi au **Pas** |
| Qualité de canal | A | du canal A : sa qualité (0 valide, 1 ancien après la durée choisie, 2 absent, 3 simulé, c’est-à-dire forcé dans l’inspecteur des canaux), l’âge de sa dernière écriture ou son horodatage en secondes |
| Additionneur | A, B, CI | S : somme des mots ; CO : retenue |
| Comparateur de mots | A, B | GT, EQ, LT : A > B, A = B, A < B |
| Registre | D, CLK, R | Q : D mémorisé au front montant de CLK ; R remet à zéro |
| RAM | ADR, D, WE | Q : mot à l’adresse ADR ; D y est écrit au front montant de WE (256 mots) |
| ROM | ADR | Q : mot fixe à l’adresse ADR, pris dans le **Contenu initial** |
| UAL | A, B, OP | Q et C : OP 0 A+B, 1 A−B, 2 ET, 3 OU, 4 OU exclusif, 5 NON A, 6 décalage à gauche, 7 à droite |
| Quartz | EN | horloge : **Fréquence** (Hz) et **Rapport cyclique** ; limitée par le rythme de calcul |
| Compteur programmable | CLK, LOAD, P | Q compte de 0 à P ou de P à 0, affiché en octal, décimal ou hexadécimal ; TC à l’échéance |
| Machine à états | A, B, C, R | numéro de l’état ; **Transitions** `depuis>vers:condition` (A, B, C, `!A`, `3s`) ; R revient à 0 |
| Programmateur horaire | EN | 1 pendant les **Plages horaires** de l’heure locale (`08:00-12:00, 22:00-06:00`) |
| Fonction de transfert | U | H(s) donnée par les **Coefficients** `numérateur / dénominateur` (`1 / 1 2 1`), jusqu’à l’ordre 4 |
| Enveloppe ADSR | GATE | 0 à 1 ; **Enveloppe** `attaque déclin maintien relâchement` |
| Codeur | I0 à In | Q : numéro de l’entrée active la plus haute ; V : une entrée est active |
| Décodeur | A, EN | Q0 à Qn : seule la sortie numéro A est à 1 |
| Regroupement en bus | I0 à In | mot formé par les bits |
| Séparation d’un bus | A | un canal par bit (1 à 16) |

Trois instruments de la catégorie *Simulation* les accompagnent : **Pendule** et **Ressort et masse** représentent la sortie de ces blocs, et **Traceur de fonction** trace `y = f(x, a, b)` à partir de la formule saisie dans **y =**, avec a et b lus dans deux canaux. Un curseur relié à a ou b modifie la courbe en direct.

D’autres instruments de la même catégorie dessinent des mécanismes. Leurs dimensions se saisissent dans **Dimensions**, sous la forme `clé=valeur`.

| Instrument | Valeur lue | Dimensions | Bloc associé |
|---|---|---|---|
| **Bielle-manivelle** | angle de la manivelle, en degrés | `radius` (manivelle), `length` (bielle) | **Bielle-manivelle** : course X, de 0 à deux fois `radius`, et angle ROD de la bielle |
| **Came et poussoir** | angle de la came, en degrés | `base` (rayon de base), `lift`, `rise`, `dwell`, `fall` | **Came** : levée H |
| **Pignon-crémaillère** | position de la crémaillère, entre min et max | `radius` (pignon) | **Crémaillère** : position d’après les tours du pignon |
| **Poulies et courroie** | angle de la poulie menante, en degrés | `d1`, `d2` (diamètres) | **Courroie** : angle de la poulie menée et rapport |
| **Vis-écrou** | position de l’écrou, entre min et max | `pitch` (pas) | **Vis-écrou** : course d’après les tours de la vis |
| **Vérin** | sortie de la tige, entre min et max | aucune | **Vérin** : la tige sort tant que CMD est à 1 ; course X, fins de course S0 et S1 |

Le bloc et l’instrument reçoivent chacun leurs dimensions : saisissez les mêmes. L’angle peut venir d’un engrenage, qui écrit le sien dans un canal.

![Des blocs de calcul qui régulent une cuve](images/blocks.png)

- Dans **Comportement**, **Visible** et **Activé** lisent des canaux ou conditions indépendants, `on` par défaut. Le port EN du générateur correspond à **Activé**. Un bloc désactivé écrit 0, un engrenage s’arrête et les scripts, commandes et connexions sont suspendus.
- La visibilité de tous les blocs est pilotée par **Visible** ; les anciens réglages de visibilité spéciale sont récupérés automatiquement.
- Les valeurs des blocs sont recalculées à chaque ouverture de la présentation ; elles ne sont pas enregistrées. Un script les lit dans `ui.shared`.
- Les blocs sont calculés dans l'ordre de la liste des widgets ; une boucle (une sortie reliée à une entrée placée plus haut) a une image de retard.

L'exemple *Instruments* montre une cuve régulée par un PID, faite uniquement de blocs.

### Roues dentées

La **roue dentée** (catégorie *Simulation*) est une roue à denture droite au profil en développante de cercle ; son cadre correspond à son cercle de tête.

- **Dents**, **Angle de pression** (20° est la norme), **Creux**, et deux modifieurs des diamètres primitif et extérieur (un déport de denture) façonnent ses dents. **Rayons** ouvre des fenêtres d'allègement (0 pour un disque plein), **Alésage** règle le trou de l'axe.
- **Engrène avec** : *aucune*, et elle tourne seule à sa **Vitesse**, en tours par minute (négative : dans l'autre sens), ou à la vitesse lue dans un **Canal**, un bouton rotatif par exemple. Ou la sortie d'une autre roue : elle tourne alors en sens inverse, au rapport des dents, ses dents entre celles de l'autre, où qu'elle soit placée autour.
- Choisir la roue avec laquelle elle engrène la place contre celle-ci, au même module et à la distance de leurs cercles primitifs ; **Placer contre elle** le refait après un changement de dents.
- **Sortie** : son angle, en degrés, écrit dans un canal ; une autre roue engrène avec elle par ce nom, un instrument peut l'afficher.

![Un train d'engrenages](images/gears.png)

La bibliothèque la propose prête à l'emploi : **Train d'engrenages**, à côté de **Pupitre de commande** et de **Cuve régulée par PID**.

### Physique

Le widget **Physique** (catégorie *Simulation*) est une scène de corps qui tombent, se heurtent et se tiennent. Il se règle dans ses propriétés, sans code, et se relie aux autres widgets par des canaux.

![Une balle traverse un portique et tombe sur des cubes](images/physics-ball.png)

La bibliothèque l’ajoute avec des cubes, une balle et le sol. Les mesures sont en mètres, kilogrammes, secondes et degrés ; y va vers le haut.

**Le monde**

| Propriété | Effet |
|---|---|
| **Nom du monde** | par lui, les scripts retrouvent les corps ; deux widgets de même nom montrent le même monde |
| **Gravité** | selon x, y et z |
| **Dans un plan** | les corps ne bougent que selon x et y |
| **Précision** | plus d’étapes de calcul, pour les hautes piles et les longues chaînes |
| **Remise à zéro** | un canal, celui d’un bouton par exemple, qui remet tout à sa place de départ |

**Les corps**

Choisissez un corps dans la liste pour régler sa forme, sa place, sa masse, son frottement et son rebond. **Nombre** le répète selon x, y et z, à l’**Écart** voulu. **Mouvement** dit comment il se comporte :

| Mouvement | Comportement |
|---|---|
| Fixe | ne bouge jamais : sol, murs |
| Libre | tombe et se fait pousser |
| Guidé | suit ses canaux et pousse les autres : un ascenseur, un convoyeur |
| Capteur | n’arrête rien, signale ce qui le traverse |

**Les liaisons**

Une liaison attache le **Corps A** au **Corps B**, ou au monde.

| Liaison | Permet |
|---|---|
| Fixe | rien : les deux corps ne font qu’un |
| Rotule | toute rotation autour d’un point |
| Pivot | une rotation autour d’un axe |
| Glissière | un déplacement le long d’un axe |
| Distance | ce que laisse libre l’écart entre deux points |

Des **Limites** arrêtent un pivot, une glissière ou une distance ; **Ressort** les assouplit. Un pivot et une glissière peuvent avoir un **Moteur**, qui tient une vitesse ou une position sans dépasser sa **Force maximale**.

**Les canaux**

| Entrées | Sorties |
|---|---|
| force, couple | position, vitesse |
| vitesse ou position imposée | angle, vitesse de rotation |
| consigne d’un moteur | position d’une liaison |
| | contact (un événement), touche (vrai ou faux) |

Une force pousse toutes les copies d’un corps ; les autres grandeurs sont celles de sa première copie.

**La vue**

La caméra est celle du [solide 3D](#solide-3d), avec les mêmes gestes en présentation, et **Code** contient un shader propre au widget. Un corps de couleur transparente n’est pas dessiné : pratique pour un capteur.

**Exemple : un pendule inversé**

![Une tige tenue debout sur son chariot par un PID](images/physics-pendulum.png)

1. Le chariot glisse sur un rail (liaison **Glissière**, dont le moteur tient une vitesse). La tige tourne sur le chariot (liaison **Pivot**).
2. Deux sorties donnent l’angle de la tige et la place du chariot.
3. Un bloc PID lit l’angle et écrit la vitesse que le moteur doit tenir.
4. Une formule penche un peu la consigne, pour que le chariot aille où le demande le curseur.

C’est la première diapo de l’exemple *Physics*. Les scripts peuvent agir sur les mêmes corps : voir [Physique](PYTHON-API.fr.md#physique) dans la référence Python.

### Faire tomber des widgets

Un texte, une image ou une forme peut devenir un corps de sa diapo : pendant l’exposé, il tombe, rebondit et se fait pousser.

![Des textes et des formes tombent sur deux planches inclinées](images/physics-widgets.png)

1. Sélectionnez le widget, puis choisissez **Libre** dans **Comportement > Physique**.
2. Choisissez **Fixe** pour ceux qui doivent retenir les autres : une planche, un sol.
3. Quittez le mode création (**Ctrl+E**) et allez sur la diapo : la chute commence à l’arrivée.

| Réglage du widget | Effet |
|---|---|
| **Physique** | *Aucune*, *Fixe* ou *Libre* |
| **Frottement** | 0 : il glisse ; 1 : il accroche |
| **Rebond** | 0 : il reste au sol ; 1 : il repart presque aussi haut |

| Réglage de la diapo | Effet |
|---|---|
| **Gravité** | 9,81 comme sur Terre ; négative, les widgets montent ; 100 unités de diapo valent 1 m |
| **Bord fermé** | le bord de la diapo retient les widgets |

Une ellipse roule ; les autres widgets se heurtent par leur cadre. Peuvent tomber : textes, images, code, formes, dessins, QR codes, horloges et images génératives.

**Pendant l’exposé**

- Un widget qui a une **Apparition** tombe au moment où son étape arrive.
- Clics, liens, infobulles et connecteurs suivent le widget.
- Une étape montre toute la diapo tant que son widget tombe, puis zoome sur lui là où il s’est posé, redressé.
- Tout reprend sa place quand vous quittez la diapo. Les pages exportées montrent les widgets où vous les avez placés, et une vidéo montre leur chute.

Exemple : la dernière diapo de `samples/physics`.

### Liaisons avec des appareils réels

Référence de chaque liaison, avec exemples : [Connecteurs](CONNECTORS.fr.md).

Les liaisons de la catégorie *Entrées / sorties* relient les canaux de la présentation à de vrais équipements, sans code. Les capteurs alimentent les instruments, et les commandes pilotent les appareils.

**+ MQTT (domotique)** utilise le protocole **MQTT**, très répandu en domotique et en automatisme (Home Assistant, Zigbee2MQTT, Tasmota, Shelly, ESPHome, Node-RED…).

- **Broker** et **Port** : l'adresse du broker MQTT sur le réseau (`1883` le plus souvent). **Utilisateur** et **Mot de passe**, quand le broker les demande, sont gardés sur cet ordinateur pour ce broker, jamais dans la présentation.
- Chaque ligne de **sujet** a un **sens** :
  - **Recevoir** : chaque message du sujet écrit le canal. Le sujet peut contenir des jokers, `+` pour un niveau et `#` pour tous ceux qui suivent. Un message se lit comme un nombre ; `ON`, `true`, `open` comptent pour 1, `OFF`, `false`, `closed` pour 0. Pour un message JSON, le **Champ JSON** désigne la valeur : `temperature`, ou un chemin comme `sensor.value`.
  - **Envoyer** : chaque changement du canal est publié sur le sujet. **Envoyer ON / OFF** écrit les mots qu'attendent les lampes et les prises ; avec un **Champ JSON**, le message devient `{"state": "ON"}`. **Gardé par le broker** en fait un message conservé.
- La carte de la connexion, dessinée en mode création, montre un voyant (vert : connecté, orange : en cours, rouge : échec, avec la raison dans les propriétés) et la valeur de chaque ligne. Les propriétés montrent le dernier message reçu, pour vérifier un sujet.
- **Rien ne se connecte sans votre accord** : une présentation qui contient des connexions le redemande à chaque ouverture (**Autoriser les connexions** dans les propriétés). Une connexion que vous ajoutez vous-même est autorisée tout de suite.
- Les valeurs reçues ne sont pas enregistrées ; un script les lit dans `ui.shared`.

![Des capteurs et une lampe par MQTT](images/mqtt.png)

**+ Modbus TCP** interroge un automate, un compteur d'énergie ou un onduleur sur le réseau. Renseignez son **Hôte**, son **Port** (502 en général), son numéro d'**Unité** et l'intervalle entre deux lectures, puis ajoutez un **Point** par valeur à lire : `hr100` pour le registre de maintien 100, `ir5` pour un registre d'entrée, `co3` pour une bobine, `di2` pour une entrée TOR. Le suffixe `s` lit un registre signé (`hr100s`) et `f` un nombre réel sur deux registres (`hr100f`). En envoi, une ligne écrit dans un registre de maintien ou une bobine.

**Modbus RTU**, à choisir dans la liste **Liaison**, lit les mêmes points sur une liaison série (adaptateur USB vers RS-485) : choisissez le **Port**, la **Vitesse**, la **Parité paire** si l’appareil la demande, et l’**Unité**.

**+ HTTP (Shelly, Tasmota)** interroge régulièrement un appareil qui répond en JSON. Le **Chemin** indique la page à lire (`/rpc/Switch.GetStatus?id=0` pour un Shelly) et chaque ligne en extrait une valeur (`apower`, `temperature.tC`). En envoi, une ligne appelle une adresse chaque fois que son canal change : `{on}` y est remplacé par on ou off, `{value}` par la valeur. Ainsi, `/relay/0?turn={on}` relié à un interrupteur de la diapo allume et éteint le relais d'un Shelly. Comme pour MQTT, ces liaisons ne démarrent qu'une fois les connexions autorisées.

**UDP et OSC** se choisissent dans la liste **Liaison** de n'importe quelle connexion, par exemple pour dialoguer avec TouchOSC sur un téléphone, une console de mixage, un logiciel d'éclairage ou un capteur fait maison. Le **Port d’écoute** reçoit ; **Hôte** et **Port** désignent le destinataire des lignes en envoi. Un message UDP contient des lignes lues comme celles d'un port série (`t=21.5 h=40`, JSON ou `21.5,40`). En OSC, chaque ligne désigne une **Adresse** (`/1/fader1`), suivie de `:2` pour son deuxième argument, comme avec un pavé XY ; la valeur envoyée est un nombre. Ces connexions démarrent une fois que vous les avez autorisées.

**WebSocket**, aussi dans la liste **Liaison**, garde une connexion ouverte avec un serveur (`ws://`), par exemple une box domotique, un jeu ou un programme à vous : renseignez **Hôte**, **Port** et **Chemin**. En réception, une ligne désigne une valeur de chaque message (`temp`, ou un chemin JSON comme `data.temp`) ; laissée vide, elle prend le message entier. En envoi, une ligne nommée `speed` envoie `{"speed": 3}` ; rédigée comme un message complet avec `{value}` ou `{on}`, elle est envoyée telle quelle.

Une ligne HTTP en envoi qui commence par `POST` ou `PUT` envoie un corps : `POST /api/light {"on":{value}}`. Un **Utilisateur** et un **Mot de passe** protègent HTTP comme MQTT ; ils restent sur votre ordinateur.

**Sécurité**, au bas d'une connexion : **Lecture seule** n'envoie rien à l'appareil. **Muet après** le surveille : sans message pendant cette durée, il est signalé comme muet et chaque ligne en réception donne sa **Valeur de sécurité** à son canal. La valeur de sécurité d'une ligne en envoi part à la fermeture de la connexion, pour éteindre un moteur ou une lampe par exemple. En MQTT, le courtier publie aussi la première de ces valeurs si l’ordinateur est coupé du réseau.

**Des boutons pour piloter l'exposé** : donnez à une ligne en réception le canal `talk.next` ou `talk.previous`, et un bouton de manette, un pad MIDI ou un interrupteur d'une carte fait avancer ou reculer.

**+ Port série** (catégorie *Entrées / sorties*) lit un Arduino ou toute autre carte branchée en USB, sous Windows, Linux et macOS. Choisissez le **Port** et la **Vitesse**, puis ajoutez une **Valeur** pour chaque nombre envoyé par la carte. Si elle imprime `t=21.5 h=40` (ou `t:21.5`, ou une ligne JSON), chaque valeur se désigne par son nom ; si elle imprime `21.5,40`, par sa position (`0`, `1`). **+ Valeur** propose directement le nom suivant de la dernière ligne reçue. En envoi, une ligne écrit `nom=valeur` à chaque changement de son canal, par exemple pour allumer une LED de la carte depuis un interrupteur. Si la carte est débranchée, le port se rouvre tout seul quand elle revient.

**Port série (binaire)**, dans la liste **Liaison**, sert aux cartes qui envoient des octets plutôt que du texte. Les trames ont une **Longueur** fixe, commencent par un **En-tête** (`AA 55`) et peuvent finir par une **Somme de contrôle**. Une ligne en réception désigne un **Champ** par sa position et son type : `2:u16`, `4:i16be`, `6:f32`. Une ligne en envoi est un **Message** comme `AA 55 01 {u8}`, où `{u8}` prend la valeur.

**HID**, dans la liste **Liaison**, lit et écrit un appareil USB ou Bluetooth, comme un boîtier de boutons maison, une molette ou une balance, sous Windows et Linux. Choisissez l’**Appareil** ; le dernier rapport reçu s’affiche en octets. Une ligne en réception en désigne un **Champ** (`1:u8`, `2:i16`), la position 0 étant le numéro de rapport. Une ligne en envoi est un rapport comme `00 01 {u8}`. Ces connexions démarrent une fois que vous les avez autorisées.

**Bluetooth LE**, dans la liste **Liaison**, dialogue avec un capteur ou une carte, comme une ceinture cardiaque ou un ESP32, sous Windows. Associez l’appareil dans les réglages Windows, puis choisissez-le comme **Appareil**. Une ligne en réception désigne une **Caractéristique** par son UUID (`2a19`, niveau de batterie), suivi de `/position:type` pour un de ses champs (`2a37/1:u8`, rythme cardiaque). Une ligne en envoi est l’UUID puis les octets à écrire : `ff01 01 {u8}`.

**TLS** chiffre une liaison MQTT (port 8883) ou HTTP (HTTPS, port 443), sous Windows. Le certificat du serveur doit être approuvé par Windows et porter le nom d’hôte saisi ; un certificat autosigné est refusé tant que son autorité n’est pas installée. La **Remise** 1 (MQTT) renvoie un message jusqu’à l’accusé de réception du courtier.

**+ MIDI** (catégorie *Entrées / sorties*) relie un clavier ou un contrôleur MIDI aux canaux de la présentation, sous Windows, Linux et macOS. Choisissez l'**Entrée MIDI** et la **Sortie MIDI**, puis ajoutez un **Message** par bouton, fader ou touche : cliquez sur **?** puis manipulez la commande, et la ligne reconnaît le message. `cc7` correspond au contrôleur 7 (de 0 à 127), `note60` au do du milieu (sa vélocité, puis 0 au relâchement), `bend` au pitch bend (de -1 à 1) et `keys` à la note jouée (0 quand aucune touche n'est enfoncée). Avec `keys`, un clavier de piano de la diapo joue sur un synthétiseur, et un vrai clavier allume les touches à l'écran. Ajoutez `/2` pour n'écouter que le canal MIDI 2. En envoi, une ligne transmet la valeur de son canal : un curseur règle un contrôleur du synthétiseur, un interrupteur tient une note.

**+ Joystick / manette** (dans *Entrées / sorties*) lit un joystick ou une manette branché sur l'ordinateur, en USB ou en Bluetooth, sous Windows, Linux et macOS : pas de réseau, donc rien à autoriser. Choisissez l'**Appareil**, puis ajoutez une **Entrée** par manche ou bouton : appuyez sur **?** puis bougez le manche ou appuyez sur le bouton, la ligne prend son nom. Un manche donne de -1 à 1 (haut positif), une gâchette de 0 à 1, un bouton 0 ou 1. Reliez les canaux à un oscilloscope XY, une roue dentée ou un bloc : une vraie manette pilote la simulation. Chaque entrée d'une connexion a son propre port sur la carte, comme chaque ligne envoyée par MQTT a son port d'entrée ; un joystick a une sortie pour X et une pour Y, un oscilloscope XY une entrée pour chacun.

L'exemple *My home* lit un capteur de température et d'humidité et pilote une lampe de Zigbee2MQTT ; son guide montre comment le régler.

#### Fichiers

Le widget **Connexion**, liaison **Fichier** (bibliothèque, *Connexions*), relie des canaux à un fichier `.txt`, `.log`, `.csv` ou `.json` du dossier de la présentation, relu dès qu’il change. Trois modes :

- **Texte** : le contenu arrive dans les canaux en réception ; les canaux en envoi y sont écrits, un par ligne.
- **Journal** : une ligne datée avec les valeurs envoyées, à chaque changement, ou à chaque montée du canal de **Déclenchement**.
- **JSON** : chaque ligne associe une clé (`limits.max`) à un canal, en réception ou en envoi.

L’écriture demande de cocher **Autoriser l’écriture sur cet ordinateur** ; **Lecture seule** l’interdit. L’ancien instrument *Fichier* est converti à l’ouverture. Exemple : `files`.

## 7. Formes et dessins

![Styles de trait, et textes dans des formes reliées par des flèches](images/shapes.png)

### Les formes prêtes à l'emploi

**+ Forme** propose rectangles, ellipses, flèches, étoiles, bulles, nuages, cylindres et bien d'autres. Réglez le remplissage, le contour et l'arrondi des coins, et écrivez dans les formes fermées. **Proportion** ajuste ce qui fait le caractère de chaque forme : les branches d'une étoile, la pointe d'une bulle, la tête d'une flèche.

Quand on augmente la **Proportion**, le bord supérieur du **trapèze** rétrécit, la pointe et l’encoche du **chevron** s’accentuent, et les bords supérieur et inférieur du **parallélogramme** se décalent davantage. L’exemple **Shapes** compare deux réglages côte à côte.

**Arc**, **Secteur** et **Anneau** ont un angle de départ et une ouverture. Les angles se mesurent depuis la droite, dans le sens horaire. L’épaisseur du trait règle la largeur de l’arc ou du contour du secteur. Le centre de l’anneau est transparent et son épaisseur se règle en pourcentage du rayon extérieur. À 360°, le secteur et l’anneau forment un tour complet.

La **flèche courbe** décrit un arc court par défaut, et la **flèche circulaire** fait presque un tour complet. Réglez l’**ouverture** de 15° à 350° et l’**angle de départ** pour orienter la flèche. L’**épaisseur du corps** se règle en pourcentage du rayon extérieur.

La **flèche coudée** tourne à 90° et la **flèche en U** fait demi-tour. L’**épaisseur du corps** se règle en pourcentage du petit côté du cadre. Le **rayon du coude** règle l’arrondi intérieur. À 0 %, l’angle intérieur est vif. À 100 %, l’arrondi atteint le maximum permis par la taille du cadre et l’épaisseur du corps.

La **flèche en T** possède une tige et deux pointes opposées. La **flèche à quatre directions** porte une pointe sur chaque branche. L’**épaisseur du corps** se règle en pourcentage du petit côté du cadre. La **taille des pointes** règle à la fois leur longueur et leur largeur. À 0 %, les pointes prennent leur taille minimale.

La **flèche en Y** part d’une tige commune et se divise en deux branches diagonales. La **flèche à trois directions** pointe vers le haut, la gauche et la droite. Ces deux formes reprennent les réglages **Épaisseur du corps** et **Taille des pointes**.

### Flèches et connecteurs

Une ligne peut se terminer, à chaque bout, par un triangle, une flèche ouverte, un rond, un losange ou une barre.

Un **connecteur** reste attaché aux widgets qu'il relie. Choisissez-le dans **+ Forme**, puis glissez d'un widget à l'autre : quand vous les déplacez, le trait suit. Visez le point blanc au milieu d'un côté pour l'y accrocher. Sur un symbole (résistance, vanne, pompe, interrupteur, masse…), ces points sont ses bornes, et le connecteur s'y branche toujours. Pour relier plusieurs widgets d'un coup, sélectionnez-les, faites un clic droit et choisissez **Relier**. Le tracé peut être droit, coudé ou courbe.

### Dessiner soi-même

- **Crayon** : dessinez à main levée, directement sur la diapo.
- **Polygone** et **Courbe** : cliquez pour poser chaque point, puis double-cliquez ou appuyez sur **Entrée** pour finir. Un clic sur le premier point ferme la forme.
- **Modifier les points** : glissez un point pour le déplacer, glissez le petit rond entre deux points pour en ajouter un, appuyez sur **Suppr** pour en retirer un. **Convertir en points** permet de faire de même avec un polygone ou une ellipse.

### Combiner des formes

Sélectionnez plusieurs formes fermées, faites un clic droit et choisissez **Combiner les formes** : réunissez-les, découpez-en une dans l'autre, gardez ce qu'elles ont en commun ou ce qui les distingue. **Décaler le contour** épaissit ou amincit une forme sur tout son pourtour.

### Dessins SVG et DXF

**+ SVG/DXF** importe une illustration ou un plan technique avec ses couleurs, net à tous les zooms. Vous pouvez aussi copier du code SVG depuis une page web ou un éditeur et le coller sur une diapo avec **Ctrl+V**.

**+ Image** (ou **+ Objet**) ouvre la **bibliothèque multimédia**. **Parcourir...** prend un fichier de l'ordinateur : une image devient un widget image, un SVG ou un DXF un dessin ; cochez **Ajouter à mes éléments** pour le retrouver ensuite. La bibliothèque propose aussi des dessins faits pour Evisto, classés par thème. Tapez un mot pour chercher dans toutes les catégories ; un clic ajoute l'élément à la diapo. Un objet est un dessin comme un autre : cochez **Une seule couleur** dans ses propriétés pour lui donner la couleur de votre choix.

Construisez votre propre bibliothèque sous **Mes éléments** : **Importer un dossier...** transforme les images, SVG et DXF d'un dossier en une nouvelle catégorie, qui porte le nom du dossier, et **Ajouter un fichier...** ajoute un fichier à la catégorie choisie. Clic droit sur l'une de vos catégories ou l'un de vos éléments pour le renommer ou le supprimer. Ils sont rangés dans le dossier `objects` de vos données, pour toutes vos présentations.

![La bibliothèque multimédia](images/objects.png)

Donnez-lui une couleur de fond, ou utilisez **Une seule couleur** pour l'accorder à vos diapos. **Séparer en formes** le transforme en formes et en textes que vous modifiez un par un.

### Tableaux et graphiques

Cliquez sur **+ Données** et choisissez d'où viennent vos chiffres :

- **Depuis un fichier CSV** : ou déposez le fichier sur une diapo.
- **Coller un tableau** : copiez d'abord des cellules dans Excel, LibreOffice ou Google Sheets. **Ctrl+V** sur une diapo fait de même.
- **Nouveau tableau** : saisissez les chiffres vous-même.

Les fichiers en UTF-8, UTF-16 ou Windows-1252 sont lus. Le type détecté d'une colonne (texte, nombre, date) s'impose d'un clic sous son nom. **Suivre le fichier**, dans les propriétés, fait relire le fichier chaque fois qu'il change.

**Calculs** ajoute des colonnes, une par ligne : `total = prix * quantite`. **Filtre** ne garde que les lignes voulues : `total > 100`, `Nom ~ an` (contient) ou `Nom !~ an`. Une colonne se nomme `c1`, `c2`… ou par son titre, chaque signe autre qu'une lettre sans accent ou un chiffre écrit `_` (`Prix unitaire` devient `Prix_unitaire`) ; `row` est le numéro de la ligne.

Sur un graphique en courbes, aires, barres ou nuage de points, le survol de la souris affiche les valeurs du point le plus proche. Le menu contextuel du widget, en mode création, l'exporte **en image** (PNG) ou **en CSV** (le tableau tel qu'il est montré, calculs et filtre compris).

Evisto les lit et vous propose les tableaux et les graphiques possibles, en commençant par les plus adaptés.

![Essai des propositions sur un fichier CSV, puis insertion](images/data-import.gif)

1. **Vérifiez les colonnes.** Evisto repère la ligne des titres, les unités, les dates et l'écriture des nombres. Tout se corrige en haut de la fenêtre, et les titres et unités se modifient juste au-dessus des valeurs.
2. **Choisissez une proposition**, ou une autre vue dans **Présenter en**.
3. **Ajustez.** Choisissez la colonne des **abscisses**, une ou plusieurs colonnes pour les **ordonnées**, les couleurs et les titres. L'aperçu suit.
4. Cliquez sur **Insérer**.

Tous ces réglages restent disponibles dans les propriétés du widget. Un double-clic dessus rouvre ses données et ses colonnes.

Le fichier est copié dans votre présentation : vos graphiques voyagent avec elle. Quand les chiffres changent, **Recharger** reprend le fichier d'origine et garde tous vos réglages.

#### Modifier les chiffres

La fenêtre des données fonctionne comme un petit tableur, que les chiffres viennent d'un fichier ou non. Cliquez sur une cellule et tapez : le graphique suit aussitôt. **Entrée** passe à la cellule du dessous et ajoute une ligne à la fin, **Tab** passe à la cellule suivante.

![Des chiffres saisis dans la fenêtre, et le graphique qui suit](images/data-table.png)

- **+ Ligne** et **+ Colonne** agrandissent le tableau. Cliquez sur le numéro d'une ligne, ou sur la flèche sous le nom d'une colonne, pour en insérer ou en supprimer une.
- **Ctrl+V** dans une cellule remplit le tableau à partir de là avec les cellules copiées. Le bouton **Coller** remplace tout.

Les chiffres saisis ou modifiés ainsi sont gardés dans la présentation, et votre fichier d'origine reste tel quel. **Recharger** revient au fichier.

#### Choisir un graphique

| Pour montrer | Choisissez |
|---|---|
| des montants côte à côte | **Barres**, ou **Barres horizontales** si les noms sont longs |
| une évolution dans le temps | **Courbe**, **Aire** |
| deux grandeurs d'unités différentes | **Barres et courbe** : la dernière colonne devient la courbe, avec sa propre échelle à droite |
| les parts d'un tout | **Secteurs**, **Anneau**, **Carte proportionnelle**, barres empilées |
| comment on arrive à un total | **Cascade** : chaque étape part de la fin de la précédente |
| les étapes d'un parcours | **Entonnoir** |
| la répartition de valeurs | **Histogramme**, **Boîte à moustaches** |
| un lien entre deux mesures | **Nuage de points**, ou **Bulles** pour en ajouter une troisième par la taille |
| plusieurs profils à comparer | **Radar** |
| toute une grille d'un coup d'œil | **Carte de chaleur** |

![Barres et courbe, cascade, radar, entonnoir et carte de chaleur](images/data-charts.png)

![L'exemple data : barres, courbes, secteurs, nuage de points et tableau](images/data.png)

## 8. Des diapos interactives

Un **script** est un petit programme Python qui vit dans une diapo. Il peut afficher des boutons, des curseurs, des formulaires, des tableaux, des graphiques et des dessins animés.

![Un quiz remplit la diapo de bilan et choisit le badge](images/quiz.gif)

### Réalisations possibles

- Des **formulaires** : devis, quiz, budgets, questionnaires. Ce que l'on y saisit est enregistré avec la présentation.
- Des **graphiques** qui suivent vos données quand elles changent.
- De la **géométrie** avec des points à déplacer, des simulations de **physique**, des expériences de probabilités.
- Des **jeux**, au clavier, à la souris et avec du son.

| Formulaires | Géométrie, physique et plus |
|---|---|
| ![Devis, quiz, résultats du questionnaire et bilan](images/forms.png) | ![Pendule, orbites, interférences, lentille, ensemble de Julia, planche de Galton](images/interactive.png) |

Ouvrez les exemples `forms` et `interactive`, autorisez les scripts, quittez le mode création avec **Ctrl+E** et essayez-les. N'hésitez pas à copier un script dans vos diapos. Pour écrire le vôtre, commencez par le [tutoriel](SCRIPT-TUTORIAL.fr.md).

### Afficher un résultat sur une autre diapo

Une valeur calculée par un script peut apparaître dans n'importe quel texte ou forme de la présentation. Écrivez son nom entre doubles accolades :

```
Bonnes réponses : {{quiz.score|pas encore}}
À payer : {{quote.total:.2f}} €
```

Le texte après `|` s'affiche en attendant la valeur. `:.2f` garde deux décimales, `:d` arrondit à l'entier et `:.1%` affiche un pourcentage.

### Enchaîner des diapos en une simulation

Les scripts partagent aussi des valeurs en direct, et même des fonctions, grâce à `ui.shared`. Changez un réglage sur une diapo, les suivantes réagissent.

Deux exemples enchaînent ainsi des scripts, chacun avec un **guide** qui s'ouvre depuis sa première diapo : ce que montre chaque diapo, quoi essayer et comment fonctionne chaque script. Dans `signals`, deux **générateurs de fonctions** alimentent un **multiplexeur**, puis un **oscilloscope** avec son déclenchement, sa base de temps et son mode X-Y. Dans `heating`, un chemin de diapos simule une **pièce chauffée** : programme horaire, régulateur, radiateur, pièce et enregistreur, chacun avec ses réglages. Ouvrez la fenêtre sur une diapo et regardez le radiateur peiner sur une autre.

![Oscilloscope, schéma de la boucle, pièce fenêtre ouverte, enregistreur](images/simulation.png)

### Afficher un widget au bon moment

Remplissez **Visible** dans les propriétés d'un widget : il n'apparaît que lorsque la condition est vraie.

| Condition | Le widget apparaît... |
|---|---|
| `quiz` | une fois le quiz terminé |
| `!quiz` | tant que le quiz n'est pas terminé |
| `quiz.score >= 3` | à partir de trois bonnes réponses |
| `city == Paris` | quand la réponse est Paris |

Une même diapo peut ainsi féliciter l'un et encourager l'autre. En mode création, tous les widgets restent visibles pour que vous puissiez les modifier.

### Autoriser les scripts

Un script est un vrai programme, qui s'exécute avec vos droits : Evisto vous demande donc votre accord avant de lancer ceux que vous recevez. Il montre le code de chaque script et signale ce qui mérite votre attention, comme l'accès aux fichiers ou au réseau. Autorisez les scripts des personnes en qui vous avez confiance, et cochez **Toujours autoriser ces scripts tant qu'ils ne changent pas** pour que la question ne soit posée qu'une fois. Vos propres scripts démarrent tout de suite. La pastille à droite de la barre de menus indique le mode, et un clic le change (préférence **Scripts**) :

- rouge : aucun script ni shader ne s’exécute, y compris les vôtres et ceux de confiance ;
- orange, au départ : vous autorisez les scripts présentation par présentation ;
- vert : tous les scripts s’exécutent sans demander, ceux des présentations reçues aussi.

### Écrire et tester un script

En mode création, double-cliquez sur un script, ou sélectionnez-le et appuyez sur **Entrée**, pour ouvrir l'éditeur de scripts. La diapo suit pendant que vous écrivez.

Après `ui.` ou `io.`, la liste de ce qui peut suivre s'affiche avec son aide : **↑** **↓** pour choisir, **Entrée** ou **Tab** pour insérer, **Échap** pour fermer et **Ctrl+Espace** pour la rouvrir. L'aide s'affiche aussi quand la souris reste sur un nom. **Modèles de code** insère un morceau de script prêt à adapter.

Un clic dans la marge d'une ligne pose un **point d'arrêt** : un enregistrement s'ouvre sur le premier atteint, et **|<** **>|** vont de l'un à l'autre. Le script n'est pas arrêté pendant qu'il s'exécute : l'enregistrement se relit ensuite, avec les valeurs à chaque ligne. **Enregistrer un pas** fait de même pour `step(io)`.

![L'éditeur de scripts, pendant un parcours ligne par ligne](images/script-editor.png)

**`ui.lang`** lit et change la langue des textes de la présentation (`"fr-fr"`, `"en-us"`…), la même que la liste à droite de la barre ; une chaîne vide revient à celle de l’interface.

- La liste du haut vous fait passer d'un script de la présentation à un autre.
- La ligne à corriger est soulignée en rouge. Arrêtez la souris dessus pour lire le message, ou cliquez sur le message en bas pour aller à la ligne.
- **Pause** fige l'animation.
- **Enregistrer une image** enregistre une exécution du script. Parcourez-la avec les flèches : la ligne en cours est surlignée, avec la valeur de chaque variable à côté.
- **Insérer un fichier** copie une image ou un son dans la présentation et écrit son nom dans le script, prêt pour `ui.image`, `ui.sprite` ou `ui.sound`.

| Touche | Action |
|---|---|
| **Entrée** | nouvelle ligne, avec la bonne indentation |
| **Tab** / **Maj+Tab** | décaler les lignes sélectionnées vers la droite / la gauche |
| **Ctrl+K** | mettre les lignes en commentaire, ou les rétablir |
| **Ctrl+Z** / **Ctrl+Y** | annuler / rétablir |

**Connexions.** **Affichage > Connexions** montre chaque connexion de la présentation : son état et son erreur, les messages reçus et envoyés, le temps écoulé depuis le dernier, et les cent derniers échangés.

**Appareil virtuel.** Dans cette fenêtre, **Enregistrer** garde les valeurs reçues par une connexion, et **Arrêter et rejouer** les range dans la présentation et les rejoue en boucle à la place de l'appareil : l'exposé fonctionne sans le matériel. Un fichier écrit à la main fait de même (**Rejouer un fichier...**), une ligne par valeur : `secondes,canal,valeur`. **Revenir à l'appareil** rétablit la connexion.

**Unités et plages.** Chaque ligne d'une connexion peut porter une **Unité**, et **Convertir** la plage de l'appareil vers la plage du canal (0 à 1023 vers 0 à 100, par exemple) : une valeur reçue reste dans la plage, et une valeur envoyée est convertie dans l'autre sens.

## 9. Liens et infobulles

Donnez un **Lien** à un widget ; pendant l'exposé, **Alt+clic** permet de :

- ouvrir une page web ;
- ouvrir un fichier, par exemple un tableur rangé dans le dossier de la présentation ;
- lire un fichier Markdown (`.md`) dans une fenêtre d'Evisto, avec ses images : un clic suffit pendant l'exposé, sans confirmation. **Plein écran** agrandit la fenêtre et **Réduire** la remet en place ;
- lancer une commande, comme la démo que vous allez montrer ;
- ouvrir une autre présentation, dans la même fenêtre ;
- lancer une action d'un script : les scripts de la présentation la lisent avec `ui.action("nom")`, ainsi une forme ou une image devient un bouton qui pilote une simulation. Un clic suffit pendant l'exposé.

Evisto demande confirmation avant d'ouvrir un fichier ou de lancer une commande. Un fichier Markdown rangé dans `assets` voyage avec la présentation ; si `guide.fr.md` se trouve à côté de `guide.md`, c'est lui qui est lu quand l'interface est en français (`.de`, `.es`... de même). Une **infobulle** affiche un court texte quand la souris s'arrête sur le widget.

**D'une présentation à l'autre.** Cliquez sur **+ Présentation** et choisissez un fichier : Evisto pose un bouton sur la diapo. **+ Miniature** pose à la place une image de toute la présentation, qu'Evisto dessine à chaque enregistrement. Elle se met à jour toute seule à l'ouverture quand la présentation liée a changé, ou à la demande avec **Édition > Mettre à jour les miniatures**. Pour utiliser plutôt une image ou un autre widget, choisissez **Ouvrir une autre présentation** comme **Lien**. Pendant l'exposé, un clic ouvre l'autre présentation dans la même fenêtre, en plein écran si vous présentez, depuis son début et avec son ouverture, comme le ferait **F5**. Une diapo entière peut aussi y mener : remplissez **Mène à** dans ses propriétés, puis cliquez sur la diapo une fois qu'elle est devant vous, ou appuyez sur **Entrée**.

Si les deux fichiers sont dans le même dossier, le nom suffit : `details.evo`, ou `details.evo#3` pour arriver sur sa troisième diapo : son ouverture se joue, puis la vue s'y envole. À la fin de l'autre présentation, l'étape suivante vous ramène à la diapo que vous aviez quittée ; **Alt+Gauche** le fait à tout moment. Vous pouvez ainsi construire un menu, avec une diapo par chapitre, ou garder une version détaillée sous la main pour les questions.

Pour ouvrir une présentation à une diapo donnée depuis un raccourci ou une ligne de commande, ajoutez son numéro après le nom du fichier : `evisto expose.evo#3`.

## 10. Orthographe et grammaire

Pendant la frappe, les fautes d'orthographe sont soulignées en rouge et les erreurs de grammaire en bleu. Un clic droit donne les suggestions ou permet d'ignorer une règle. Choisissez la langue de vos textes dans les propriétés de la présentation ; chaque correcteur s'active ou se désactive dans les préférences.

Evisto existe en deux éditions. L'édition habituelle corrige l'orthographe. L'édition **grammaire** (`Evisto-<version>-grammar-setup.exe`) ajoute le correcteur grammatical, pour un téléchargement plus lourd.

## 11. Historique et versions

**Ctrl+Z** annule et **Ctrl+Y** rétablit. Pour remonter plus loin, **Ctrl+H** ouvre l'historique :

- **Modifications** énumère tout ce que vous avez fait pendant la session. Survolez une ligne pour voir ce qu'elle a changé, cliquez dessus pour y revenir.
- **Versions** garde les 100 derniers états de la présentation, enregistrés au fil de votre travail. Choisissez-en un pour voir ce qui changerait, puis cliquez sur **Restaurer cette version**.

![Ce qu'une étape de l'historique a changé](images/history.png)

Pour les textes, les scripts, les tableaux et les notes, les mots retirés sont barrés en rouge et les nouveaux apparaissent en vert.

Les réponses saisies dans les formulaires sont conservées quand vous annulez une modification ou restaurez une version.

**Après un arrêt anormal.** Tant que des modifications ne sont pas enregistrées, une copie en est gardée toutes les 20 secondes. Si Evisto ne s'est pas fermé normalement, le démarrage suivant propose de la rétablir ; enregistrez-la pour la conserver. Un fichier cité par la présentation et introuvable est signalé à l'ouverture, et noté dans le journal.

**Profil.** **Affichage > Profil** donne le temps de chaque diapo et de chaque widget : le dessin, pour ce qui est à l'écran, et un pas de la simulation. Il sert à trouver ce qui ralentit un exposé.

Les grandes images sont lues peu à peu après l'ouverture : un cadre vide les remplace en attendant. Les exports les attendent toutes.

## 12. Partager et exporter

**Un fichier.** Par défaut, une présentation est un seul fichier `.evo` qui contient ses images, ses vidéos et ses sons, prêt à être envoyé. Un double-clic l'ouvre dans Evisto. C'est une archive zip ordinaire, dont le contenu est décrit dans [le format des fichiers](FORMAT.fr.md).

**Un dossier.** **Fichier > Enregistrer dans un dossier...** garde le même contenu sous forme de fichiers séparés, ce qui est pratique avec git ou de grosses vidéos. Rangez dans son dossier `assets` les documents ouverts par vos liens, pour qu'ils voyagent avec la présentation.

**Les informations du fichier.** **Fichier > Informations...** ouvre une fiche facultative : auteur, organisation, copyright, licence, version, mots-clés, description, commentaire et sources. Evisto n'y inscrit que le jour de création et celui du dernier enregistrement, jamais votre nom. Les commentaires de relecture, eux, gardent le nom de leurs auteurs.

**Un PDF.** **Fichier > Exporter en PDF** crée une page par étape, telle que le public la voit, ou une page par diapo. Son texte se sélectionne, se copie et se recherche dans n'importe quel lecteur de PDF.

Scripts et formulaires y figurent tels que vous les avez laissés : choisissez la courbe ou réglez le curseur avant d'exporter, et la page montrera ce résultat. Il en va de même des images PNG.

**Des images PNG.** **Fichier > Exporter en images PNG** demande un dossier et y écrit une image par étape, ou par diapo, plus une de la vue d'ensemble. Les fichiers sont numérotés dans l'ordre de l'exposé (`001-overview.png`, `002-slide-1.png`...). La largeur des images (de 1280 à 7680 pixels, toujours en 16:9) se règle dans les préférences.

**Un widget.** **Édition > Exporter la sélection en fichier de widget...** range les widgets choisis, avec leurs scripts et les fichiers qu'ils utilisent, dans un seul fichier `.evw`. Dans une autre présentation, **Édition > Importer un fichier de widget...** (ou le dépôt du fichier sur la fenêtre) les ajoute à la diapo en cours. Les scripts venus d'un fichier attendent votre examen avant de tourner, comme tout script venu de l'extérieur. Dans la bibliothèque, un composant n'existe qu'une fois : importer une nouvelle version le met à jour, tandis qu'un autre composant de même nom s'ajoute à côté. Chaque insertion sur une diapo reçoit ses propres ports : un canal écrit par le composant et déjà pris est renommé (`pompe`, puis `pompe_2`), et ses liaisons internes suivent.

**Une vidéo.** Un exposé enregistré devient un fichier MP4, avec sa narration : voir [En faire une vidéo](#en-faire-une-vidéo).

**Copier-coller.** Copiez un ou plusieurs widgets, ou des diapos entières, d'une fenêtre d'Evisto et collez-les dans une autre. Leurs images suivent.

**Copier vers un autre logiciel.** **Ctrl+Maj+C** copie la diapo en cours sous forme d'image, ou le widget sélectionné s'il y en a un : collez-la dans un courriel, un document ou une messagerie. Le raccourci marche aussi pendant l'exposé, et les formulaires et les scripts apparaissent tels que vous les voyez. Un clic droit sur un widget permet de copier plutôt son contenu : le texte, le code, le tableau avec ses colonnes, les réponses d'un formulaire. Pendant l'exposé, **Ctrl+C** fait de même pour le widget en cours.

### Sur une clé USB

La version portable est un dossier (et son zip) à copier sur une clé USB ou n'importe quel dossier, et à lancer de là avec `evisto.exe` : rien à installer, et Python pour les scripts est à l'intérieur. Le fichier nommé `portable` à côté de `evisto.exe` fait la différence : les préférences, l'historique, vos modèles et vos objets, et les fichiers temporaires sont rangés dans le dossier `data` à côté du programme, et rien n'est écrit dans votre profil, dans le dossier temporaire de l'ordinateur ni dans son registre. Brancher la clé sur un autre ordinateur emporte tout avec elle ; le double-clic sur les fichiers `.evo` n'y est pas installé, donc passez par **Fichier > Ouvrir** ou déposez un fichier sur la fenêtre. `tools\portable.ps1` fabrique le dossier et le zip.

## 13. Thèmes et préférences

Choisissez entre les thèmes sombre, intermédiaire et clair avec l'icône de la barre.

| Sombre | Clair |
|---|---|
| ![Thème sombre](images/overview.png) | ![Thème clair](images/overview-light.png) |

**Ctrl+,** ouvre les préférences :

| Préférence | Effet |
|---|---|
| **Langue** | la langue de l'interface |
| **Taille du texte de l'interface** | appliquée au prochain démarrage |
| **Couleur du fond** | la couleur derrière les diapos |
| **Durée des déplacements** | le temps d'un vol de caméra |
| **Pas du zoom** | l'effet d'un cran de molette |
| **Zoom rapide** | le nombre de crans comptés pour un tant que **Maj** est maintenue (4 par défaut) |
| **Seuil de clic sur une diapo** | la taille à partir de laquelle un clic vise un widget plutôt que la diapo entière |
| **Marge autour du cadrage** | l'espace laissé autour de ce que vous cadrez |
| **Masquer le pointeur après** | le délai avant que le pointeur disparaisse pendant l'exposé |
| **Taille des vidéos, Images par seconde des vidéos** | les vidéos tirées de vos enregistrements |
| **Caméra** | celle qui sert quand une diapo n'en nomme pas d'autre |
| **Allumer la caméra avec sa diapo** | pendant l'exposé, sans clic |
| **Ouvrir les fichiers .evo avec Evisto** | un double-clic sur une présentation l'ouvre dans cette copie d'Evisto |
| **Laisser un assistant piloter Evisto** | ouvre la porte à un assistant ou à l'un de vos programmes : voir [Travailler avec un assistant](#15-travailler-avec-un-assistant) |
| **Rejouer les enregistrements en boucle** | recommence l'exposé à la fin |
| **Montrer le pointeur des enregistrements** | affiche les mouvements de la souris pendant la lecture |
| **Guides d'alignement** | active ou désactive les guides |
| **Taille des vignettes des diapos** | dans le panneau de création ; 0 ne montre que les titres |
| **Rouvrir la dernière présentation au démarrage** | reprend là où vous en étiez |
| **Écran présentateur** | l'ouvre avec chaque présentation |
| **Correction orthographique, Correction grammaticale** | les active ou les désactive, et rétablit les règles ignorées |
| **Scripts** | interdits, autorisés présentation par présentation, ou tous exécutés |
| **Scripts de confiance** | les scripts que vous autorisez toujours, et que vous pouvez retirer |

Vous pouvez aussi ajouter vos propres éléments à côté de `evisto.exe` : des polices dans `fonts`, des modèles dans `templates` et des modèles de diapo dans `templates/slides`, des langues d'interface dans `lang` ([mode d'emploi](LANGUAGES.md)). Vos préférences, vos versions et vos modèles de diapo sont rangés dans `data`.

**Graphismes.** Evisto dessine avec Vulkan quand votre système l'a, et avec OpenGL sinon ; la fenêtre À propos indique lequel, avec la carte graphique. Si Vulkan ne démarre pas, Evisto continue de lui-même avec OpenGL. Pour en imposer un, lancez Evisto avec `--renderer opengl` ou `--renderer vulkan`, ou donnez `opengl` ou `vulkan` à la variable d'environnement `IMGUI_APP_RENDERER`. Avec Vulkan, `evisto --gpus` donne la liste numérotée des cartes graphiques, et `evisto --gpu radeon` démarre sur l'une d'elles : son numéro ou une partie de son nom, prioritaire sur le réglage des préférences. Sous Windows, écrivez `evisto --gpus | more` dans un terminal pour attendre la liste. Pour comparer leur vitesse, lancez `tools\benchmark.ps1` depuis le dossier d'Evisto : la caméra survole les diapos d'une présentation pendant que les images sont chronométrées, une fois avec chaque API (`-Presentation`, `-Frames` et `-Runs` modifient le test).

## 14. Clavier et souris

### Présenter

| Touche | Action |
|---|---|
| **→**, **Page suivante** | étape suivante |
| **Alt+→** | étape suivante sans zoomer : le widget apparaît, toute la diapo reste en vue |
| **Espace** / **Ctrl+Espace** | diapo suivante / précédente |
| **←**, **Page précédente** | étape précédente |
| **↑** / **↓** | se rapprocher / prendre du recul |
| **Origine**, **C** | tout l'exposé |
| **+** / **-**, molette | zoomer |
| **Maj** + molette ou **+** / **-** | zoomer plus vite, pour les grandes présentations ; relâchez Maj pour revenir à la normale |
| glisser avec le bouton droit | déplacer la vue |
| **Alt+clic**, **Entrée** | suivre le lien d'un widget ou d'une diapo |
| **Alt+Gauche** | revenir à la présentation d'où l'on vient |
| **F5** / **Maj+F5** | présenter depuis le début / d'ici |
| **F5** | quitter le plein écran |
| **F11** | widget en cours en plein écran |
| **F12** | images par seconde et carte graphique, en haut à droite |
| **Ctrl+P** | écran présentateur |
| **P** / **H** / **E** | stylo / surligneur / gomme sur les diapos |
| **F6** / **Maj+F6** | rejouer l'enregistrement / fenêtre d'enregistrement |

Quand un script utilise les flèches ou la barre d'espace, dans un jeu par exemple, **Page précédente**, **Page suivante**, **Origine** et **F5** restent toujours disponibles pour mener l'exposé.

### Créer

| Touche | Action |
|---|---|
| **Ctrl+E** | mode création |
| **F4** | propriétés |
| clic / double-clic | sélectionner / zoomer |
| **Espace** | cadrer la diapo sélectionnée |
| **Entrée** | modifier le texte |
| **Ctrl+clic**, **Maj+glisser** | sélectionner plusieurs widgets |
| **Ctrl+A** | tout sélectionner |
| **Ctrl+C**, **Ctrl+X**, **Ctrl+V** | copier, couper, coller |
| **Ctrl+Maj+C** | copier la diapo ou le widget en image |
| **Ctrl+D** | dupliquer |
| **Suppr** | supprimer |
| **Ctrl+G** / **Ctrl+Maj+G** | grouper / dégrouper |
| **Maj** pendant une rotation | pas de 15° |
| **Ctrl** pendant un déplacement | ignorer les guides |
| **Ctrl+Z** / **Ctrl+Y** | annuler / rétablir |

### Fichiers et fenêtres

| Touche | Action |
|---|---|
| **Ctrl+N**, **Ctrl+O** | nouveau, ouvrir |
| **Ctrl+S**, **Ctrl+Maj+S** | enregistrer, enregistrer sous |
| **Ctrl+Maj+D** | dupliquer avec de nouveaux canaux : les sorties copiées écrivent `nom_2`, et la copie lit les siennes sans toucher à l'original |
| **Ctrl+F** | rechercher et remplacer dans les titres, textes, notes et scripts ; les `{{canaux}}` restent, et **Renommer partout** apparaît quand la recherche est le nom d'un canal |
| **Ctrl+H** | historique |
| **Ctrl+L** | journal |
| **Ctrl+I** | inspecteur des canaux |
| **Ctrl+K** | palette de commandes : quelques mots pour atteindre une action, une diapo, un widget ou un canal |
| **Ctrl+,** | préférences |

## 15. Travailler avec un assistant

Un assistant IA compatible **MCP** (Model Context Protocol) peut créer des diapos dans Evisto.

### Le connecter

1. Dans les préférences (**Ctrl+,**), cochez **Laisser un assistant piloter Evisto**.
2. Cliquez sur **Copier la configuration**, puis collez-la dans les réglages MCP de votre assistant.
3. Redémarrez l'assistant et demandez : *« Fais une présentation de cinq diapos sur le cycle de l'eau dans Evisto. »*

Le texte copié ressemble à ceci, avec le dossier de votre propre copie d'Evisto :

```json
{
  "mcpServers": {
    "evisto": {
      "command": "C:/Evisto/evisto.exe",
      "args": ["--mcp"]
    }
  }
}
```

### Demandes possibles

| Pour obtenir... | Par exemple |
|---|---|
| une présentation | *« Transforme ce rapport en dix diapos, avec des notes pour l'orateur. »* |
| une modification | *« Allège la diapo 3 et mets les chiffres dans un graphique. »* |
| une vérification | *« Regarde toutes les diapos et corrige les textes qui débordent. »* |
| un déplacement | *« Montre la diapo du budget. »* |
| un tableau de bord en direct | *« Tiens à jour les chiffres des serveurs, et montre-moi l'alerte s'il y en a une. »* |
| une diapo toute faite | *« Ajoute un kanban après la diapo 2. »* |
| un export | *« Écris l'exposé en PDF sur mon bureau. »* |

Vous gardez la main : chaque modification s'annule avec **Ctrl+Z**, les diapos verrouillées ne bougent pas, et une présentation non enregistrée n'est jamais remplacée. Les scripts Python écrits par l'assistant attendent que vous les ayez lus et autorisés.

### Un tableau de bord qui se met à jour

![Un tableau de bord passe au rouge, puis revient à la normale](images/dashboard.gif)

Un texte comme `{{cpu}}` affiche une valeur par son nom, et la condition **Visible** d'un widget, comme `cpu >= 90`, fait apparaître une alerte. Votre assistant peut changer ces valeurs à tout moment : la diapo suit aussitôt, même en plein écran.

Vos propres programmes le peuvent aussi, en une seule commande :

```
evisto --set cpu=93 memory=61 "note=Sauvegarde terminée"
```

Indiquez le chemin complet de `evisto.exe` si son dossier n'est pas dans votre `PATH`. Lancez la commande depuis une tâche planifiée ou un script, aussi souvent que vous le souhaitez. Les valeurs durent jusqu'à la fermeture de la présentation.

Pour essayer, ouvrez l'exemple `dashboard` depuis le menu **Aide**.

Un programme peut faire tout ce que fait un assistant, sans aucune IA : créer des diapos, déplacer la vue, lire les réponses d'un formulaire. [Piloter Evisto depuis un autre programme](MCP.fr.md) explique comment, avec des exemples prêts à lancer.

## Son piloté par canaux

Le **Haut-parleur** de la catégorie Média joue un fichier sonore au front montant du déclenchement ou le boucle tant qu’il est actif. Les modes fréquence et note MIDI maintiennent une forme d’onde tant que le haut-parleur est actif ; la note 0 correspond au silence. L’entrée volume reçoit 0 à 100 %. La fenêtre **Affichage > Bibliothèque multimédia** réunit les onglets Sons et Images. Ajoutez des fichiers, écoutez les sons, prévisualisez les images, insérez-les dans une diapo ou retirez-les de la bibliothèque. Les sélecteurs de fichier des widgets Haut-parleur et Image ouvrent la même fenêtre et remplacent la ressource du widget sélectionné. Les fichiers utilisés dans un projet sont copiés dans ses ressources. La table de mixage écrit des canaux de volume ; une formule `a*b/100` combine le niveau d’une piste et le niveau général. L’exemple **audio** contient piano, table de mixage, tonalité et échantillonneur. La lecture native utilise actuellement le moteur audio Windows.

## Routage audio et MIDI

La catégorie Audio contient lecteur de fichiers, synthétiseur polyphonique, buzzer, mixeur, amplificateur, pédale disto, écho, delay, réverbération, chorus, égaliseur trois bandes, enregistreur WAV, entrée audio et haut-parleur. Les cercles transportent les valeurs de contrôle, les losanges les événements MIDI, les carrés le son stéréo. Les fils raccordent des ports de même type. Jouez le piano à la souris ou avec A W S E D F T G Y H U J K ; plusieurs touches peuvent sonner ensemble. Une connexion MIDI reçoit et émet les événements ; le synthétiseur reçoit les notes, vélocités, sustain et pitch bend. Le mixeur additionne les entrées audio en appliquant les faders de piste et le master. L’ampli règle le gain en dB ; la distorsion règle le drive et le mélange ; le delay ajoute une copie retardée, l’écho ajoute la réinjection. La réverbération règle la décroissance et le mélange, le chorus règle la fréquence, la profondeur et le mélange, et l’égaliseur règle graves, médiums et aigus en dB (fréquences de séparation 250 Hz et 4 kHz). Désactiver un effet le contourne. Le synthétiseur a aussi une onde **Table d’ondes** : dans son réglage, `table=0` à `table=4` glisse du sinus à l’onde arrondie, la dent de scie, le carré puis un timbre de voyelle, et `morph=2` fait balayer cette position par l’oscillateur lent. La **Banque de sons** joue les instruments d’un fichier SoundFont `.sf2` : choisissez le fichier, copié à côté de la présentation, puis l’instrument. L’échantillonneur joue un fichier son à la hauteur des notes reçues : indiquez la **note d’origine** du fichier, et cochez la boucle pour tenir le son tant que la touche est enfoncée. Le bloc **Quantification MIDI** cale les notes jouées sur le temps, et **Apprentissage MIDI** fait piloter un canal par le premier contrôleur que vous manipulez. Pour mélanger deux sources MIDI, donnez-leur le même bus. Le phaser fait balayer des creux dans le spectre (vitesse, profondeur, mélange) ; le de-esser atténue les sifflantes au-dessus de sa fréquence quand elles dépassent le seuil ; la convolution applique au son la réponse d’une salle ou d’un baffle, choisie dans un fichier son de 4 secondes au plus. L’option Connexions en miroir des propriétés place les entrées à droite et les sorties à gauche. Le haut-parleur en mode bus joue le signal reçu et peut le renvoyer en sortie. Chaque haut-parleur peut choisir son périphérique de sortie ; ceux qui utilisent le même périphérique sont mixés ensemble. L’export hors ligne mélange tous les haut-parleurs. L’exemple audio illustre ces circuits.

Le **lecteur audio** affiche la forme d’onde du fichier et la partie jouée. Sa **Vitesse** va de 0,25 à 4 (la hauteur suit), réglée à la main ou par un canal ; un **Canal de position (%)** fait sauter la lecture quand il change.

Sous chaque voie du **mixeur**, le curseur de panoramique place le son à gauche ou à droite, **M** coupe la voie et **S** ne laisse entendre que les voies en solo. Ces réglages sont les canaux `nom_pan` (-100 à 100), `nom_mute` et `nom_solo`, où `nom` est le canal de la voie. Exemple : dernière diapo de `samples/audio`.

Pour un haut-parleur ou une entrée audio, **Voies** choisit stéréo, gauche, droite ou mono ; une entrée réglée sur une seule voie s’entend des deux côtés. Le haut-parleur affiche la **Latence estimée** pendant qu’il joue, et la préférence **Tampon audio** la raccourcit (au risque de craquements) ou l’allonge. Un périphérique débranché est repris dès qu’il revient.

L’enregistreur WAV capte un bus audio tant que son canal d’enregistrement est actif et transmet le signal à sa sortie. Choisissez le fichier de sortie dans les propriétés avant d’enregistrer. Le PCM stéréo 16 bits à 44,1 kHz est écrit directement sur le disque sans limite de durée ; au-delà de 4 Gio, la structure RF64 est utilisée. Désactiver le canal met à jour l’en-tête WAV et suspend l’enregistrement. Réactiver le canal reprend l’écriture dans le même fichier. Choisissez un nouveau fichier pour une autre prise. La destination doit être sélectionnée à nouveau après une réinitialisation du moteur audio. Les modes historiques fichier, tonalité et note MIDI utilisent également le graphe audio portable. Le moteur audio routé utilise miniaudio à 44,1 kHz sous Windows, Linux et macOS. Le widget Entrée audio sélectionne un microphone ou une interface audio et publie le signal stéréo sur un bus audio. Connectez explicitement l’entrée dans ses propriétés après ouverture du projet, puis pilotez son activation et son volume par canaux. La capture directe est désactivée pendant l’export vidéo hors ligne. Les fichiers WAV, MP3 et FLAC utilisent le décodeur portable ; les autres formats utilisent Media Foundation sous Windows ou les codecs GStreamer sous Linux et macOS.

### Mise en forme Markdown

L’éditeur Markdown comporte des boutons pour le gras, l’italique, le barré, le code, les titres, les listes, les tâches, les citations, les liens, les blocs de code et les séparateurs ; le bouton ▦ insère un tableau dont on choisit les colonnes et les lignes. Ils agissent sur la sélection ou la ligne courante et utilisent l’historique d’annulation de l’éditeur.

### Algorithmes visuels

Les widgets **Algorithmes** (Début, Fin, Affectation, Condition, Boucle, Fin de boucle, Commande) forment un programme sur une diapo. Donnez à chaque bloc un nom unique dans son programme et indiquez les noms des blocs suivants (vrai et faux pour les branches). Les opérandes acceptent un nombre, une variable locale ou un canal préfixé par `$`. Une affectation peut publier son résultat sur un canal. Le bloc Début permet de réinitialiser, avancer pas à pas, reprendre ou suspendre et inspecter les variables. Voir l’exemple `algorithms`.

Le bloc Commande cible le Début du programme et permet de démarrer ou arrêter, de réinitialiser et de progresser pas à pas. La Fin de boucle revient au bloc Boucle pour réévaluer sa condition. Les flèches colorées visualisent le flux.

Les connecteurs carrés d’exécution se relient à la souris en mode création. Les conditions et boucles ont deux sorties Vrai/Faux. Les connecteurs de données permettent de lire les canaux gauche et droit et de publier une affectation vers tout widget compatible, par exemple une LED. Les blocs Fonction, Appel et Retour permettent un sous-programme avec argument, paramètre et valeur de retour facultatifs. Les variables du programme sont partagées entre les appels. La commande offre quatre vitesses : pas à pas, lent, normal et instantané. Le mode instantané limite le nombre d’instructions par image pour rester réactif.

Les blocs Temporisation et Attente d’événement suspendent le flux sans bloquer la présentation. Pour utilise une borne initiale, une borne finale inclusive et un incrément. Répéter jusqu’à teste la condition après le corps : reliez la sortie Faux au début du corps et Vrai à la suite. Interrompre et Continuer ciblent une boucle. Liste, Ajouter et Modifier un élément utilisent des indices à partir de zéro. Les expressions acceptent notamment `2*(x+1)`, `sqrt(x)`, `sin(pi/2)`, `min(a,b)`, `liste[0]`, `len(liste)` et les canaux `$nom`. Les points d’arrêt suspendent l’exécution avant un bloc ; l’historique permet de consulter les valeurs numériques enregistrées sans modifier les canaux. Pour créer une bibliothèque de fonctions, sélectionnez les blocs d’une fonction complète et exportez-les en widget `.evw` ; sélectionnez un bloc du programme de destination avant de réimporter le groupe, ses liens internes sont conservés et les noms en conflit sont renommés.

#### Logigrammes

La catégorie **Logigramme** de la bibliothèque propose les formes normalisées : **Début** et **Fin** en ovale, **Affectation** en rectangle, **Condition** en losange, **Entrée** et **Sortie** en parallélogramme. Reliez le bas d’une boîte au haut de la suivante ; la sortie **Faux** d’une condition part sur le côté, et un retour vers le haut dessine la boucle.

Un logigramme s’exécute comme un algorithme : ajoutez **Commande** pour le lancer pas à pas. **Entrée** range dans une variable une valeur saisie ou lue sur un canal ; **Sortie** écrit un résultat sur un canal. La case **Formes de logigramme** des propriétés change la présentation d’une boîte existante.

#### Grafcet

La catégorie **Grafcet** propose l’**Étape initiale**, l’**Étape**, la **Transition** et l’**Action**. Reliez étape, transition, étape, du haut vers le bas, et une action au côté de son étape.

Une transition est franchie quand toutes les étapes qui la précèdent sont actives, après le délai demandé, et que sa **Réceptivité** est vraie : une expression sur les canaux, telle que `marche && !arret` ou `niveau > 80`. Plusieurs étapes après une transition ouvrent des branches simultanées (double trait), et la transition suivante les attend toutes. Plusieurs transitions après une étape offrent un choix.

Une action écrit sur son canal tant que l’étape est active, ou le met à 1 ou à 0. L’étape active est verte, et son canal `programme.étape` vaut 1. Le grafcet tourne seul ; ajoutez **Commande**, du même programme, pour l’arrêter et le réinitialiser.

### Gestion de projet

Les widgets **Gantt** et **Kanban** partagent les tâches d’un projet enregistré dans la présentation. Créez un projet depuis leurs propriétés, puis ajoutez des tâches ou des groupes depuis une vue. Double-cliquez sur une tâche pour éditer son responsable, ses dates, son avancement, ses prédécesseurs et ses autres propriétés. La molette fait défiler une liste ou un tableau qui dépasse et zoome la vue sinon ; Maj+molette parcourt le Gantt dans le temps et Ctrl+molette zoome toujours. Le Kanban accepte le glisser-déposer entre colonnes et le classement par état, responsable, priorité ou groupe. La liste voisine ajoute des couloirs par responsable, priorité ou groupe : déposer une tâche dans un autre couloir change aussi cette valeur. Le Gantt permet de déplacer ou redimensionner une barre, de définir un planning initial et de relier deux tâches en faisant glisser le nom du prédécesseur vers le nom de la tâche suivante. Les dépendances fin-début sont vérifiées et recalculées en mode automatique. Les deux vues partagent la sélection et les modifications. Les canaux `<préfixe>_progress`, `_remaining`, `_late`, `_work` et `_milestones` alimentent les instruments et scripts. L’exemple `project-management` illustre un projet complet avec tableau de bord, planning, Kanban et revue de groupe. La couleur de la barre d’un groupe se choisit dans ses propriétés (**Couleur**, **Par défaut** pour revenir à la couleur d’origine).

## Applications

Evisto peut être utilisé comme un véritable environnement applicatif : une diapo peut servir de programme à part entière. **Applications > Configurer…** lui donne un nom, choisit la diapo et indique si elle s’ouvre avec la présentation. Chaque application s’ouvre dans un onglet, à côté de l’onglet **Présentation**. Un onglet montre les seuls widgets de sa diapo, sans la diapo autour, et fonctionne comme pendant une présentation : rien de la mise en forme ne peut y être modifié. Quand un Gantt, un Kanban, un script ou un formulaire est le seul widget de la diapo, il remplit l’onglet. Ce qui est saisi dans un onglet ne modifie pas la présentation : au premier enregistrement, un autre fichier est demandé, `<nom>-data.evo`, copie complète qui se souvient de sa présentation et reçoit les enregistrements suivants. Il s’ouvre sur n’importe quel poste ; quand la présentation a été modifiée après lui, il montre la présentation modifiée avec ses propres données (données des scripts, votes, projets). Les widgets d’onglets différents restent liés par leurs canaux, et les scripts des onglets ouverts continuent de tourner pendant qu’un autre est affiché. Avec **Démarrer en mode application**, la présentation s’ouvre sur ses seuls onglets, sans l’onglet **Présentation** ; **Applications > Mode normal** redonne accès à la mise en forme. Les **Ancrages** d’un widget (ses propriétés de comportement) mettent la diapo en page dans son onglet : un côté garde sa distance à ce bord, deux côtés opposés étirent le widget, aucun le laisse centré. Le plus simple est de partir d’une diapo libre au format de l’onglet. Une diapo ne sert qu’à une application. L’exemple `project-management` en déclare deux.

![Un planning de projet ouvert dans un onglet application](images/application-tabs.png)

![Les mêmes tâches sur le tableau Kanban](images/application-board.png)


**Applications > Modèles** ouvre les applications livrées (dossier `applications`). `project-management` : un Planning et un Tableau liés au même projet, dont les boutons, listes et recherche sont des widgets de la diapo. Pour faire de même, décochez l’habillage d’un Gantt ou d’un Kanban (`"chrome": false`) et donnez-lui un préfixe (`"commands": "plan"`) : il suit alors les canaux `plan_scale`, `plan_filter`, `plan_search`, `plan_group`, `plan_lanes` et les boutons `plan_add_task`, `plan_add_group`, `plan_edit`, `plan_baseline`, `plan_settings`.

**Taille fixe** garde aux widgets ancrés leur taille à l’écran : agrandir la fenêtre donne de la place aux widgets étirés, sans grossir les boutons.

Un texte de la forme `@CLÉ` (libellé, choix, nom d’application) s’affiche dans la langue choisie pour les textes, par défaut celle de l’interface (voir `translations`). Un **bouton** avec une **Icône** (`add`, `group`, `edit`, `delete`, `flag`, `settings`) est dessiné à plat. Pour supprimer une tâche ou un groupe, cliquez son nom puis **Supprimer** (préfixe `_delete`) ; sans sélection, c’est le groupe filtré. Les tâches d’un groupe supprimé sont conservées.

La présentation porte ses traductions : `"translations": {"fr-fr": {"APP_BOARD": "Tableau"}}` ; une clé absente prend l’anglais de la présentation, puis celui des fichiers `lang`.

Des boutons **Radio** peuvent aussi être une liste déroulante (`"style": "combo"`) ou un bouton qui ouvre une fenêtre de sélection (`"style": "window"`).

Quand la présentation déclare au moins deux langues, les widgets **Texte** et **Formulaire** ont un bouton **Traductions** : **Traduire** remplace le texte par une clé `@…`, puis chaque langue se saisit dans la même fenêtre.

Quand la présentation porte plusieurs langues, une liste à droite de la barre de raccourcis (ou des onglets) choisit celle des textes affichés.

Les langues d’une présentation se déclarent dans ses propriétés (**Traductions**) ; la fenêtre des widgets et la liste de la barre ne proposent que celles-là, et le fichier ne garde que les traductions saisies.

En mode application, une liste **Zoom** à côté de celle des langues règle la taille d’affichage : valeur de la liste, ou saisie au clavier de 10 à 400 % (validée par Entrée). En **Taille fixe**, réduire la fenêtre ne rétrécit plus les widgets : ce qui ne tient pas est coupé.

Un lien **Action** `lang:fr-fr` choisit la langue des textes ; `lang:fr-fr|plan.evo` ouvre ensuite cette présentation.

## Images génératives

Le widget **Génératif** dessine une image calculée par une règle, sans aucun fichier : fractale (ensemble de Julia), bruit, pavage de Truchet, particules, réaction-diffusion ou plante (L-system). **Paramètre A** et **Paramètre B** la modifient, réglés à la main ou par un canal (curseur, capteur, script) ; **Pleine échelle** est la valeur du canal qui vaut 1. La **Vitesse** 0 fige l’image. Pour la fractale, le bruit et la réaction-diffusion, **Combiné avec** ajoute un second moteur (bruit, fractale ou relief) : **Opération** le mélange, le multiplie, en prend la différence ou déforme la première image, et **Force** (0 à 1, ou un canal) en règle la part.

Une image qui reçoit un **Nom de l’image** (**Nom de passe** pour un shader) se réutilise ailleurs sous `gen:nom` : un widget Image la propose dans **Image générée**, et les scripts la lisent comme un fichier (`ui.image("gen:nom")`, images de `ui.shader` et `ui.mesh`). Elle suit les réglages du widget, même placé sur une autre diapo.

Des canaux peuvent aussi remplacer la **Finesse** (1 à 10), la **Vitesse** (0 à 10), la **Graine** et les couleurs (un texte `#RRGGBB`, ou une teinte de 0 à 1). Le canal de **Sortie** reçoit une mesure de l’image de 0 à 1 : luminosité moyenne (fractale, bruit, réaction-diffusion), part des tuiles retournées, part des trajets de particules dans le cadre, ou largeur de la plante.

**Paysage (2,5D)** dessine en perspective des montagnes, une vallée ou un canyon, fixes (**Vitesse** 0) ou survolés. **Paramètre A** devient **Relief**, **B** **Eau** ; **Altitude**, **Cap** et **Brouillard** règlent la caméra et l’air, chacun pouvant suivre un canal. Les couleurs sont celles des terres basses, des hauteurs et du ciel. Le canal **Données** reçoit un tableau de 64 hauteurs de 0 à 1 en travers de la vue, pour les scripts et les autres widgets (la ligne du milieu pour la fractale, le bruit et la réaction-diffusion).

**Fréquence d’images**, dans la bibliothèque (*Instruments*), affiche les images par seconde ; un **Canal** donne la valeur aux scripts et aux autres widgets.

Un widget **Caméra** peut aussi montrer une autre diapo : choisissez-la comme **Source**. La diapo continue de vivre et se voit en direct ; en présentation, un clic sur un interrupteur vu ainsi le bascule. Voir l’exemple **Caméra de quai**.

Le type **Shader (GPU)** du widget génératif exécute un shader de fragment : une fonction GLSL `vec4 shade(vec2 uv)`, modifiable dans les propriétés. Elle lit `param[0]` (temps, largeur, hauteur, graine), `param[1]` (paramètre A, paramètre B, détail) et `param[2]` à `param[4]` (les trois couleurs). Le shader d’une présentation ne s’exécute qu’une fois ses scripts autorisés. Voir l’exemple **Shaders**.

### Solide 3D

Le type **Solide 3D** dessine un cube, une sphère, un tore ou un relief en perspective.

![Cube, sphère, tore et relief](images/solids.png)

| Propriété | Effet |
|---|---|
| **Forme** | le solide |
| **Rotation**, **Inclinaison**, **Distance** | placent la caméra autour de lui ; chacune peut suivre un canal |
| **Vitesse** | fait tourner le solide ; 0 l’arrête |
| **Caméra** | en orbite, isométrique ou à la première personne |
| **Parcours** | remplace la caméra ; une étape par ligne |
| **Avancement** | de 0 à 1, à la main ou par un canal |
| **Lissage** | adoucit les mouvements le long du parcours |
| **Image** | posée sur le solide |
| **Code** | son propre shader ; voir [le shader d’un solide](PYTHON-API.fr.md#son-propre-shader) |

En présentation, cliquez sur le solide, puis :

| Caméra | Glisser | Bouton droit | Molette | Touches |
|---|---|---|---|---|
| Orbite | tourne | déplace | zoome | |
| Isométrique | déplace | déplace | zoome | flèches gauche et droite : un quart de tour |
| Première personne | regarde autour | regarde autour | | flèches ou ZQSD : avancer |

Une étape du parcours est une position `x y z`, suivie au besoin du point regardé. Celui-ci passe de la face au-dessus, en regardant le centre :

```
0 1 -6   0 0 0
6 2 0    0 0 0
0 4 6    0 0 0
```

Les scripts dessinent des solides avec [`ui.mesh` et `ui.scene3d`](PYTHON-API.fr.md#solides-3d).

### Carte graphique

Sur un ordinateur à deux cartes graphiques, **Préférences > Général > Carte graphique** choisit celle qu’Evisto utilise sous Vulkan (la plus puissante par défaut), à partir du prochain démarrage. Avec plusieurs cartes, **Tester** mesure les images par seconde de chacune.
