# Chauffage : le guide

Cet exemple montre ce que quelques lignes de Python peuvent faire dans une diapo. Une pièce est chauffée et simulée bloc par bloc, du thermostat à l'enregistreur. Tout tourne en direct : changez un réglage sur une diapo, les autres suivent.

![La boucle de chauffage](guide-heating-title.png)

## Avant de commencer

1. Autorisez les scripts quand Evisto le demande. Ce sont de simples scripts Python, que vous pouvez lire dans la fenêtre **Scripts Python** (menu **Édition**).
2. Quittez le mode création avec **Ctrl+E** : un clic actionne alors les commandes au lieu de les sélectionner.
3. Avancez avec les flèches, ou cliquez sur une diapo. **C** montre l'ensemble.

Chaque diapo porte une courte explication sous ses commandes. Ce guide va plus loin : ce que l'on voit, ce qu'il faut essayer, et comment fonctionne chaque script.

## Le plan

| Diapo | De quoi s'agit-il |
|---|---|
| A heated room | toute la boucle d'un coup d'œil |
| Schedule | la température demandée, et l'horloge |
| Controller | décide de la commande du radiateur |
| Heater | transforme la commande en chaleur |
| Room | se réchauffe, perd de la chaleur, et renvoie sa température |
| Recorder | note tout |

Les blocs sont des diapos, mais forment **un seul programme** : le radiateur est chauffé par la commande du régulateur, une diapo plus tôt. Ils ne se connaissent pas. Ils se retrouvent à un seul endroit, `ui.shared`.

## Comment les diapos se parlent

Chaque script a ses propres variables, que les autres ne voient pas. `ui.shared` fait exception : c'est un dictionnaire que tous les scripts de la présentation lisent et écrivent. Les cinq blocs de la boucle y partagent leurs valeurs.

Deux idées font marcher la boucle :

- **Un état partagé.** La diapo *Schedule* crée un dictionnaire `sim` dans `ui.shared`. Il contient les signaux de la boucle : le temps `t`, `target` (la consigne), `error`, `command`, `heat`, `temp`, `outside`, `energy`. Chaque bloc le lit et l'écrit.
- **Des blocs qui enregistrent un pas.** Chaque bloc définit `step(s, dt)`, qui reçoit les signaux `s` et une durée `dt` (une minute), puis l'enregistre :

  ```python
  ui.shared.setdefault("blocks", {})["controller"] = step
  ```

  L'horloge, dans *Schedule*, appelle les pas dans l'ordre *schedule, controller, heater, room, recorder*, une fois par minute simulée. L'appel part du `draw` de chaque diapo : la simulation continue quelle que soit la diapo affichée.

Les nombres sur les fils de *A heated room* sont des **champs** : `{{sim.temp:.1f|–}} °C` dans un texte affiche la valeur de `sim.temp` avec une décimale, ou un tiret tant qu'il n'y en a pas.

## 1. A heated room

![La boucle](guide-loop.png)

**Ce que l'on voit.** La boucle d'un thermostat : *Schedule* fixe la température demandée ; *Controller* la compare à celle de la pièce (le cercle avec un signe moins) et décide d'une commande en pourcentage ; *Heater* la transforme en kilowatts ; *Room* se réchauffe et perd de la chaleur vers l'extérieur (*Outside*) ; *Recorder* note tout. La température de la pièce revient au régulateur : c'est une **boucle fermée**.

Cette diapo n'a pas de script. Ce sont des formes et des connecteurs, avec des champs de texte à la place des nombres fixes. Les valeurs changent pendant que la simulation tourne, d'où que vous la regardiez.

## 2. Schedule

![Schedule](guide-schedule.png)

**Ce que l'on voit.** La température demandée pendant une journée : **Day** entre les heures **From** et **To**, **Night** le reste du temps. Le point jaune est l'horloge.

**À essayer.** Montez **Hours per second** à 4 : une journée passe en six secondes. À 0, le monde s'arrête. **Start again** remet l'horloge et les signaux à leurs premières valeurs.

**Le script.**

