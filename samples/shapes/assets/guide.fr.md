# Formes et dessins : le guide

Les outils pour dessiner dans Evisto, sans aucun script : la bibliothèque de formes, les contours, le texte dans les formes, les formes libres, les connecteurs, les formes combinées, et les dessins SVG et DXF que l'on peut même séparer en formes.

![Formes et dessins : le guide](guide-title.png)

## Avant de commencer

Ouvrez l'exemple dans Evisto et avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

## La bibliothèque

![La bibliothèque](guide-title.png)

**Ce que l'on voit.** Les vingt-cinq formes de la bibliothèque, chacune avec son nom.

**À essayer.** En mode création (**Ctrl+E**), appuyez sur **+ Forme** pour ouvrir la bibliothèque et ajouter une forme à une diapo. Les proportions de la plupart des formes (la pointe d'une étoile, le coin d'un rectangle) se changent dans leurs propriétés.

**Comment c'est fait.** Un **widget forme** a un genre (`rectangle`, `ellipse`, `star`...), un remplissage, un contour et, si vous voulez, un texte.

## 1. Contours

![Contours](guide-strokes.png)

Plein, en tirets ou en pointillés, fin ou épais. Les tirets suivent la **largeur du trait**, et se raccordent autour des formes fermées : regardez l'étoile. Le style, la largeur et la couleur sont des propriétés de toute forme.

## 2. Du texte dans les formes

![Du texte dans les formes](guide-text.png)

**Ce que l'on voit.** Un petit organigramme : une idée, une case, une question, une boucle et une réponse.

**À essayer.** Parcourez-le avec les flèches : chaque case est une étape de l'exposé. Le texte d'une forme est centré et à la ligne, et la forme peut être de n'importe quel genre : une ellipse, un losange, un nuage.

## 3. Formes libres

![Formes libres](guide-free.png)

**Ce que l'on voit.** Trois outils qui dessinent toutes les autres formes : le **polygone**, la **courbe** et le **crayon**.

**À essayer.** Avec **+ Forme**, choisissez l'un d'eux. Cliquez pour poser les points, double-cliquez pour finir. Cochez **Modifier les points** pour en déplacer un, en ajouter un (cliquez entre deux points) ou le supprimer (**Suppr**). Un polygone, une étoile ou une ellipse peuvent aussi être **convertis en points**.

## 4. Connecteurs et têtes

![Connecteurs et têtes](guide-connectors.png)

**Ce que l'on voit.** Un schéma dont les traits suivent les cases, et six sortes de têtes de flèche.

**À essayer.** En mode création, déplacez une case : ses traits suivent. Pour faire un connecteur, choisissez **+ Forme**, puis *Connecteur*, et tirez d'un widget à l'autre. Amenez une extrémité près du milieu d'un côté pour l'y attacher. Les têtes (triangle, stealth, ouverte, cercle, losange, barre) sont dans les propriétés du trait.

## 5. Formes combinées

![Formes combinées](guide-combined.png)

**Ce que l'on voit.** Six résultats de la combinaison de formes fermées : union, différence, intersection, exclusion, décalage et trous.

**À essayer.** Sélectionnez plusieurs formes fermées, faites un clic droit et choisissez **Combiner les formes** : le résultat est une seule forme libre, avec des trous s'il y en a. **Décaler le contour**, dans les propriétés, agrandit ou rétrécit une forme : c'est ce qui a donné l'étoile du milieu de la deuxième rangée.

## 6. Dessins SVG

![Dessins SVG](guide-svg.png)

**Ce que l'on voit.** Un paysage de nuit avec une fusée, tiré d'un fichier SVG.

**À essayer.** Zoomez sur les hublots de la fusée : le dessin reste net à toutes les tailles, avec ses couleurs et ses dégradés.

**Comment c'est fait.** Un **widget dessin** (**+ SVG/DXF**) renvoie à un fichier du dossier `assets`, ici `assets/night.svg`. L'image entière est un seul élément.

## 7. Une seule couleur

![Une seule couleur](guide-colour.png)

Un fichier, trois aspects. La propriété **Une seule couleur** (`tint`) remplace toutes les couleurs d'un dessin ; ses trous demeurent. Un dessin tout noir devient blanc aussitôt : on ne le verrait pas sur une diapo sombre.

## 8. Plans DXF

![Plans DXF](guide-dxf.png)

**Ce que l'on voit.** Le plan d'une bride : les calques avec leurs couleurs et leurs tirets, les axes, les hachures, un bloc et ses textes.

**Comment c'est fait.** Un fichier DXF d'un logiciel de DAO se lit comme un SVG. *Traits fins* règle la largeur des traits. Dans le thème clair, le blanc devient sombre.

## 9. Séparer en formes

![Séparer en formes](guide-split.png)

Cette fusée était un SVG : **Séparer en formes** (clic droit) a fait une forme libre de chacune de ses parties. Chaque partie peut maintenant être déplacée, recolorée, ou avoir ses points modifiés.

## 10. Se déplacer

![Se déplacer](guide-moving.png)

Un rappel des touches de l'exposé : **↑** plus près (l'exposé entier, une diapo, un élément), **↓** un niveau en arrière à la fois, **→** étape suivante, **←** étape précédente, **C** tout l'exposé, recentré.

## Pour aller plus loin

- Dessinez votre propre schéma avec **+ Forme** : trois cases et deux connecteurs.
- Ouvrez le dessin `rocket.svg`, séparez-le en formes et recolorez la flamme.
- Combinez deux formes en un logo.
