# Instruments : le guide

Des cadrans, des afficheurs, un thermomètre, des barres, des LED et un multimètre, dessinés par Evisto et nets à tous les zooms. Chacun montre une valeur : une valeur fixe, le champ d'un formulaire, ou une valeur écrite par un script. L'exemple va de la première à la dernière, puis construit un pupitre de commande, une cuve régulée et un train d'engrenages.

![Instruments : le guide](guide-title.png)

## Avant de commencer

Quittez le mode création avec **Ctrl+E**, pour qu'un clic déplace les curseurs du formulaire au lieu de les sélectionner. Passez d'une diapo à l'autre avec **→**. La troisième diapo fait tourner un script : autorisez les scripts quand Evisto vous le demande.

## 1. Les sept instruments

**Ce que l'on voit.** Un cadran à aiguille, une jauge circulaire, un thermomètre, un afficheur numérique, un bargraphe, trois LED et un multimètre.

**Comment c'est fait.** Chacun est un widget **Instrument** (**+ Widget > Instrument**), dont le **Type** se choisit dans les propriétés. Ici, ils n'ont pas de canal : chacun montre sa **Valeur fixe**.

- **Minimum** et **Maximum** règlent l'échelle, **Décimales** et **Unité** le nombre affiché, **Libellé** son nom.
- **Alerte à partir de** et **Alarme à partir de** colorent l'échelle en orange, puis en rouge, et l'aiguille ou la barre prend cette couleur quand elle y arrive. Sur la barre *Tank*, l'alarme est plus basse que l'alerte : les zones surveillent alors une valeur qui baisse.
- Une LED s'allume quand sa valeur dépasse **Allumée au-dessus de**, 0,5 par défaut.

## 2. Pilotés par un formulaire

![Pilotés par un formulaire](guide-form.png)

**Ce que l'on voit.** Un formulaire à gauche, des instruments à droite qui le suivent.

**À essayer.** Déplacez le curseur *Speed* : le cadran et l'afficheur en miles bougent ensemble. Décochez *Pump* : la LED s'éteint. Descendez *Tank* sous 25, puis sous 10.

**Comment c'est fait.** Pas une ligne de code.

- Chaque champ du formulaire a un nom : `speed`, `temperature`, `tank`, `pump`.
- Chaque instrument donne l'un de ces noms dans son **Canal** : il montre cette valeur. Deux instruments peuvent lire le même canal.
- L'afficheur en miles lit lui aussi `speed`, avec **Multiplier par** `0.621371` : la valeur d'un canal peut être convertie avant d'être affichée.

## 3. Pilotés par un script

![Pilotés par un script](guide-script.png)

**Ce que l'on voit.** Un moteur simulé : son régime, sa pression d'huile, son liquide de refroidissement, sa batterie, et une LED *Overheat*.

**Comment c'est fait.** Le script, en haut de la diapo, écrit cinq valeurs dans `ui.shared` :

```python
ui.shared["rpm"] = rpm
ui.shared["coolant"] = coolant
ui.shared["overheat"] = coolant > 93
```

Les instruments les lisent sous ces noms, dans leur **Canal**. Une valeur `True` ou `False` compte pour 1 ou 0 : la LED *Overheat* s'allume avec `overheat`.

## 4. Un pupitre de commande

![Un pupitre de commande](guide-panel.png)

**Ce que l'on voit.** Un interrupteur, un bouton poussoir, un bouton rotatif, un curseur et un sélecteur, chacun avec un instrument à côté.

**À essayer.** Cliquez sur l'interrupteur : la LED *Pump* s'allume. Gardez le bouton du klaxon enfoncé : sa LED reste allumée tant que vous appuyez. Tournez le bouton rotatif, déplacez le curseur, choisissez un mode sur le sélecteur.

**Comment c'est fait.** Pas une ligne de code. Chaque commande est un widget **Commande** (**+ Widget > Commande**) qui écrit sa valeur dans son **Canal** : `pump`, `horn`, `power`, `flow`, `mode`. L'instrument à côté lit le même nom. En mode création, des fils montrent ces liaisons : tirez depuis le point à droite d'une commande jusqu'à un instrument pour les relier. Le texte sous le sélecteur montre les valeurs avec `{{mode}}` et `{{flow:.1f}}`.

- Un interrupteur écrit 0 ou 1 à chaque clic ; un bouton poussoir écrit 1 tant qu'on le tient, ou à chaque clic quand **Reste enfoncé** est coché.
- Le bouton rotatif et le curseur écrivent un nombre entre leur **Minimum** et leur **Maximum**, par leur **Pas**.
- Le sélecteur écrit le numéro de sa position : 0 pour *Off*, 1 pour *Eco*...

## 5. Une cuve régulée

![Une cuve régulée](guide-tank.png)

**Ce que l'on voit.** Un bouton rotatif donne le niveau voulu. Un régulateur ouvre la vanne, la cuve se remplit, une vidange qui varie la vide, et une alarme clignote quand le niveau est trop haut.

**À essayer.** Tournez la consigne : la vanne s'ouvre en grand, puis se referme à l'approche du niveau. Le niveau tient, quoi que fasse la vidange.

**Comment c'est fait.** Des blocs de calcul (**+ Widget > Bloc**), reliés par des fils, et pas une ligne de code :

- **PID** lit la consigne `SP` et le niveau `PV`, et écrit l'ouverture de la vanne `valve`, entre 0 et 10.
- Un **générateur sinus** fait varier la vidange `drain` entre 1 et 5.
- Une **opération** écrit `net` = `valve` − `drain`, et un **intégrateur** l'additionne chaque seconde dans le niveau `level`, entre 0 et 100 : la cuve.
- Un **seuil** écrit `high` au-dessus de 75, et une minuterie **clignotant** fait clignoter la LED tant que ça dure.

Chaque bloc est montré pendant l'exposé ici (**Visible pendant l'exposé**) ; décochez-le et le bloc continue de travailler, hors de vue.

## 6. Engrenages

![Engrenages](guide-gears.png)

**Ce que l'on voit.** Trois roues de 30, 15 et 40 dents, entraînées par un moteur, et la vitesse des deux dernières.

**À essayer.** Tournez le bouton **Motor** dans les deux sens : la petite roue tourne deux fois plus vite que la première, en sens inverse ; la grande plus lentement.

**Comment c'est fait.** Chaque roue est un widget **Roue dentée** (**+ Widget > Roue dentée**), à vraie denture en développante. La première lit sa vitesse dans le canal `motor` ; les autres **engrènent avec** la sortie de la précédente : elles tournent en sens inverse, au rapport des dents, leurs dents entre celles de l'autre. Deux blocs cachés calculent les vitesses : −30/15 et −15/40.

## Idées à essayer

- Changez les couleurs d'un instrument : **Couleur** pour les textes et l'échelle, **Aiguille et barre** pour la valeur.
- Donnez au cadran une alarme pour les valeurs basses : une **Alarme à partir de** plus basse que l'**Alerte à partir de**.
- Remplacez la simulation par de vraies mesures : un script qui lit un capteur, un fichier ou le réseau, et écrit ses valeurs dans `ui.shared`.