- Il crée `ui.shared["sim"]` à partir du dictionnaire `START`, et tient l'**horloge** de tout le monde.
- `advance(ui)` est publiée pour les autres diapos. Elle ajoute le temps réel écoulé (au plus 0,1 s, pour qu'une pause ne provoque pas un saut) multiplié par la vitesse, puis exécute autant de pas d'une minute qu'il en est dû. Toutes les diapos l'appellent à chaque image ; le premier appel fait le travail, les autres n'ont plus rien à faire.
- `step(s, dt)` de ce bloc fait avancer le temps et choisit `s["target"]`.

## 3. Controller

![Controller](guide-controller.png)

**Ce que l'on voit.** Un régulateur **PID**, le plus courant dans l'industrie. Il regarde l'erreur, l'écart entre la température demandée et la température mesurée, et règle le radiateur de 0 à 100 %.

- **P** réagit à l'erreur du moment : la commande lui est proportionnelle.
- **I** réagit au passé : il additionne l'erreur, et supprime l'écart qui reste quand la pièce est proche de la consigne.
- **D** réagit à la tendance : il freine quand la température monte vite.

Le graphique montre l'erreur sur les 600 dernières minutes.

**À essayer.**

- Mettez **I** à 0 : la pièce n'atteint jamais tout à fait la consigne.
- Montez **P** à 100 : le radiateur réagit plus vivement au même écart.
- Choisissez **On-off** : un vieux thermostat. La température oscille autour de la consigne, dans la limite de **Band**.

![Régulateur tout ou rien](guide-onoff.png)

**Le script.**

- `step(s, dt)` calcule `e = target - temp`, puis applique soit la règle tout ou rien, soit le PID :
  `command = kp * e + total + ki * e * dt - kd * slope`.
- `total` est la mémoire de l'intégrale. Elle cesse de grandir quand la commande sort de 0 à 100 (*anti-windup*) ; sinon le régulateur accumulerait une dette qu'il ne peut pas payer.
- `errors` est un `deque(maxlen=600)` : les 600 dernières minutes, pas plus.
- `ui.radio`, `ui.slider`, `ui.progress`, puis `ui.begin_chart`, `ui.shade` et `ui.line` construisent le panneau.

## 4. Heater

![Heater](guide-heater.png)

**Ce que l'on voit.** Un radiateur qui rougit à mesure qu'il chauffe, avec de l'air chaud qui monte.

**À essayer.** Baissez **Power** à 2 kW : par une matinée froide, la commande reste à 100 % et la pièce ne rattrape jamais la consigne. Montez **Warm-up** à 60 minutes : le radiateur répond lentement, et la pièce suit avec retard.

**Le script.**

- `wanted = power * command / 100` est ce que l'on demande au radiateur.
- `heat += (wanted - heat) * (1 - exp(-dt * 60 / delay))` est une réponse **du premier ordre** : au bout de `delay` minutes, 63 % du chemin est fait.
- Le dessin est fait de polygones et de segments dans un `begin_canvas` ; la couleur passe du gris au rouge avec `heat / power`, et les ondes qui montent se déplacent grâce à `ui.time()`.

## 5. Room

![Room](guide-room.png)

**Ce que l'on voit.** Une maison, sa température, et celle du dehors, qui suit la journée : le plus froid à 4 h, le plus chaud à 16 h.

**À essayer.** Cochez **Open the window** : les pertes sont multipliées par quatre.

![Fenêtre ouverte](guide-window.png)

**Le script.**

- `outside = mean - 4 * cos(2π (t - 4) / 24)` est la météo.
- `loss = walls * (temp - outside)` : plus la pièce est chaude par rapport au dehors, plus elle perd.
- `temp += (heat - loss) / mass * dt` est l'**intégrateur** : la pièce emmagasine la différence entre ce qu'elle reçoit et ce qu'elle perd. Cette seule ligne referme la boucle.
- `tint(t)` choisit la couleur des murs entre le bleu et l'orange.

## 6. Recorder

![Recorder](guide-recorder.png)

**Ce que l'on voit.** Trois courbes (dehors, consigne, pièce) et la commande, sur les 12 dernières heures, qui défilent.

**À essayer.** Retournez au *Controller*, changez un réglage, puis revenez ici : l'enregistreur ne s'est jamais arrêté. Comparez deux réglages à la forme de la courbe.

**Le script.**

- `paper` contient un `deque` par signal, 576 points au plus, un toutes les cinq minutes : 48 heures.
- `step` ajoute un point quand cinq minutes sont passées.
- `ui.shared.pop("restart", False)` vide le papier quand **Start again** a été pressé dans *Schedule*.
- `ui.begin_chart(..., x_range=span, y_range=...)` fixe les axes pour que le graphique ne saute pas.

## Pour aller plus loin

- Ajoutez un bloc : écrivez une diapo avec un `step(s, dt)` qui **ouvre une fenêtre** à une heure donnée, ou qui simule une **seconde pièce**, et enregistrez-le dans `ui.shared["blocks"]`. Ajoutez son nom à `ORDER` dans *Schedule*.
- Ajoutez un signal à `START` et aux `NAMES` de l'enregistreur : l'énergie consommée, par exemple.
- Copiez un script dans vos propres diapos et faites-le vôtre.

Pour écrire les vôtres, lisez le **tutoriel des scripts Python** et la **référence de l'API Python** fournis avec Evisto (dossier `docs`).
