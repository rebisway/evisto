# Exemples interactifs : le guide

Chaque diapo de cet exemple est un script Python qui dessine sur un canevas : de la géométrie dont on tire les points, de la physique résolue pas à pas, quelques images calculées en direct et deux petits jeux. Chaque section dit ce que montre la diapo, ce qu'il faut essayer et comment le script est fait.

![Exemples interactifs : le guide](guide-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Tous les scripts utilisent les mêmes quelques appels : `ui.begin_canvas` ouvre une zone de dessin dans ses propres unités, `ui.point` est un point que l'on peut tirer, `ui.polygon`, `ui.segment`, `ui.circle` et `ui.polyline` dessinent, `ui.slider`, `ui.checkbox` et `ui.button` sont les commandes, et `ui.dt()` donne le temps écoulé depuis l'image précédente.

## 1. Centres du triangle

![Centres du triangle](guide-triangle.png)

**Ce que l'on voit.** Un triangle ABC avec ses médianes, son cercle circonscrit et la droite d'Euler.

**À essayer.** Déplacez **A**, **B** et **C**. Cochez *Altitudes* et *Incircle*. Le centre de gravité G, le centre du cercle circonscrit O et l'orthocentre H restent toujours alignés, sur la droite d'Euler, quelle que soit la forme du triangle.

**Le script.**

- `A, B, C` sont trois couples ; `ui.point("A", A)` dessine un point déplaçable et renvoie sa nouvelle place : une seule ligne dessine et déplace.
- `meet(p, u, q, v)` donne l'intersection de deux droites définies par un point et une direction. G, O et H se construisent avec elle, à partir de `middle(p, q)` et `normal(p, q)`.
- Les cases à cocher sont rangées dans un dictionnaire, `show`, et la boucle qui les dessine leur donne leur nom.
- Un triangle aplati n'a pas de centres : le code teste l'aire avant de les tracer.

## 2. Pythagore

![Pythagore](guide-pythagoras.png)

**Ce que l'on voit.** Un triangle rectangle avec un carré sur chaque côté, et les aires écrites dans le texte au-dessus.

**À essayer.** Déplacez **A** et **B** le long des côtés de l'angle droit : où qu'ils soient, les deux petites aires s'additionnent pour donner la grande.

**Le script.**

- `square(p, q)` renvoie les quatre sommets du carré construit sur le segment `[pq]`, à sa droite.
- Une boucle trace les trois carrés avec `ui.polygon`, un remplissage tiré de la couleur avec une transparence (`color + "50"`), et `ui.label` au centre.
- Chaque point ne se déplace que le long de son côté : la nouvelle valeur est bornée par `min(max(...))`.
- Le texte est une f-string qui recalcule les sommes à chaque image.

## 3. Thalès

![Thalès](guide-thales.png)

**Ce que l'on voit.** Un triangle coupé par une droite parallèle à un côté, et un tableau de trois rapports.

**À essayer.** Déplacez **M** sur `[AB]` : la droite `(MN)` reste parallèle à `(BC)`, et les trois rapports restent égaux. Déplacez ensuite **A**, **B** ou **C**.

**Le script.**

- `along(p, q, t)` donne le point situé à la fraction `t` du chemin de `p` à `q` ; `M` et `N` viennent du même `k`, ce qui rend la droite parallèle.
- La souris peut tirer **M** n'importe où ; le script le projette sur `(AB)` et garde la fraction `k`.
- Le tableau est `ui.table("ratios", titres, [ligne], format="%.3f")`.
- Si deux sommets se rejoignent, le triangle revient à sa première position au lieu de diviser par zéro.

## 4. Lieu géométrique

![Lieu géométrique](guide-locus.png)

**Ce que l'on voit.** Un cercle, un point **F**, et la courbe tracée par la médiatrice du segment qui joint un point mobile **P** à **F**.

**À essayer.** Sortez **F** du cercle : l'ellipse devient une hyperbole. Changez **Radius** et **Speed**, ou décochez **Turn** pour arrêter **P**.

**Le script.**

- `foot(t)` calcule le point **M** où la médiatrice de `[PF]` coupe le rayon `OP`, par une formule fermée. Quand le dénominateur est proche de 0, le point est à l'infini et la fonction répond `nan`.
- `math.hypot(*F) < radius` choisit entre les deux formes : une ellipse est une `ui.polyline` fermée, une hyperbole est dessinée avec des points, car un trait joindrait ses deux branches.
- `ui.dt()` est le temps écoulé depuis l'image précédente : la vitesse ne dépend pas de l'ordinateur.

## 5. Coniques

![Coniques](guide-conics.png)

**Ce que l'on voit.** Une seule définition, `MF = e × MH` : la distance au foyer est une constante fois la distance à une droite, la directrice.

**À essayer.** Faites passer le curseur par 1 : ellipse, parabole, hyperbole. Le curseur s'arrête sur 1 pour que vous trouviez la parabole. Déplacez le foyer **F** et la directrice.

**Le script.**

- En coordonnées polaires autour du foyer, la courbe est `r = e d / (1 + e cos t)` : une boucle de 720 angles suffit.
- Un point trop lointain termine une branche : l'hyperbole est tracée en plusieurs morceaux séparés.
- Le point **M** va et vient avec `math.sin(ui.time())`, et ses distances au foyer et à la directrice sont tracées de deux couleurs.

## 6. Pendules

![Pendules](guide-pendulums.png)

**Ce que l'on voit.** Un pendule simple ou double, avec la trace de la masse du bas.

**À essayer.** Déplacez les masses, puis lâchez. Cochez **Double**, et partez deux fois presque du même endroit : les deux trajectoires se séparent vite. C'est le chaos. Ajoutez un peu de **Friction** pour le calmer.

**Le script.**

- `slopes(state)` renvoie les dérivées de l'état `[a, b, u, v]` (deux angles, deux vitesses angulaires) : les équations du mouvement du pendule.
- `advance(state, h)` est un pas de **Runge-Kutta 4**, une méthode qui reste précise avec des pas de quelques millisecondes.
- Huit petits pas sont faits à chaque image : `state = advance(state, ui.dt() / 8)`.
- `trace` garde les 600 dernières positions (`del trace[:-600]`) pour la courbe jaune. Une masse déplacée repart sans vitesse.

## 7. Ressorts

![Ressorts](guide-springs.png)

**Ce que l'on voit.** Douze masses sur une chaîne de ressorts, les deux bouts fixes.

**À essayer.** Tirez une masse, ou l'un des deux bouts rouges. Montez la raideur (**Stiffness**), baissez l'amortissement (**Damping**), décochez **Gravity** : la chaîne vibre en ondes.

**Le script.**

- `forces()` additionne le poids, l'amortissement et, pour chaque ressort, la traction de la **loi de Hooke** : une force proportionnelle à l'allongement, `stiffness * (d - rest)`. L'autre bout du ressort est tiré en sens inverse.
- Des ressorts raides sont instables avec de grands pas : 16 petits pas sont faits à chaque image.
- Chaque pas met à jour la vitesse d'abord, puis la place : l'énergie reste bornée.
- Chaque masse est un `ui.point` : en tirer une suffit à la retenir (`held`) pendant que les autres suivent.

## 8. Collisions

![Collisions](guide-collisions.png)

**Ce que l'on voit.** Des boules de tailles différentes dans une boîte. Les flèches sont leurs vitesses.

**À essayer.** Changez le nombre de boules (**Balls**). Avec un rebond (**Bounce**) de 1, l'énergie cinétique écrite sur la diapo reste la même ; baissez-le et regardez l'énergie diminuer à chaque choc. Cochez **Gravity**.

**Le script.**

- `fill()` place les boules au hasard sans aucun recouvrement, et abandonne après 5000 essais quand il n'y a plus de place.
- `collide(a, b)` traite un choc : la masse croît comme le carré du rayon, et l'impulsion `j` conserve la quantité de mouvement (et l'énergie quand le rebond vaut 1). Les boules sont écartées en proportion de leurs masses.
- Quatre pas sont faits à chaque image, pour que des boules rapides ne se traversent pas.

