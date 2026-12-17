# Un réseau d'idées : le guide

Une présentation qui est un réseau : quatre pôles, chacun avec ses satellites, et des flèches entre eux. Elle montre la **disposition en étoile**, avec ses centres et ses liens entre diapos. Chaque pôle raconte aussi, en quelques mots, une part de ce qu'Evisto sait faire.

![Un réseau d'idées : le guide](guide-title.png)

## Avant de commencer

Ouvrez l'exemple dans Evisto et avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

## 1. Le réseau

![Le réseau](guide-overview.png)

**Ce que l'on voit.** Quatre pôles, *Create*, *Present*, *Share* et *Automate*, chacun avec ses satellites, qui sont les grandes fonctions d'Evisto. Des flèches jaunes en tirets relient des diapos de pôles différents : par exemple *Shapes and drawings* mène à *Slides on a canvas*.

**À essayer.** Appuyez sur **C** pour voir tout le réseau. Cliquez sur un pôle pour le cadrer avec ses satellites. Avec **→** et **←**, parcourez l'exposé pôle après pôle : d'abord *Create* et ses quatre diapos, puis *Present*, et ainsi de suite.

**Comment c'est fait.**

- La disposition de la présentation est **Étoile**.
- Une diapo dont la propriété **Centre** est cochée est un pôle. Les diapos qui la suivent, jusqu'au prochain centre, se placent autour d'elle.
- Les liens entre pôles sont dessinés par la disposition elle-même.

## 2. Liens entre diapos

![Liens entre diapos](guide-satellite.png)

**Ce que l'on voit.** Un satellite est une diapo toute simple : un titre et une phrase (*Part of the Create star*), rien d'autre.

**À essayer.** Les flèches en tirets sont des **liens entre diapos** : chacun a une couleur, une largeur, un style de trait, une courbure et une tête à chaque bout (ici un ou deux triangles). En mode création, sélectionnez une diapo et appuyez sur **Relier à une autre diapo...** dans ses propriétés, puis cliquez sur la diapo visée.

**Comment c'est fait.** Dans le fichier, une diapo a `links` : une liste de `{"to": numéro de la diapo, "bend": ..., "color": ..., "dash": "dashed", "head_end": "triangle"}`. Ils montrent comment les idées s'appellent, sans aucun ordre.

## Pour aller plus loin

- Marquez une autre diapo comme centre : elle devient un pôle, et prend les diapos qui la suivent.
- Ajoutez un lien entre deux satellites, avec la courbure de votre choix.
- Essayez la disposition **Arbre** ou **Spirale** avec les mêmes diapos.
