# Visite d'Evisto : le guide

La visite guidée est une présentation faite avec Evisto, et elle montre un peu de tout : la roue et la caméra, le texte riche, le code, les images, la mise en avant, les transitions, les formes, le Python en direct, les liens. Ce guide la parcourt par thème et dit comment chaque effet est fabriqué, pour que vous puissiez faire pareil.

![Visite d'Evisto : le guide](guide-title.png)

## Avant de commencer

Ouvrez l'exemple dans Evisto et avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

La visite n'a aucun script à autoriser, sauf la diapo *Python en direct*.

## 1. La roue et la caméra

![La roue et la caméra](guide-title.png)

**Ce que l'on voit.** Chaque diapo est un disque sur une roue, et tout l'exposé est une grande image que la caméra parcourt.

**À essayer.**

- Dézoomez avec la molette de la souris pour voir tout l'exposé, cliquez sur une diapo pour la cadrer, cliquez encore pour viser un élément.
- **←** et **→** parcourent les diapos *et* leurs éléments, dans l'ordre. **↑** et **↓** passent entre l'ensemble de l'exposé, une diapo et un élément.
- **C** montre tout l'exposé.

**Comment c'est fait.** Les diapos n'ont pas de position propre : c'est la **disposition** de la présentation qui les place. La diapo 8, *Layouts*, donne les choix : roue, chemin en S, ligne, grille, ou libre (déplacez les diapos où vous voulez, en mode création). Les diapos peuvent être des disques, des carrés ou rien du tout.

## 2. Du texte en Markdown

![Du texte en Markdown](guide-markdown.png)

**Ce que l'on voit.** Des titres, du gras, de l'italique, du code, des liens, des listes, des citations et un tableau, avec une image autour de laquelle le texte s'écoule.

**À essayer.** Zoomez sur le texte : il reste net, et les lignes se coupent aux mêmes mots à toutes les tailles. La diapo 3 ajoute des tableaux, des listes numérotées et une note de bas de page que l'on ne lit qu'en zoomant.

**Comment c'est fait.** Un **widget texte** contient du Markdown. L'image est une balise HTML dans le texte, `<img src="assets/chart.png" align="left" width="38%">` : `align` la met à gauche ou à droite et le texte s'écoule autour. La diapo 14 ajoute les **styles de texte** (changez un texte, et tous les textes du même style suivent).

## 3. Du code source

![Du code source](guide-code.png)

**Ce que l'on voit.** Un morceau de Python en couleurs, et quatre autres langages sur la diapo suivante.

**À essayer.** Zoomez sur le code. Changez le thème avec le bouton clair/sombre de la barre d'outils : les couleurs suivent.

**Comment c'est fait.** Un **widget code** a un langage et une taille. Les couleurs existent pour dix langages, dont C++, Rust, JavaScript, SQL, JSON, shell et Python. La mise en page est conservée : indentation et retours à la ligne.

## 4. Plusieurs langages

![Plusieurs langages](guide-languages.png)

Quatre widgets code sur une diapo, chacun dans son langage et légèrement tourné, comme des feuilles sur une table.

## 5. Images, widgets inclinés

![Images, widgets inclinés](guide-images.png)

**Ce que l'on voit.** Une image rognée, tournée et mise en perspective, puis, sur la diapo suivante, des widgets inclinés à n'importe quel angle sur une table.

![Sur la table](guide-table.png)

**À essayer.** Cliquez sur un widget incliné : la caméra tourne pour le montrer droit. En mode création, saisissez la poignée de rotation d'un widget : **Maj** tourne par pas de 15°. Un texte incliné reste net à tous les zooms.

**Comment c'est fait.** Chaque widget a un angle (`angle` dans le fichier), et un widget image peut être rogné et mis en perspective depuis ses propriétés.

## 6. Mise en avant et transitions

![Mise en avant et transitions](guide-highlight.png)

**Ce que l'on voit.** Cliquez sur un élément : il passe **devant**. Le reste de l'exposé s'estompe, l'élément est posé sur une carte avec une ombre, et peut recevoir un cadre ou une lueur.

![Transitions](guide-transitions.png)

**À essayer.** Cliquez hors des diapos pour ramener tout l'exposé. Sur la diapo *Transitions*, parcourez les étapes : vol de caméra (par défaut), fondu enchaîné, page glissante, carte qui tourne, plongée. La dernière phrase a aussi une **apparition** : cachée jusqu'à son étape, elle monte ensuite dans la vue. Tout widget peut le faire, depuis ses propriétés.

**Comment c'est fait.** L'aspect de la mise en avant est une propriété de la présentation (assombrissement, ombre, cadre, lueur, zoom, flou), et un élément peut avoir la sienne. Une transition se règle pour tout l'exposé, pour une diapo ou pour un élément.

## 7. Formes et dessins

![Formes et dessins](guide-shapes.png)

**Ce que l'on voit.** Vingt formes, pleines, en tirets ou en pointillés, avec un texte à l'intérieur, et trois outils qui dessinent toutes les autres : le **polygone**, la **courbe** et le **crayon**. La diapo suivante montre des dessins SVG et DXF.

**Comment c'est fait.** Un **widget forme** a un genre, un remplissage, un contour et un texte. L'exemple `shapes` va plus loin.

## 8. Python en direct

![Python en direct](guide-python.png)

**Ce que l'on voit.** Une onde dont la fréquence et la forme sont réglées par le spectateur, et un compteur.

**À essayer.** Bougez le curseur, choisissez une autre onde, cochez *Animate*, cliquez sur le bouton.

**Comment c'est fait.** Un **widget script** contient du code Python avec une fonction `draw(ui)`, appelée à chaque image. Il faut Python 3.12 ou plus récent sur l'ordinateur. Les exemples `python-examples`, `forms` et `interactive` en sont pleins.

## 9. Liens

![Liens](guide-links.png)

**Ce que l'on voit.** Un élément avec un lien : une page web, un fichier, ou une commande qui lance une démonstration.

**À essayer.** **Alt+clic** sur un élément pour suivre son lien. Laissez la souris dessus : une infobulle apparaît. Un lien vers un fichier Markdown (`.md`) l'ouvre dans une fenêtre d'Evisto, comme ce guide.

**Comment c'est fait.** Chaque widget a un **lien** (aucun, adresse, fichier, commande ou présentation) et une **infobulle**, dans ses propriétés.

## 10. Écran du présentateur et écriture

Sur un second écran, l'**écran du présentateur** montre le temps écoulé et l'heure, l'étape en cours et la suivante, et vos notes en gros caractères. Le public ne voit que la roue. Pendant que vous écrivez, l'**orthographe** et la **grammaire** sont vérifiées au fil de la frappe, avec des suggestions au clic droit ; la langue des textes est une propriété de la présentation.

## Pour aller plus loin

- Ouvrez les propriétés de la présentation et passez la disposition en **Grille**, puis en **Libre**.
- Sélectionnez un widget et changez son angle, sa mise en avant ou sa transition.
- Commencez un exposé à vous avec *Fichier > Nouveau depuis un modèle*.