## 9. Orbites

![Orbites](guide-orbits.png)

**Ce que l'on voit.** Une étoile, et une planète qui part du point bleu avec la vitesse donnée par la flèche rouge.

**À essayer.** Déplacez la flèche : trop lente, la planète tombe près de l'étoile ; assez rapide, elle s'échappe. Le texte dit si l'énergie est négative (la planète reste) ou positive (elle part), et quelle serait la vitesse d'une orbite circulaire.

**Le script.**

- `pull(p)` est l'accélération vers l'étoile, `-GM / r³ × p`. La distance est limitée à 0,3 pour éviter une division par zéro.
- 20 pas de **Verlet** sont faits à chaque image : l'énergie ne dérive pas, une ellipse reste une ellipse.
- `trace` garde les 1500 dernières places ; un changement du départ ou de la flèche rappelle `launch()`.

## 10. Interférences

![Interférences](guide-interference.png)

**Ce que l'on voit.** Deux sources d'ondes circulaires, et la somme des ondes dans une image de cellules colorées.

**À essayer.** Déplacez les deux sources, changez la longueur d'onde (**Wavelength**), cochez ou décochez **Move**. Les ondes s'annulent là où la différence des trajets est un nombre demi-entier de longueurs d'onde, et s'ajoutent là où elle est entière.

