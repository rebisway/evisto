# Exemples Python : le guide

Douze scripts courts pour apprendre : un bouton, un quiz, un minuteur, des courbes, un jeu de hasard, un tri, des graphiques et un oiseau qui vole. Chacun est un **widget script** dans sa diapo : lisez-le, lancez-le, modifiez-le.

![Exemples Python : le guide](guide-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

En mode création, sélectionnez un script et regardez son code dans la fenêtre **Scripts Python** : la section **Test** le met en pause ou enregistre une image, pour le lire ligne par ligne. Les diapos vont du plus simple au plus riche, du premier bouton aux images.

## 1. Hello, button

![Hello, button](guide-hello.png)

**Ce que l'on voit.** Un bouton et un compteur : le plus petit des scripts vivants.

**À essayer.** Cliquez sur le bouton, puis ouvrez le journal avec **Ctrl+L** : chaque clic a écrit une ligne.

**Le script.**

- Evisto appelle `draw(ui)` à chaque image. Les éléments se dessinent par des appels sur `ui`, dans l'ordre, du haut vers le bas.
- `clicks` est une variable **globale** : elle garde sa valeur d'une image à l'autre, à condition que `draw` la déclare `global` avant de la modifier.
- `ui.button("Click me")` renvoie `True` pendant l'image où l'on clique : `if ui.button(...)` suffit pour réagir.
- `ui.same_line()` place l'élément suivant sur la même ligne ; `print()` écrit dans le journal.

## 2. Quiz

![Quiz](guide-quiz.png)

**Ce que l'on voit.** Une question, une liste de réponses et un bouton **Check**, puis **Next**.

**À essayer.** Choisissez une réponse et appuyez sur **Check** : la réponse est corrigée aussitôt, en vert ou en rouge, et la bonne est donnée quand vous vous trompez. La note apparaît après la dernière question.

**Le script.**

- `QUESTIONS` est une liste de tuples `(question, réponses, numéro de la bonne)` : pour changer le quiz, changez la liste.
- `number`, `choice`, `checked` et `score` sont l'état du quiz, gardé d'une image à l'autre.
- `ui.combo("##answer", choice, answers)` est une liste déroulante ; le `##` cache son libellé.
- `score += choice == right` ajoute 1 quand la comparaison est vraie, 0 sinon.

## 3. Compte à rebours

![Compte à rebours](guide-countdown.png)

**Ce que l'on voit.** Un minuteur pour un exercice, avec une barre de progression qui descend.

**À essayer.** Choisissez les minutes, appuyez sur **Start**, puis **Pause** et **Start** de nouveau : le temps déjà passé est conservé. Les dix dernières secondes passent au rouge.

**Le script.**

- `ui.time()` est le temps en secondes. Le script garde `start` (l'instant du dernier départ) et `spent` (ce qui a été compté avant les pauses) : `elapsed = spent + (ui.time() - start)`.
- Le curseur n'est affiché que lorsque le minuteur est arrêté : la durée ne peut pas changer pendant que le temps court.
- Le texte s'écrit avec une f-string : `f"{int(left) // 60}:{int(left) % 60:02d}"`.

## 4. Traceur

![Traceur](guide-plotter.png)

**Ce que l'on voit.** Une courbe choisie dans une liste, avec deux paramètres **a** et **b**.

**À essayer.** Choisissez une autre fonction et bougez les curseurs.

**Le script.**

- `FUNCTIONS` est un dictionnaire de `lambda` : pour ajouter une fonction, ajoutez une ligne, et son nom apparaît dans la liste.
- `ui.plot(valeurs, positions, color=..., height=...)` trace une courbe en un seul appel. `height=0.45` est une fraction de la largeur de l'élément.
- Les 201 points entre -5 et 5 se fabriquent avec une liste en compréhension : `[-5 + i / 20 for i in range(201)]`.

## 5. Série de Fourier

![Série de Fourier](guide-fourier.png)

**Ce que l'on voit.** Un signal carré construit en additionnant des sinus.

**À essayer.** Montez le nombre de termes (**terms**), ou cochez *add the terms one by one* pour les voir arriver. Avec 25 termes, le signal est presque carré, avec de petites ondulations aux sauts.

**Le script.**

- Seuls comptent les harmoniques impairs : `(4/π) × sin(kx) / k` pour `k = 1, 3, 5...`.
- Une ligne les additionne : `sum(math.sin((2 * k + 1) * x) / (2 * k + 1) for k in range(terms))`.
- En animation, `terms = 1 + int(ui.time() * 2) % 25` ajoute deux termes par seconde et repart après 25.

## 6. Projectile

![Projectile](guide-projectile.png)

**Ce que l'on voit.** La trajectoire d'une balle lancée avec un angle, avec la portée, la hauteur et la durée du vol.

**À essayer.** Choisissez un angle et une vitesse, puis appuyez sur **Throw** : la trajectoire se dessine pendant que la balle vole. À 45°, la portée est la plus grande.

**Le script.**

- Les formules de la parabole donnent la durée `2 v sin(a) / g`, la portée `v² sin(2a) / g` et le sommet `(v sin a)² / 2g`.
- `launched` garde `ui.time()` au moment du lancer ; le temps atteint est `min(flight, ui.time() - launched)` : la trajectoire s'allonge et s'arrête à l'atterrissage.

## 7. Vote à main levée

![Vote à main levée](guide-poll.png)

**Ce que l'on voit.** Un bouton par réponse, et les résultats en barres.

**À essayer.** Cliquez sur les boutons : chacun est un vote. **Clear** remet le compte à zéro.

**Le script.**

- Les boutons sont faits dans une boucle : `ui.button(f"{name}##vote{i}")`. Le texte après `##` n'est pas affiché, mais distingue les boutons.
- `votes[:] = [0] * len(OPTIONS)` remplace le contenu de la liste elle-même : `global` n'est pas nécessaire.
- `ui.progress(fraction, texte)` dessine chaque barre ; `max(1, sum(votes))` évite une division par zéro.

## 8. Convertisseur d'unités

![Convertisseur d'unités](guide-units.png)

**Ce que l'on voit.** Une valeur, une grandeur (longueur, masse, vitesse) et deux unités.

**À essayer.** Tapez `100`, choisissez *speed*, de `km/h` vers `mph`. La virgule est acceptée comme le point. Tapez un mot : le script répond qu'il veut un nombre.

**Le script.**

- `UNITS` donne, pour chaque unité, sa valeur dans la première unité de son groupe : convertir, c'est `valeur × de / vers`.
- `ui.input("value", text)` renvoie le texte tapé ; `float(...)` dans un `try` rattrape ce qui n'est pas un nombre.
- Les groupes n'ont pas le même nombre d'unités : les choix sont ramenés avec `min(source, len(names) - 1)`.

## 9. Tirage au sort

![Tirage au sort](guide-random.png)

**Ce que l'on voit.** Une liste de noms où tirer au sort, et des dés qui montrent la loi des grands nombres.

**À essayer.** Changez les noms, appuyez sur **Pick one**. Appuyez plusieurs fois sur **Roll 100 dice** : la courbe de la moyenne se rapproche de 3,5.

**Le script.**

- `names.split(",")` coupe le texte aux virgules ; `n.strip()` retire les espaces, et les noms vides sont écartés.
- `random.choice(people)` en tire un ; `random.randint(1, 6)` lance un dé.
- `means` est la moyenne des `i` premiers lancers pour chaque `i` ; `ui.plot(means)` la trace, et `statistics.mean` donne la moyenne finale.

## 10. Tri à bulles

![Tri à bulles](guide-sort.png)

**Ce que l'on voit.** Une liste de 40 nombres dessinée comme une courbe, triée une comparaison à la fois.

**À essayer.** Appuyez sur **Shuffle**, changez la vitesse. Chaque passe amène la plus grande valeur restante au bout de la liste.

**Le script.**

- `step()` fait une comparaison : deux voisins dans le mauvais ordre échangent leurs places. Elle renvoie `False` quand la liste est triée.
- L'animation n'utilise pas `sleep` : à chaque image, `while now - last > 1.0 / speed` exécute autant de pas que le temps écoulé en demande.
- Après un long arrêt, `last` est ramené à `now` : le script ne se précipite pas pour rattraper son retard.

## 11. Graphiques

![Graphiques](guide-charts.png)

**Ce que l'on voit.** Trois sortes de graphiques, choisies dans une liste : des courbes avec légende, des barres avec des points, et un camembert.

**À essayer.** Choisissez-les tour à tour. Dans *Lines*, changez l'amplitude : les courbes bougent avec le temps.

**Le script.**

- Chaque courbe se place entre `ui.begin_chart(...)` et `ui.end_chart()` ; `begin_chart` renvoie `False` quand le graphique n'est pas visible, d'où le `if`.
- `ui.shade` et `ui.line` avec le **même nom** partagent une seule entrée de légende.
- `ui.bars`, `ui.scatter` et `ui.line` peuvent se mêler dans un graphique ; `ui.pie(libellés, valeurs, format="%.0f %%")` se suffit à lui-même.

## 12. Images

![Images](guide-pictures.png)

**Ce que l'on voit.** Un oiseau qui suit la souris, et le fichier de ses quatre positions.

**À essayer.** Bougez la souris dans la zone noire. Cliquez sur les quatre petits oiseaux du bas : ils chantent.

**Le script.**

- `ui.sprite(fichier, place, width=..., part=(colonne, rangée, colonnes, rangées))` dessine une partie d'une image : ici une image contient les quatre positions, et `part=(ui.time() * 10, 0, 4, 1)` parcourt les colonnes toute seule.
- L'oiseau avance d'une part de la distance vers la cible à chaque image, `pull = min(1.0, 3 * ui.dt())`, ce qui donne un mouvement doux à toute cadence.
- `flip` le retourne, `angle` l'incline. `ui.image(fichier, button=True)` fait du fichier entier un bouton, et `ui.tune(...)` joue des notes.

## 13. Des boutons sur la diapo

![Des boutons sur la diapo](guide-buttons.png)

**Ce que l'on voit.** Une roue dessinée par un script, et trois boutons dessous : plus lent, inverser, plus vite.

**À essayer.** Pendant l'exposé, cliquez sur les trois boutons. En mode création, sélectionnez-en un : son **Lien** est **Action d'un script**, avec le nom `slower`, `reverse` ou `faster`.

**Le script.**

- Les boutons ne font pas partie du script : ce sont de simples formes de la diapo. N'importe quel widget peut en être un, une image ou un objet aussi.
- `ui.action("faster")` vaut `True` une fois après chaque clic sur la forme dont l'action est `faster`.
- La vitesse est gardée dans `ui.data` : elle reste la même quand vous revenez sur la diapo.

## Pour aller plus loin

- Ajoutez une fonction au traceur, ou une unité au convertisseur : une ligne chacun.
- Changez les questions du quiz, puis ajoutez une note gardée dans `ui.data`.
- Combinez deux exemples : un minuteur qui affiche un graphique des réponses.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
