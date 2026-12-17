# Données : le guide

Onze façons de montrer des nombres : barres, courbes, camembert, nuage, tableau, graphique combiné, cascade, radar, entonnoir et carte de chaleur. Tout est fait par un seul widget, le **widget données**, sans aucun script.

![Données : le guide](guide-title.png)

## Avant de commencer

Ouvrez l'exemple dans Evisto et avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Les chiffres sont inventés. Les six premières diapos lisent les **fichiers CSV** du dossier `assets` ; les six dernières contiennent des tableaux **saisis dans la présentation**.

## 1. Barres

![Barres](guide-bars.png)

**Ce que l'on voit.** Les ventes trimestrielles de trois régions, en barres avec leurs valeurs.

**Comment c'est fait.** Un **widget données** lit le fichier `assets/sales.csv` : une ligne d'en-tête, puis une ligne par trimestre. La première colonne donne les repères de l'axe, et chacune des trois autres devient une **série**, donc une couleur. Les unités viennent des titres du fichier (`Europe (k€)`) : elles sont placées sur l'axe et dans la légende de chaque colonne.

**À essayer.** En mode création (**Ctrl+E**), double-cliquez sur le graphique : la fenêtre des données montre le tableau, les colonnes, le type de graphique et les réglages. Cochez *valeurs* pour écrire les chiffres sur les barres.

## 2. Barres empilées

![Barres empilées](guide-stacked.png)

Le même fichier, les mêmes colonnes : seule l'option *empilé* change. Les barres montrent maintenant le total de chaque trimestre et la part de chaque région. Un fichier peut alimenter autant de widgets que vous voulez.

## 3. Courbes sur des dates

![Courbes sur des dates](guide-line.png)

**Ce que l'on voit.** Une année de températures, matin et après-midi, en deux courbes.

**Comment c'est fait.** Le fichier a 365 lignes. La première ligne est le nom de la station, les titres sont sur la deuxième et les unités sur la troisième : le widget retrouve où commence le tableau. La première colonne contient des **dates**, qu'Evisto reconnaît et place sur un axe de temps (des mois, ici).

## 4. Camembert

![Camembert](guide-pie.png)

Une liste de noms et une part : une tranche chacun, avec son pourcentage et une légende.

## 5. Nuage de points

![Nuage de points](guide-scatter.png)

**Ce que l'on voit.** Un point par coureur : les heures d'entraînement par semaine, et le temps d'une course.

**Comment c'est fait.** Pour ce genre de graphique, la colonne de l'axe (`x_column`) n'est pas la première : les réglages prennent les heures d'entraînement pour l'axe horizontal, et le temps comme seule série. La tendance apparaît d'elle-même : plus on s'entraîne, plus on court vite.

## 6. Tableau

![Tableau](guide-table.png)

Le même fichier de ventes en tableau. Il prend les lignes qui tiennent dans son cadre : agrandissez le cadre pour en voir plus. Les unités sont dans les titres des colonnes.

## 7. Barres et courbe

![Barres et courbe](guide-combo.png)

**Ce que l'on voit.** Les commandes en barres, et la marge en courbe avec **sa propre échelle à droite**.

**Comment c'est fait.** Cette fois, il n'y a **aucun fichier** : les chiffres ont été tapés dans la fenêtre des données, et sont conservés dans la présentation (`data` dans le widget, avec `;` comme séparateur). Le type de graphique est *combiné*, et chaque série choisit sa façon d'être dessinée et son axe.

## 8. Cascade

![Cascade](guide-waterfall.png)

Chaque étape commence là où la précédente s'est arrêtée : l'argent entre (vert) et sort (rouge), et la dernière barre est le solde. Les montants négatifs descendent tout seuls.

## 9. Radar

![Radar](guide-radar.png)

Une branche pour chaque ligne du tableau (ici les qualités), un contour pour chaque colonne (ici les athlètes). Les deux profils se comparent d'un coup d'œil.

## 10. Entonnoir

![Entonnoir](guide-funnel.png)

Des visiteurs aux clients, étape par étape. La part de la première étape est calculée pour vous (37 %, 16 %, 6 %) : vous ne tapez que les nombres de personnes.

## 11. Carte de chaleur

![Carte de chaleur](guide-heatmap.png)

Un tableau de nombres coloré selon leur valeur : plus la couleur est forte, plus le nombre est grand. Ici, les visites d'une semaine heure par heure.

## Pour aller plus loin

- Double-cliquez sur un graphique en mode création et changez son type : les mêmes données deviennent un camembert, un tableau, un radar.
- Remplacez `assets/sales.csv` par un fichier à vous : une ligne d'en-tête, puis une ligne par ligne de données.
- Copiez un widget données sur une autre diapo et montrez une autre colonne du même fichier.
