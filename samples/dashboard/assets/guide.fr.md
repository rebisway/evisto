# Tableau de bord : le guide

Une salle de contrôle dont les chiffres et les couleurs changent en direct : quatre tuiles qui virent au rouge au-dessus d'une limite, un graphique qui suit un fichier, et une ligne de nouvelles. Il n'y a **aucun script** : des champs, des conditions et un widget données font tout.

## Avant de commencer

Ouvrez l'exemple dans Evisto et avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Le bouton en haut de la première diapo ouvre ce guide.

## 1. Les tuiles

![Les tuiles](guide-tiles.png)

**Ce que l'on voit.** Quatre tuiles (processeur, mémoire, disque, temps de réponse) et une ligne pour la dernière nouvelle. Une tuile est verte quand tout va bien et **rouge quand sa valeur dépasse la limite**.

**Comment c'est fait.** Il n'y a aucun script.

- Les nombres sont des **champs** dans les textes : `**{{cpu|--}}** %` affiche la valeur nommée `cpu`, ou `--` tant qu'il n'y en a pas.
- La couleur est choisie par **deux formes superposées**. Chacune a une condition dans **Visible si** : la rouge `cpu >= 90`, la verte `cpu < 90`. Seule celle dont la condition est vraie est dessinée.
- Les limites sont dans les conditions : 90 pour le processeur, 85 pour la mémoire, 80 pour le disque, 500 pour le temps de réponse. Changez-les dans les propriétés des formes.
- Les valeurs vivent dans les données de la présentation (`script_data` dans le fichier, le `ui.data` des scripts), enregistrées avec elle.

## 2. Le graphique

![Le graphique](guide-chart.png)

**Ce que l'on voit.** Les visites de la journée, heure par heure, en aire, et le total en dessous.

**Comment c'est fait.** Un **widget données** lit `assets/visits.csv` (une ligne `Hour,Visits`, puis une ligne par heure). Quand le fichier change, le graphique suit. Le total est un champ, `{{visits|--}}`.

## 3. La tenir à jour

![La tenir à jour](guide-howto.png)

Les valeurs peuvent venir de l'extérieur, pendant que la présentation est ouverte. Dans les préférences (**Ctrl+,**), cochez **Laisser un assistant piloter Evisto**. Puis, depuis un terminal :

```
evisto --set cpu=93 memory=61
evisto --set "note=Sauvegarde terminée"
```

La tuile rouge apparaît aussitôt, et la ligne de nouvelles change. Un programme à vous peut faire de même à intervalles réguliers, et un assistant peut suivre les instructions du guide `docs/MCP.fr.md`.

## Pour aller plus loin

- Ajoutez une cinquième tuile : copiez une tuile, changez son nom et sa limite.
- Changez une limite : modifiez la condition des deux formes d'une tuile (`cpu >= 90` et `cpu < 90`).
- Alimentez les valeurs depuis un programme à vous avec `evisto --set`.
