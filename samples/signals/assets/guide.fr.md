# Signaux : le guide

Cet exemple montre ce que quelques lignes de Python peuvent faire dans une diapo. Deux générateurs de fonctions alimentent un multiplexeur, qui choisit ce qui arrive à un oscilloscope : dessinez des signaux, mélangez-les, puis observez le résultat comme sur un établi. Tout tourne en direct : bougez un curseur, les diapos suivantes suivent.

![Les signaux](guide-signals-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.
4. Passez par les deux générateurs et le multiplexeur avant l'oscilloscope : chacun publie son signal quand il est à l'écran.

Chaque diapo porte une courte explication sous ses commandes. Ce guide va plus loin : ce que l'on voit, ce qu'il faut essayer, et comment fonctionne chaque script.

## Le plan

| Diapo | De quoi s'agit-il |
|---|---|
| Generator 1 | un signal que vous dessinez : 440 Hz au départ |
| Generator 2 | le même générateur, à 660 Hz |
| Multiplexer | choisit ce qui va vers chaque entrée de l'oscilloscope |
| Oscilloscope | affiche les deux sorties, avec un déclenchement |

Les diapos suivent le chemin du signal. Elles ne se connaissent pas : elles se retrouvent à un seul endroit, `ui.shared`.

## Comment les diapos se parlent

Chaque script a ses propres variables, que les autres ne voient pas. `ui.shared` fait exception : c'est un dictionnaire que tous les scripts de la présentation lisent et écrivent. Chaque étage y dépose sa fonction, et le suivant la reprend :

```python
ui.shared.setdefault("generators", {})[1] = signal   # Generator 1 (2 pour Generator 2)
ui.shared["signal"] = signal                          # le multiplexeur, pour l'oscilloscope
signal = ui.shared.get("signal")                      # l'oscilloscope
```

Une fonction reste disponible une fois que sa diapo a été à l'écran : après un premier tour, vous pouvez visiter les diapos dans l'ordre que vous voulez.

## 1. Generator 1 et Generator 2

![Generator 1](guide-generator.png)

**Ce que l'on voit.** Une voie avec une forme d'onde (sinus, carré, triangle, dent de scie), une fréquence, une tension, une phase et du bruit. Le graphique trace trois périodes.

**À essayer.** Choisissez un signal carré et montez le bruit. Appuyez sur **Listen** : le générateur joue la note. Sur *Generator 2*, changez la fréquence : le multiplexeur et l'oscilloscope suivent.

**Le script.** Les deux diapos exécutent le même code, avec d'autres réglages.

- `c` est un dictionnaire des réglages ; les curseurs le modifient directement.
- `shape(wave, turns)` renvoie une valeur entre -1 et 1 après un nombre de tours de l'onde.
- `signal(t)` donne la tension à l'instant `t`, en secondes.
- `draw` enregistre la fonction : `ui.shared.setdefault("generators", {})[1] = signal`.
- `ui.begin_canvas(...)`, `ui.polyline(...)` et `ui.end_canvas()` tracent la courbe dans ses propres unités, des volts et des périodes, pas des pixels.
- `ui.beep(frequence, secondes, volume, onde)` joue le son.

## 2. Multiplexer

![Multiplexer](guide-multiplexer.png)

**Ce que l'on voit.** Deux sorties. Chacune prend une **source** : *Generator 1*, *Generator 2*, leur somme, leur différence ou leur produit, et un **gain**. Le graphique montre les cinq premières millisecondes de chaque sortie.

**À essayer.**

- Choisissez `1 + 2` pour la sortie 1 : deux notes jouées ensemble, et un battement.
- Choisissez `1 x 2` pour la sortie 2 : le produit est une *modulation d'amplitude*, la façon dont la radio transporte une voix.
- Mettez un gain de -1 : le signal est retourné.

**Le script.**

- `outputs` contient la source et le gain de chaque sortie.
- `value(source, t, a, b)` choisit l'un des cinq résultats à partir des deux tensions `x` et `y` : `(x, y, x + y, x - y, x * y)[source]`.
- `signal(channel, t)` est ce que l'oscilloscope appellera. Elle lit les générateurs dans `ui.shared`, puis applique le gain. Sans les deux générateurs, elle répond 0 et la diapo le dit.
- L'échelle du graphique suit la plus grande tension, pour qu'un produit ne sorte jamais de l'écran.

## 3. Oscilloscope

![Oscilloscope](guide-scope.png)

**Ce que l'on voit.** Les deux sorties sur un écran de dix divisions en largeur et huit en hauteur, et un tableau de mesures : crête à crête, valeur efficace (RMS) et moyenne.

**À essayer.**

- Décochez **Trigger** : la trace dérive, comme sur un vrai appareil sans synchronisation.
- Choisissez **ms/div** 0,1 pour voir quelques périodes, 5 pour en voir des dizaines.
- Avec les deux générateurs en sortie (440 et 660 Hz), choisissez **X-Y** : une figure de Lissajous (le rapport est de 2 à 3).

![Mode X-Y](guide-lissajous.png)

**Le script.**

- `signal = ui.shared.get("signal")` retrouve la fonction du multiplexeur. Sans elle, l'écran affiche « No signal ».
- Le **déclenchement** est `rising_edge(signal, start, length, level)` : il cherche le premier instant où la voie 1 monte en traversant le **Level**, et lance le balayage à cet endroit. C'est pourquoi l'onde reste immobile.
- `sweep` contient 401 échantillons par voie, recalculés à chaque image à partir du départ trouvé : `signal(k, start + width * i / POINTS)`.
- `glow(ui, points, color)` trace chaque courbe deux fois, un trait large et pâle sous un trait fin et vif, pour l'effet de phosphore.
- Le tableau tient en un appel : `ui.table("measures", titres, lignes)`.

## Pour aller plus loin

- Ajoutez une source au multiplexeur : `x * x`, ou la plus grande des deux tensions.
- Ajoutez un troisième générateur, et un troisième numéro dans `ui.shared["generators"]`.
- Ajoutez une onde à `shape` : une impulsion, ou une onde construite avec quelques harmoniques.
- Copiez un script dans vos propres diapos et faites-le vôtre.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
