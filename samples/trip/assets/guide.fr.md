# Préparer un voyage : le guide

Un voyage préparé sur une table : une carte, les jours, le budget, le sac et les couleurs du lieu, posés comme des papiers. L'exemple montre la **mise en page libre**, des diapos **sans forme**, des widgets tournés et deux courts **scripts**.

![Préparer un voyage : le guide](guide-route.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande : le budget et le sac sont de courts scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic déplace alors les curseurs et coche les cases au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur un papier. **C** montre toute la table.

## 1. La table

![La table](guide-overview.png)

**Ce que l'on voit.** Ni disques ni carrés : une carte, une feuille de papier, deux panneaux et une bande de couleurs, chacun à sa place et de travers.

**Comment c'est fait.**

- La mise en page est **Libre** : chaque diapo reste où on l'a posée. En mode création, faites glisser une diapo pour la déplacer.
- La **forme des diapos** est **Aucune (widgets seuls)** : seuls les widgets sont dessinés, sur le fond, comme des papiers sur une table.
- Les papiers sont tournés par l'**angle** de leurs widgets, de quelques degrés d'un côté ou de l'autre. Pendant l'exposé, la vue tourne avec eux : chaque papier se lit droit.

## 2. L'itinéraire et les jours

![L'itinéraire](guide-route.png)

**Ce que l'on voit.** Une carte avec les trois étapes, et une feuille avec le programme des huit jours.

**Comment c'est fait.** La carte est une **image**, tournée de -3° ; sa légende est un texte tourné du même angle. La feuille est un **rectangle** crème avec un **texte** Markdown dessus, tous deux tournés de 4°.

![Les jours](guide-days.png)

## 3. Le budget

![Le budget](guide-budget.png)

**Ce que l'on voit.** Quatre curseurs, le total par personne, et une barre face à un budget de 2000.

**À essayer.** Ajoutez des nuits, ou un meilleur hôtel, et regardez la barre se remplir.

**Comment c'est fait.** Un widget **script** :

```python
nights = ui.slider("nights", nights, 1, 21)
total = nights * (hotel + food) + transport
ui.text(f"Total: {total} per person", color="#E8A33D")
ui.progress(min(1.0, total / 2000), f"{total / 2000:.0%} of a 2000 budget")
```

## 4. Le sac

![Le sac](guide-packing.png)

**Ce que l'on voit.** Une liste de choses à emporter, et combien sont déjà dans le sac.

**À essayer.** Cochez les objets un à un : la barre suit.

**Comment c'est fait.** Une liste de noms et une liste de `True` et de `False`, un par objet. `ui.checkbox` dessine une case et indique si elle est cochée ; `sum(packed)` compte celles qui le sont.

## Idées de modifications

- Posez votre propre voyage sur la table : remplacez la carte par une image à vous, avec **+ Image**.
- Ajoutez un objet au sac : un nom de plus dans `ITEMS`.
- Tournez un papier un peu plus, puis faites-le glisser ailleurs sur la table.
