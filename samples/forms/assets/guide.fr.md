# Formulaires : le guide

De petites applications qui vivent dans des diapos : un devis, un quiz, un budget et un sondage. Ce qui est saisi est **enregistré avec la présentation**, et une dernière page, sans script, rassemble le tout.

![Formulaires : le guide](guide-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Les quatre applications partagent deux réserves : `ui.data`, enregistrée avec la présentation, et `ui.shared`, qui ne vit que tant qu'elle est ouverte.

## 1. Devis

![Devis](guide-quote.png)

**Ce que l'on voit.** Un devis : un client, une date, un tableau modifiable de lignes, la remise et la TVA, puis les totaux.

**À essayer.** Modifiez une quantité ou un prix dans le tableau : les totaux suivent. **+** ajoute une ligne, **x** en supprime une. Changez la remise ou la TVA avec les flèches ou en tapant.

**Le script.**

- `ui.data` est un dictionnaire **enregistré avec la présentation**. `ui.data.setdefault("quote", {...})` donne les premières valeurs et renvoie le dictionnaire : ce qui est saisi reste.
- `ui.input`, `ui.date` et `ui.number` sont les champs ; chacun renvoie la nouvelle valeur, rangée aussitôt dans le dictionnaire.
- Avec `edit=True`, `ui.table(...)` modifie la liste qu'on lui donne ; `new_row` est la ligne ajoutée par **+**, et `widths` les largeurs relatives des colonnes.
- Le total est rangé dans `quote["total"]` : la diapo *Summary* le lit.

## 2. Quiz noté

![Quiz noté](guide-quiz.png)

**Ce que l'on voit.** Une question à la fois, avec une barre de progression, puis un bilan avec la note.

**À essayer.** Choisissez une réponse : le bouton **Next** apparaît. **Back** revient à la question précédente. À la fin, le bilan compare chaque réponse à la bonne ; **Start again** vide le quiz.

**Le script.**

- `questions` est une liste de `(question, choix, numéro de la bonne réponse)`.
- `step` est le numéro de la question en cours ; quand il atteint le nombre de questions, la même fonction `draw` affiche le bilan à la place.
- `ui.radio(question, réponse, choix)` renvoie l'indice choisi, `-1` tant qu'il n'y en a pas. La note est une somme de comparaisons : `sum(a == q[2] ...)`.
- `ui.shared["quiz"] = {"score": ..., "total": ...}` transmet la note à la diapo *Summary*.

## 3. Budget

![Budget](guide-budget.png)

**Ce que l'on voit.** Le budget d'un mois : un tableau à gauche, un graphique en barres et un camembert à droite.

**À essayer.** Changez un chiffre, ajoutez une catégorie avec **+** : les totaux, la barre de progression et les deux graphiques suivent aussitôt. La barre vire au jaune et le texte au rouge quand vous dépensez plus que prévu.

**Le script.**

- `rows = ui.data.setdefault("budget", [...])` est à la fois le tableau et les données des graphiques, et il est enregistré.
- Les graphiques sont dessinés **après** le tableau, dans la même image : ils montrent toujours les chiffres qui viennent d'être saisis.
- `ui.begin_chart(...)` ouvre un graphique ; `ui.bars(nom, valeurs, positions, color=..., width=...)` trace une série, et décaler les positions de ±0,2 place deux barres côte à côte.
- `ui.pie(libellés, valeurs, title=..., height=...)` dessine le camembert.

## 4. Sondage et résultats

![Sondage et résultats](guide-survey.png)

**Ce que l'on voit.** Un sondage : une question à quatre choix, une note de 0 à 10, un commentaire. Après **Send**, un message de remerciement remplace le formulaire, et la diapo suivante montre les résultats.

**À essayer.** Répondez au sondage et appuyez sur **Send**, puis **See the results** : le camembert, l'histogramme et les derniers commentaires comptent votre réponse. **Next person** donne le formulaire à quelqu'un d'autre. **Erase the answers** vide la liste.

![Les résultats](guide-results.png)

**Les scripts.**

- Les deux diapos partagent les **mêmes données** : `ui.data.setdefault("survey", [...])` dans l'une, `ui.data.get("survey", [])` dans l'autre. L'une écrit, l'autre lit.
- `thanks` dit lequel des deux écrans est affiché : le formulaire et son remerciement vivent dans une seule fonction `draw`.
- `ui.text_area` est le commentaire, `ui.radio` le choix, `ui.slider` la note.
- `ui.goto("Survey results")` saute vers une diapo **par son titre** ; le titre doit être unique.
- Dans les résultats, `sum(a[1] == i + 1 for a in answers)` compte les réponses de chaque niveau pour `ui.pie`, et la même idée alimente `ui.bars`.

## 5. Bilan

![Bilan](guide-summary.png)

**Ce que l'on voit.** Une page sans aucun script, qui montre pourtant ce que les autres diapos ont fait : le client et la somme à payer, la note du quiz, les premiers commentaires du sondage, et un badge.

**À essayer.** Changez le client dans *Quote*, passez le quiz, puis revenez ici : la page a changé.

**Comment c'est fait.**

- Les textes contiennent des **champs** entre doubles accolades : `{{quote.customer|not chosen yet}}` affiche `quote["customer"]` de `ui.data`, ou le texte après `|` tant qu'il n'y en a pas. `{{quote.total:.2f|0.00}}` met le nombre en forme avec deux décimales.
- `{{quiz.score}}` vient de `ui.shared`, que le quiz remplit à la fin.
- `{{survey.0.3}}` est la quatrième colonne de la première réponse.
- Les trois **badges** sont trois formes au même endroit. Chacune a une condition dans **Visible si** (dans ses propriétés) : seule celle dont la condition est vraie apparaît.

## Pour aller plus loin

- Ajoutez une question à `questions` dans le quiz, ou une ligne au devis.
- Faites poser au sondage une autre question, et montrez-la dans les résultats.
- Ajoutez un champ au bilan : `{{budget.0.1}}` est le montant prévu de la première catégorie.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
