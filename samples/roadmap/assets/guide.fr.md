# Feuille de route produit : le guide

Les huit étapes d'un produit, de l'idée au bilan, le long d'un chemin en S, et une dernière diapo qui calcule le coût. L'exemple montre la **mise en page en S**, l'**ouverture** d'une présentation et un petit **script**.

![Feuille de route produit : le guide](guide-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande : la dernière diapo est un court script Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic déplace alors les curseurs au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre tout le chemin.

## 1. Le chemin

![Le chemin](guide-overview.png)

**Ce que l'on voit.** Dix diapos rondes le long d'une large route verte : quatre par rangée, puis la route tourne et revient. La présentation s'ouvre sur une animation qui met les diapos en place.

**À essayer.** Appuyez sur **F5** pour voir l'ouverture, puis sur **→** pour suivre la route. **C** montre où vous en êtes.

**Comment c'est fait.**

- La mise en page est **Chemin en S**, avec 4 **diapos par rangée** : la cinquième diapo passe sous la quatrième et la rangée repart dans l'autre sens.
- La route est le **lien entre les diapos** : une largeur de 60 et un vert à moitié transparent.
- L'**ouverture** est **Adaptée à la mise en page**, sur 4 secondes.

## 2. Une étape

![Idée](guide-idea.png)

**Ce que l'on voit.** Le numéro et le nom de l'étape, trois questions à se poser, et la semaine dans un ovale vert.

**Comment c'est fait.** Un **texte** pour le titre, un **texte** pour les questions (une liste Markdown), une forme **ellipse** et un texte pour la semaine. Le titre et la semaine ne sont pas des **étapes de l'exposé** : l'exposé ne s'arrête que sur les questions. Les **notes** de chaque diapo contiennent ce qu'il faut dire.

## 3. Le budget

![Budget](guide-budget.png)

**Ce que l'on voit.** Trois curseurs, le total sur seize semaines, et le coût qui grandit semaine après semaine.

**À essayer.** Passez **people** de 3 à 5 : le total et la courbe suivent aussitôt.

**Comment c'est fait.** Un widget **script**. Sa fonction `draw(ui)` tourne à chaque image :

```python
people = ui.slider("people", people, 1, 10)
total = people * weeks * 5 * rate + extra
ui.text(f"{weeks} weeks: {total:,.0f}", color="#4CC38A")
ui.plot([...], color="#4CC38A", height=0.5)
```

`ui.slider` dessine le curseur et renvoie sa nouvelle valeur ; `ui.plot` trace la courbe d'une liste de nombres.

## Idées de modifications

- Passez les **diapos par rangée** à 3 ou à 5, et voyez la route serpenter autrement.
- Essayez une autre **ouverture**, comme **Diapos distribuées** ou **Tombe en place**.
- Ajoutez une étape : dupliquez une diapo, changez son titre et sa semaine.
