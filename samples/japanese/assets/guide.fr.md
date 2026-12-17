# Les quatre saisons du Japon : le guide

Une présentation en japonais, où chaque saison est une image dessinée et animée par un script Python, suivie d'un graphique du climat de Tokyo et d'un quiz de lecture. Les images sont faites de polygones, de cercles et de lignes : **aucun fichier image** n'est utilisé.

![Les quatre saisons du Japon : le guide](guide-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Les textes sont en japonais. Les diapos sont disposées en *roue* : avancez avec les flèches, et utilisez la molette de la souris pour zoomer et dézoomer.

## 1. Printemps 春

![Printemps 春](guide-spring.png)

**Ce que l'on voit.** Des cerisiers en fleurs sur un ciel de nuit : un tronc, une branche, une lune, et des pétales qui tombent en tournant.

**À essayer.** Suivez un pétale : il tombe à son rythme, oscille de gauche à droite et semble tourner, comme vu de profil. Sous l'image, une liste des coutumes de la saison, en japonais.

**Le script.**

- L'image est dessinée à chaque image dans un canevas qui a ses propres unités (`ui.begin_canvas((-9, 9), (-5, 5), equal=False, background=...)`).
- L'arbre, ce sont deux lignes `ui.polyline` et cinq `ui.circle` pour les fleurs.
- `petals` est une liste de 45 tuples *(x, y, vitesse, phase)*, faite au départ avec `random.seed(4)` : les mêmes pétales à chaque fois, mais tous différents.
- Un pétale est une ellipse de huit points, tournée d'un angle qui croît avec `ui.time()` et aplatie par `abs(cos(...))` : le polygone est recalculé pour chaque pétale à chaque image.
- `% 11` ramène en haut un pétale qui est tombé.

## 2. Été 夏

![Été 夏](guide-summer.png)

**Ce que l'on voit.** Un ciel de nuit et des feux d'artifice.

**À essayer.** Cliquez dans le ciel : une fusée de plus part à l'endroit du clic. La diapo en tire aussi une toute seule environ chaque seconde.

**Le script.**

- `shells` contient les fusées : *(instant de départ, x, hauteur, couleur, nombre d'étincelles)*. À chaque image, l'âge d'une fusée (`t - start`) dit quoi dessiner : moins de 1 s, un point qui monte ; puis deux anneaux d'étincelles qui s'écartent et pâlissent, jusqu'à 3,2 s où elle est retirée.
- La fusée ralentit en montant : `1 - (1 - age) ** 2`. Les étincelles suivent `1 - exp(-2.2 a)` : vite d'abord, puis plus lentement, et un peu de pesanteur les fait descendre.
- La transparence s'écrit dans la couleur : un nombre hexadécimal à deux chiffres ajouté à `"#RRGGBB"`.
- `ui.begin_canvas(..., mouse=True)` et `ui.mouse()` donnent la place de la souris et l'état du bouton ; `held` garde l'état précédent pour qu'un clic fasse une seule fusée.

## 3. Automne 秋

![Automne 秋](guide-autumn.png)

**Ce que l'on voit.** La pleine lune des récoltes derrière les herbes de susuki, et des feuilles d'érable portées par le vent.

**À essayer.** Regardez les herbes : le pied de chaque brin ne bouge pas, et la pointe se penche avec une vague de vent qui parcourt le champ.

**Le script.**

- Un brin est une courbe de neuf points dont l'inclinaison croît comme le carré de la hauteur : `lean * (k / 8) ** 2`.
- L'inclinaison est `0.5 + 0.35 * sin(t * 1.3 + phase + x * 0.3)` : la partie `x * 0.3` fait voyager la vague d'un brin au suivant.
- `maple(x, y, size, angle)` renvoie le contour d'une feuille à cinq pointes, en alternant un grand et un petit rayon.
- Chaque feuille traverse l'écran avec `% 20` et oscille de haut en bas avec un sinus.

## 4. Hiver 冬

![Hiver 冬](guide-winter.png)

**Ce que l'on voit.** Le mont Fuji sous la neige. Les flocons proches sont plus gros et tombent plus vite que les lointains.

**À essayer.** Comparez la vitesse de deux flocons de tailles différentes : c'est l'effet de profondeur.

**Le script.**

- Chacun des 130 flocons a une profondeur `depth` entre 0 (loin) et 1 (près). Elle règle à la fois la vitesse, `0.5 + depth`, et la taille, `2 + 4 * depth`.
- La montagne est un trapèze, le sommet blanc un polygone à bord irrégulier, la neige du sol un autre polygone.
- `ui.dot(place, couleur, taille)` dessine chaque flocon ; le petit balancement est `0.3 * sin(t + y)`.

## 5. Climat de Tokyo 東京の気候

![Climat de Tokyo 東京の気候](guide-climate.png)

**Ce que l'on voit.** Les moyennes mensuelles de Tokyo, de 1991 à 2020, en barres : la température, ou la pluie.

**À essayer.** Passez de **気温** (température) à **降水量** (précipitations). Le texte sous le graphique donne le maximum et le minimum. Il pleut plus en automne que pendant la saison des pluies.

**Le script.**

- `TEMPERATURE` et `RAIN` sont deux listes de douze nombres ; `shown` dit laquelle est tracée.
- `ui.radio("##shown", shown, [...], inline=True)` met les deux choix sur une ligne.
- `ui.begin_chart(..., x_label="月", legend=False)` et `ui.bars("値", valeurs, MONTHS, color=...)` dessinent le graphique.
- `max(range(12), key=lambda i: values[i])` trouve le mois du maximum, sans boucle à écrire.

## 6. Quiz de lecture 読み方クイズ

![Quiz de lecture 読み方クイズ](guide-quiz.png)

**Ce que l'on voit.** Un mot en kanji, trois lectures possibles, et une note à la fin.

**À essayer.** Choisissez la lecture de chaque mot : 桜, 花火, 紅葉... La réponse est donnée aussitôt. Après le huitième mot, la note s'affiche, et **もう一度** recommence avec les mots dans un autre ordre.

**Le script.**

- `WORDS` est une liste de paires *(kanji, lecture)*. `random.sample(WORDS, len(WORDS))` la mélange.
- `ask()` construit les trois choix : deux mauvaises lectures prises aux autres mots, et la bonne, puis `random.shuffle`.
- `big(ui, text, size)` affiche un grand texte : un petit canevas dont `ui.label` peut avoir n'importe quelle taille. `ui.text` écrit à une taille fixe.
- `answer is None` empêche un second clic de changer la note.

## Pour aller plus loin

- Changez les couleurs ou le nombre de pétales, de feuilles et de flocons : ce sont les premières lignes de chaque script.
- Ajoutez des mots à `WORDS` dans le quiz.
- Ajoutez une cinquième image, pour la saison des pluies, avec des traits qui tombent pour la pluie.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
