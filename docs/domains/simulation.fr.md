# Simulation et logique

Des blocs à relier entre eux pour montrer un circuit, un moteur, un automatisme ou un bus logique qui réagit pendant l'exposé.

## Poser un bloc

Choisissez le bloc dans la bibliothèque de widgets, puis tirez des fils de ses sorties vers les entrées d'autres widgets. Le champ **Paramètres** de l'inspecteur décrit son comportement. L'exemple « logic » réunit une diapo par famille.

## Circuit électrique

Un élément par déclaration, séparées par des points-virgules : nom, deux nœuds, valeur. Le nœud 0 est la masse.

```
V1 1 0 A; R1 1 2 1k; C1 2 0 1000u
```

| Première lettre | Élément |
|---|---|
| R, C, L | résistance, condensateur, bobine |
| V, I | source de tension, de courant |
| D | diode |
| S | interrupteur, commandé par une entrée |

Une valeur accepte les préfixes p, n, u, m, k et M. Elle peut venir d'une entrée (`A`, `B`, `C`, `S`) ou décrire une sinusoïde : `V1 1 0 sin 50 5` donne 5 V à 50 Hz. Les sorties V1 à V4 sont les tensions des quatre premiers nœuds.

## Moteur et capteur

Le **moteur à courant continu** reçoit une tension `U` et un couple résistant `LOAD`. Il donne la vitesse `W` (rad/s), le courant `I` et l'angle `ANG` (degrés).

```
R=1 L=0.01 k=0.05 J=0.001 f=0.0001
```

Le **capteur** ajoute à une grandeur un retard (`delay`, secondes), un bruit (`noise`), un pas de quantification (`step`) et des bornes (`min`, `max`).

## Grafcet

Chaque transition s'écrit `étapes avant > étapes après : réceptivité`, les transitions séparées par des virgules.

```
0>1:A, 1>2+3:B, 2+3>0:C 2s
```

- `+` active ou attend plusieurs étapes à la fois.
- `!A` demande que l'entrée A soit fausse.
- `2s` impose deux secondes passées dans les étapes de départ.

L'étape 0 est l'étape initiale ; l'entrée `R` y revient. La sortie `M` code les étapes actives, `X0` à `X3` les donnent une par une.

## Mécanique

| Bloc | Entrée | Sortie | Paramètres |
|---|---|---|---|
| Came | angle | hauteur `H` | `lift`, `rise`, `dwell`, `fall` (degrés) |
| Crémaillère | angle | position `X` | `radius`, `min`, `max` |
| Courroie | angle | angle `ANG2`, rapport | `d1`, `d2` |

Reliez la sortie `ANG` du moteur à ces blocs pour les entraîner.

## Logique à trois états

La porte **trois états** transmet `A` quand `EN` est vrai et passe en haute impédance sinon. Le bloc **bus** réunit jusqu'à quatre sorties : une seule active impose son niveau, aucune laisse le bus en haute impédance (`Z`), deux niveaux opposés donnent un état indéterminé (`X`).

## Totalisateur

Il intègre son entrée (`per` = durée d'une unité, en secondes), compte les heures de marche et les démarrages.

## Symboles techniques

Les formes comprennent la résistance, le condensateur, la bobine, la diode, la masse, la source, l'interrupteur, la vanne, la pompe et la cuve. Leurs bornes sont à gauche et à droite : les connecteurs s'y accrochent.