**Le script.**

- L'image est une grille de 110 × 88 cellules, envoyée d'un seul appel, `ui.cells(...)`, avec une palette de 32 teintes du bleu foncé (creux) au bleu clair (crête).
- Les distances de chaque cellule aux deux sources sont calculées une fois et gardées (`distances`, `key`) : elles ne changent que si l'on déplace une source.
- À chaque image, chaque cellule n'a besoin que de la somme de deux sinus de ses distances et du temps, lus dans une table de 512 sinus : bien plus rapide que `math.sin` pour chaque cellule.
- `ui.begin_canvas(..., mouse=True)` laisse l'image suivre la souris.

## 11. Lentille

![Lentille](guide-lens.png)

**Ce que l'on voit.** Une lentille mince, ses deux foyers, un objet et l'image qu'elle en donne, avec les rayons qui la construisent.

**À essayer.** Rapprochez l'objet (la flèche verte) plus près que la distance focale : l'image devient virtuelle, comme avec une loupe. Décochez **Converging** pour une lentille divergente.

**Le script.**

- La formule de conjugaison `1/image − 1/objet = 1/F` donne la place de l'image : `inverse = 1 / F + 1 / x`. Une lentille divergente a une distance focale négative.
- Les rayons partent du sommet de l'objet à travers la lentille ; le texte dit si l'image est réelle ou virtuelle, et donne le grandissement (`X / x`).
- Si `inverse` est proche de 0, l'image est à l'infini et n'est pas tracée.

## 12. Ensemble de Julia

![Ensemble de Julia](guide-julia.png)

**Ce que l'on voit.** L'ensemble de Julia de `z → z² + c` : les points qui restent près de 0 quand on applique la fonction encore et encore. Les couleurs comptent les essais avant qu'un point s'éloigne.

**À essayer.** Déplacez le point **c**. Près du bord de l'ensemble de Mandelbrot, les images sont les plus fines. L'image se calcule quelques lignes par image : elle se construit, et la diapo reste fluide.

**Le script.**

- `count(z, k)` applique `z = z * z + k` jusqu'à 48 fois, et renvoie le nombre d'essais avant `|z|² > 4`, ou 0 si le point reste.
- L'image est un `bytearray` de 160 × 128 cellules, et une palette de 49 couleurs tirée de `colorsys.hsv_to_rgb`.
- `row` est la prochaine ligne à calculer ; quand `c` bouge, le travail reprend à la première ligne.

## 13. Jeu de la vie

![Jeu de la vie](guide-life.png)

**Ce que l'on voit.** Le jeu de la vie de Conway sur un damier de 48 × 38 cases dont les bords se rejoignent. Une cellule naît avec 3 voisines et survit avec 2 ou 3.

