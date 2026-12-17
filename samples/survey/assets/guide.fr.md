# Sondage : le guide

Un formulaire sur une diapo, ses réponses sur la suivante, et pas une ligne de code. L'exemple montre le widget **formulaire**, les **{{champs}}** des textes et la condition **Visible si**.

![Sondage : le guide](guide-title.png)

## Avant de commencer

Quittez le mode création avec **Ctrl+E** : un clic remplit alors le formulaire au lieu de le sélectionner. Passez aux réponses avec **→**.

## 1. Le formulaire

**Ce que l'on voit.** Un nom à saisir, un rôle à choisir, un nombre de personnes, une note, une case à cocher et un bouton.

**À essayer.** Tapez votre nom, choisissez votre rôle, déplacez la note, appuyez quelques fois sur **Count me in**, puis cochez **Send me the news**.

**Comment c'est fait.** Un seul widget **formulaire**. Ses champs sont listés dans ses propriétés : **texte**, **choix**, **nombre**, **curseur**, **case** et **bouton**. Chaque champ a un **nom**, comme `name` ou `rating` : ce qui est saisi est gardé sous ce nom, avec la présentation.

## 2. Les réponses

![Les réponses](guide-answers.png)

**Ce que l'on voit.** Vos réponses, écrites dans des phrases, et une ligne de remerciement une fois la case cochée.

**Comment c'est fait.**

- Un texte affiche une valeur avec son nom entre doubles accolades : `**{{name|Someone}}**, {{role}}`. Après la barre vient ce qui s'affiche tant que le champ est vide.
- Le bouton compte les appuis : `Pressed {{clicks}} times`.
- La ligne verte a une condition, **Visible si** `news` : elle n'apparaît que lorsque la case est cochée. Une condition peut aussi comparer, comme `rating >= 8`.

## Idées de modifications

- Ajoutez une ligne visible si `rating >= 8` : *« Merci pour la bonne note ! »*
- Ajoutez un champ au formulaire, puis affichez-le sur la diapo des réponses avec son nom entre accolades.
- Utilisez les réponses dans un **script** : elles sont dans `ui.data`, sous les mêmes noms.
