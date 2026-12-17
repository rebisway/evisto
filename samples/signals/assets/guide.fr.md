# Signaux : le guide

Cet exemple montre ce que quelques lignes de Python peuvent faire dans une diapo. Un générateur de fonctions alimente un oscilloscope : dessinez deux signaux, puis observez-les comme sur un établi. Tout tourne en direct : bougez un curseur, l'autre diapo suit.

![Les signaux](guide-signals-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Chaque diapo porte une courte explication sous ses commandes. Ce guide va plus loin : ce que l'on voit, ce qu'il faut essayer, et comment fonctionne chaque script.

## Comment les deux diapos se parlent

Chaque script a ses propres variables, que les autres ne voient pas. `ui.shared` fait exception : c'est un dictionnaire que tous les scripts de la présentation lisent et écrivent. Le générateur y dépose sa fonction, et l'oscilloscope la reprend :

```python
ui.shared["signal"] = signal            # dans le générateur
signal = ui.shared.get("signal")        # dans l'oscilloscope
```

Les deux diapos peuvent s'afficher tour à tour, dans n'importe quel ordre : la fonction reste disponible une fois que le générateur a tourné.

## 1. Function generator

![Function generator](guide-generator.png)

**Ce que l'on voit.** Deux voies. Chacune a une forme d'onde (sinus, carré, triangle, dent de scie), une fréquence, une tension, une phase et du bruit. Le graphique trace deux périodes de chacune.

**À essayer.** Choisissez un signal carré et montez le bruit. Appuyez sur **Listen** : le générateur joue la note.

**Le script.**

- `channels` est une liste de deux dictionnaires, un par voie ; les curseurs les modifient directement.
- `shape(wave, turns)` renvoie une valeur entre -1 et 1 après un nombre de tours de l'onde.
- `signal(channel, t)` donne la tension d'une voie à l'instant `t`, en secondes.
- `draw` se termine en publiant la fonction : `ui.shared["signal"] = signal`. L'oscilloscope l'appellera.
- `ui.begin_canvas(...)`, `ui.polyline(...)` et `ui.end_canvas()` tracent les courbes dans leurs propres unités, des volts et des périodes, pas des pixels.
- `ui.beep(frequence, secondes, volume, onde)` joue le son.

## 2. Oscilloscope

![Oscilloscope](guide-scope.png)

**Ce que l'on voit.** Les deux voies sur un écran de dix divisions en largeur et huit en hauteur, et un tableau de mesures : crête à crête, valeur efficace (RMS) et moyenne.

**À essayer.**

- Décochez **Trigger** : la trace dérive, comme sur un vrai appareil sans synchronisation.
- Choisissez **ms/div** 0,1 pour voir quelques périodes, 5 pour en voir des dizaines.
- Choisissez **X-Y** avec 440 et 660 Hz : une figure de Lissajous (le rapport est de 2 à 3).

![Mode X-Y](guide-lissajous.png)

**Le script.**

- `signal = ui.shared.get("signal")` retrouve la fonction du générateur. Sans elle, l'écran affiche « No signal ».
- Le **déclenchement** est `rising_edge(signal, start, length, level)` : il cherche le premier instant où la voie 1 monte en traversant le **Level**, et lance le balayage à cet endroit. C'est pourquoi l'onde reste immobile.
- `sweep` contient 401 échantillons par voie, recalculés à chaque image à partir du départ trouvé : `signal(k, start + width * i / POINTS)`.
- `glow(ui, points, color)` trace chaque courbe deux fois, un trait large et pâle sous un trait fin et vif, pour l'effet de phosphore.
- Le tableau tient en un appel : `ui.table("measures", titres, lignes)`.

## Pour aller plus loin

- Faites additionner ou multiplier les deux voies du générateur, et publiez une troisième voie pour l'oscilloscope.
- Ajoutez une onde à `shape` : une impulsion, ou une onde construite avec quelques harmoniques.
- Ajoutez une troisième voie à l'oscilloscope, avec sa propre couleur.
- Copiez un script dans vos propres diapos et faites-le vôtre.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