**À essayer.** Dessinez des cellules à la souris (cliquez une case vide pour dessiner, une case pleine pour effacer). Appuyez sur **Glider gun** : il lance un planeur tous les 30 pas. Essayez **R-pentomino** et **Random**, avancez pas à pas avec **Step**, changez la vitesse.

**Le script.**

- Les cellules vivantes sont un `set` de `(x, y)` : seules elles sont comptées, le damier peut être aussi grand qu'on veut.
- `step()` compte les voisines avec un dictionnaire, modulo la taille du damier.
- `shapes` contient les motifs sous forme de chaînes, `"O"` pour une cellule vivante, et `place(name)` en copie un sur le damier.
- `pen` retient si la souris dessine ou efface, pour qu'un glissement soit un seul geste.

## 14. Planche de Galton

![Planche de Galton](guide-galton.png)

**Ce que l'on voit.** Des billes tombent à travers des rangées de clous, rebondissent à gauche ou à droite, et s'entassent dans les cases. Une courbe montre la loi binomiale.

**À essayer.** Changez **To the right** : le tas penche. Montez le nombre de billes par seconde (**Balls per second**), puis appuyez sur **Empty**. Après quelques centaines de billes, les barres suivent la courbe, proche de la loi normale.

**Le script.**

- Chaque bille est une liste : sa rangée, sa colonne, la part du chemin faite et son prochain côté, tiré une fois avec `random.random() < p`.
- `due += rate * ui.dt()` compte les billes à lâcher ; la fraction attend l'image suivante, le débit est donc juste à toute vitesse.
- `bins` compte les billes de chaque case ; la courbe est la loi binomiale de `rows` et `p`, mise à l'échelle du nombre de billes.

## 15. Blocs qui tombent

![Blocs qui tombent](guide-blocks.png)

**Ce que l'on voit.** Un jeu dans une diapo : des pièces tombent, complétez des lignes entières pour les faire disparaître.

**À essayer.** Appuyez sur **Entrée** pour commencer. **Gauche** et **Droite** déplacent, **Haut** tourne, **Bas** accélère, **Espace** fait tomber, **P** met en pause. Les touches agissent tant que cette diapo est affichée ; **Page suivante** reprend l'exposé. Le meilleur score est enregistré avec la présentation, et **Music** joue l'air ancien.

**Le script.**

- `shapes` dessine chaque pièce dans un petit carré de texte (`"O"` est une case pleine) : la tourner revient à faire pivoter le carré.
- `bag` est une liste mélangée des sept formes : toutes sortent avant qu'aucune ne revienne.
- `state` vaut *ready*, *playing*, *paused* ou *over* ; la fonction de dessin fait une chose par état.
- `ui.key(...)` lit les touches ; `ui.tune(song)` joue des notes écrites `E5 B4:0.5` ; `ui.data` garde le meilleur score.

## 16. Casse-briques

![Casse-briques](guide-bricks.png)

**Ce que l'on voit.** Une raquette, une balle et six rangées de briques.

**À essayer.** Cliquez ou appuyez sur **Espace** pour lancer la balle. La souris ou les flèches déplacent la raquette. Videz le mur : le niveau suivant en a un en damier. Trois balles, puis le meilleur score est enregistré. Chaque rangée de briques a sa propre note.

**Le script.**

- `bricks` est un dictionnaire `{(colonne, rangée): couleur}` ; une brique touchée en est retirée, et `build()` construit le mur du niveau.
- `advance(ui, h)` déplace la balle pendant la durée `h` et traite les murs, la raquette (l'endroit touché change l'angle, et la balle gagne 1 % de vitesse) et les briques.
- `lost(ui)` retire une vie et joue un `ui.beep` grave ; le meilleur score va dans `ui.data["bricks_best"]`.

## Pour aller plus loin

- Changez un nombre dans un script (les masses, `GM`, la taille du damier) et regardez ce qui se passe.
- Copiez la structure d'une diapo (quelques variables `global`, une fonction `draw(ui)`, `ui.begin_canvas`) pour un sujet à vous.
- Ajoutez un curseur à une simulation : `ui.slider("Nom", valeur, minimum, maximum)` renvoie la nouvelle valeur.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
