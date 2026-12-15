# Référence de l'API des scripts Python

*English version: [PYTHON-API.en.md](PYTHON-API.en.md).*

Nouveau venu ? Commencez par le [tutoriel](SCRIPT-TUTORIAL.fr.md) ; onze scripts achevés sont dans la présentation `samples/python-examples`.

Cette page s'adresse à qui écrit un **widget script** : du code Python, rangé dans la présentation, qui dessine des contrôles et des courbes en direct dans une diapo. Elle décrit chaque fonction du module `ui`, la vie d'un script, les règles de sécurité et les outils de test, avec des exemples. La démo (`samples/welcome`, diapo *Live Python*) sert d'implémentation de référence. Le mode d'emploi est dans [MANUAL.fr.md](MANUAL.fr.md).

## 0. Conventions

| Élément | Règle |
|---|---|
| Python | 3.12 ou plus, installé sur l'ordinateur (python.org). Sans lui, le widget montre son panneau et une erreur |
| Où vit le code | dans `presentation.json`, dans le widget (`"type": "script"`, `"code"`) ; il s'édite dans le champ **Code** de la fenêtre du widget, en mode création |
| Point d'entrée | le code définit une fonction `draw(ui)` |
| `ui` | le module `evisto_ui`, aussi disponible sous le nom global `ui` |
| Taille du texte | le champ **Taille** du widget (unités de diapo) : contrôles et textes suivent cette taille et le zoom |
| Sortie | `print()` écrit dans le journal d'Evisto (**Affichage > Journal**, Ctrl+L), précédé de la diapo et de l'élément |
| Erreurs | affichées en rouge dans le widget, avec la trace Python ; écrites aussi une fois dans le journal |
| Encodage | les chaînes sont en UTF-8 |
| Couleurs | chaînes `"#RRGGBB"`, par exemple `"#FFC84A"` |

### Qui appelle qui

```
Evisto (C++)  ->  votre code (une fois)  ->  draw(ui) à chaque image  ->  ui.* (ImGui, dessiné aussitôt)
```

Les fonctions de `ui` travaillent en **mode immédiat** : chaque appel dessine son contrôle tout de suite, dans l'ordre, de haut en bas, et renvoie la valeur que l'utilisateur y a laissée. Il n'y a ni objet à créer ni fonction de rappel à enregistrer ; l'état vit dans vos propres variables.

## 1. Vie d'un script

```
la présentation est ouverte         scripts désactivés tant qu'ils ne sont pas autorisés (section 5)
le widget devient visible           le code s'exécute une fois dans ses propres globales : imports, variables, fonctions
à chaque image (environ 60/s)       draw(ui) est appelée tant que le widget est à l'écran
le code change                      les globales sont effacées, le code s'exécute de nouveau
la présentation est fermée          tout état est effacé
```

- **État.** Les variables du module gardent leur valeur d'une image à l'autre. Déclarez-les `global` dans `draw` pour les modifier. Chaque widget a ses propres globales : deux widgets script ne partagent pas leurs variables.
- **Quand `draw` est appelée.** Seulement quand le widget est visible, droit à l'écran (ni lui ni la caméra ne sont tournés), assez grand (texte d'au moins 7 pixels) et pendant les transitions *vol*. Sinon la diapo montre le panneau vide. L'export PDF et l'écran présentateur ne montrent eux aussi que le panneau.
- **Mode création.** Le script s'exécute mais ses contrôles ne prennent pas la souris : un clic sélectionne et déplace le widget.
- **Coût.** `draw` s'exécute à chaque image : gardez-la courte (quelques millisecondes). Calculez les données lourdes une fois, au niveau du module ou quand une valeur change.

## 2. Texte et mise en page

### `ui.text(text, color=None)`

Un paragraphe, coupé à la largeur du widget.

| Argument | Type | Sens |
|---|---|---|
| `text` | `str` | le texte |
| `color` | `str` ou `None` | `"#RRGGBB"` ; `None` garde la couleur du thème |

```python
ui.text("Résultats", color="#FFC84A")
```

### `ui.same_line()`

Le contrôle suivant se place sur la même ligne que le précédent.

### `ui.separator()`

Un trait horizontal.

### `ui.spacing()`

Un peu d'espace vertical.

## 3. Contrôles

Chaque contrôle prend un **libellé**, affiché à droite du contrôle (curseurs, listes, champs) ou à l'intérieur (boutons). Deux contrôles d'un même script ne doivent pas avoir le même libellé : ajoutez un suffixe caché avec `##`, comme `"OK##1"` et `"OK##2"`. Un libellé qui commence par `##` n'est pas affiché du tout.

### `ui.button(label) -> bool`

Un bouton. Renvoie `True` à l'image où il est cliqué.

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Cliquez"):
        clicks += 1
    ui.same_line()
    ui.text(f"{clicks} clics")
```

### `ui.slider(label, value, low, high) -> int | float`

Un curseur entre `low` et `high`. Une valeur `int` donne un curseur entier et renvoie un `int` ; une valeur `float` renvoie un `float`.

| Argument | Type | Sens |
|---|---|---|
| `label` | `str` | le libellé, à droite |
| `value` | `int` ou `float` | la valeur actuelle |
| `low`, `high` | nombres | les bornes |

```python
freq = 1.5
steps = 10

def draw(ui):
    global freq, steps
    freq = ui.slider("Fréquence", freq, 0.2, 5.0)
    steps = ui.slider("Pas", steps, 1, 50)
```

### `ui.checkbox(label, value) -> bool`

Une case à cocher ; renvoie son état.

### `ui.combo(label, index, items) -> int`

Une liste déroulante. `items` est un itérable quelconque (chaque élément est affiché avec `str()`) ; renvoie l'indice choisi.

```python
shape = 0

def draw(ui):
    global shape
    shape = ui.combo("Onde", shape, ["sinus", "carré", "dents de scie"])
```

### `ui.input(label, text) -> str`

Un champ de saisie d'une ligne (jusqu'à 1023 octets) ; renvoie son texte.

### `ui.progress(fraction, text=None)`

Une barre de progression remplie à `fraction` (de 0 à 1), avec un texte facultatif à l'intérieur.

```python
ui.progress(0.65, "65 %")
```

## 4. Courbes et temps

### `ui.plot(ys, xs=None, color=None, height=0.5)`

Une courbe sur toute la largeur du widget, avec l'axe `y = 0` quand il est dans l'intervalle, et le minimum et le maximum écrits à gauche.

| Argument | Type | Sens |
|---|---|---|
| `ys` | itérable de nombres | les valeurs (au moins deux) |
| `xs` | itérable de nombres ou `None` | les abscisses ; `None`, ou une longueur différente de `ys`, donne 0, 1, 2… |
| `color` | `str` ou `None` | `"#RRGGBB"`, bleu par défaut |
| `height` | `float` | hauteur en fraction de la largeur (au moins deux lignes de texte) |

Les intervalles sont calculés à partir des données à chaque appel.

```python
import math

def draw(ui):
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(x + ui.time()) for x in xs], xs, color="#5AA0FF")
```

### `ui.begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, equal=False, x_range=None, y_range=None) -> bool`

Ouvre un graphique avec axes gradués et légende, sur toute la largeur du widget (ImPlot). Les séries qui suivent y sont tracées, jusqu'à `ui.end_chart()`.

| Argument | Type | Rôle |
|---|---|---|
| `title` | `str` ou `None` | au-dessus du graphique ; deux graphiques d'un script ont besoin de titres différents |
| `height` | `float` | hauteur en fraction de la largeur |
| `x_label`, `y_label` | `str` ou `None` | noms des axes |
| `legend` | `bool` | affiche les noms des séries |
| `equal` | `bool` | même unité sur les deux axes |
| `x_range`, `y_range` | `(bas, haut)` ou `None` | bornes fixes ; `None` suit les données |

Le graphique ne prend pas la souris : la molette et le glissement restent à la vue.

| Série | Trace |
|---|---|
| `ui.line(label, ys, xs=None, color=None, width=2, markers=False)` | une courbe |
| `ui.scatter(label, ys, xs=None, color=None, size=4)` | des points |
| `ui.bars(label, values, positions=None, color=None, width=0.67, horizontal=False)` | des barres |
| `ui.shade(label, ys, xs=None, color=None, base=0, alpha=0.35)` | l'aire entre la courbe et `y = base` |

`label` nomme la série dans la légende ; des séries de même nom partagent une couleur. Sans `xs`, ou avec une autre longueur, les positions sont 0, 1, 2… `color` est `"#RRGGBB"` ou `"#RRGGBBAA"` ; par défaut chaque série prend la couleur suivante.

```python
import math

def draw(ui):
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Ondes", x_label="x", y_range=(-1.2, 1.2)):
        ui.line("sinus", [math.sin(x + ui.time()) for x in xs], xs)
        ui.line("cosinus", [math.cos(x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

### `ui.pie(labels, values, title=None, height=0.5, format="%.0f")`

Un camembert, complet à lui seul (sans `begin_chart`), avec sa légende à droite. `format` écrit la valeur de chaque part, façon printf : un seul nombre (`%f`, `%e` ou `%g`), par exemple `"%.1f"` ou `"%.0f %%"` ; tout autre format lève `ValueError`.

### `ui.time() -> float`

Secondes d'animation du script. Le compte part du premier script dessiné depuis le lancement d'Evisto, et il est figé tant que le script est en pause (section 6). Servez-vous-en pour animer.

### `ui.log(*values)` et `print(*values)`

Écrit les valeurs, séparées par des espaces, sur une ligne du journal. Dans un script, `print` est `ui.log`.

## 5. Sécurité

Un script est un programme Python : une fois autorisé, **il s'exécute avec vos droits** et peut lire, modifier ou effacer vos fichiers, ou accéder au réseau. C'est pourquoi Evisto n'exécute jamais les scripts d'une présentation que vous ouvrez avant que vous ne les autorisiez.

- **À l'ouverture.** Quand une présentation contient des scripts, ils restent désactivés et la fenêtre **Scripts Python** s'ouvre. Elle liste chaque script avec ses risques et son code. Choisissez **Autoriser les scripts** ou **Laisser désactivés**. La fenêtre se rouvre par **Édition > Scripts Python…**.
- **Confiance durable.** La case *Toujours autoriser ces scripts tant qu'ils ne changent pas* garde l'empreinte SHA-256 des scripts dans vos préférences. La fois suivante, ils s'exécutent aussitôt, tant que pas un caractère d'aucun script n'a changé. **Préférences > Scripts de confiance** liste ces empreintes et permet de les retirer.
- **Vos propres scripts.** Une nouvelle présentation, et le premier script ajouté à une présentation qui n'en avait pas, sont de confiance : ils sont à vous. Enregistrer une présentation de confiance enregistre l'empreinte de sa nouvelle version.
- **Scripts collés.** Un script collé depuis une autre présentation désactive les scripts et ouvre leur examen.

### Analyse de risque

L'examen lit l'arbre syntaxique du code, **sans l'exécuter** :

| Niveau | Repéré |
|---|---|
| élevé (rouge) | import d'un module système : `os`, `sys`, `subprocess`, `shutil`, `socket`, `ctypes`, `pathlib`, `urllib`, `http`, `requests`, `pickle`, `importlib`, `threading`, `multiprocessing`, `tempfile`, `glob`, `io`, `webbrowser`, `sqlite3`, `zipfile`, `asyncio`… |
| élevé | `open()` : lecture ou écriture de fichiers |
| élevé | `exec`, `eval`, `compile`, `__import__`, `input`, `breakpoint` : code dynamique |
| élevé | tout nom ou attribut en `__…__` (sauf `__name__`) : mécanismes internes de Python, le moyen habituel de contourner une analyse |
| à vérifier (orange) | un module hors de la liste sûre |
| à vérifier | `getattr`, `setattr`, `delattr`, `globals`, `vars`, `locals`, `type`, `object`, `memoryview` : accès dynamique |
| élevé | une erreur de syntaxe |

Modules sûrs : `math`, `cmath`, `random`, `statistics`, `time`, `datetime`, `calendar`, `itertools`, `functools`, `collections`, `fractions`, `decimal`, `colorsys`, `string`, `re`, `json`, `bisect`, `heapq`, `operator`, `dataclasses`, `enum`, `typing`, `textwrap`, `numbers`, `copy`.

L'analyse ne repère que ce qui est écrit en clair : un code obscurci peut passer. Elle aide à lire un script, ce n'est **pas un bac à sable**. N'autorisez que les présentations de confiance.

## 6. Tester un script

En mode création, sélectionnez le widget script : la section **Test** de sa fenêtre donne :

- **Les risques** repérés dans le code, mis à jour pendant la frappe.
- **Pause / Reprendre.** Fige `ui.time()` : l'animation s'arrête sur une image, les contrôles restent utilisables. Reprendre repart de là où elle s'était arrêtée.
- **Enregistrer une image.** La prochaine exécution de `draw(ui)` est enregistrée ligne par ligne (2000 lignes au plus), avec la valeur des variables à chaque ligne. Les flèches et le curseur parcourent les étapes : la ligne exécutée s'affiche entre ses voisines, puis un tableau des variables locales (noms en blanc) et des globales du script (noms en gris). Les valeurs sont données par `repr()`, coupées à 120 caractères. Le widget doit être visible pour que l'enregistrement ait lieu.
- **Le journal** (Ctrl+L) donne le chargement de chaque script, ses lignes `print` et la trace de sa première erreur. Il s'ancre en bas de la fenêtre (flèche à sa droite) ou reste libre.

Une erreur reste affichée jusqu'à ce que le code change : corrigez le code et le script repart aussitôt.

## 7. Exemples

### Compteur et quiz

```python
answer = 0
checked = False

def draw(ui):
    global answer, checked
    ui.text("Quelle est la plus grosse planète ?")
    answer = ui.combo("##planète", answer, ["Mars", "Jupiter", "Vénus"])
    if ui.button("Vérifier"):
        checked = True
    if checked:
        ok = answer == 1
        ui.text("Bravo !" if ok else "Essayez encore", color="#5AC85A" if ok else "#F06E64")
```

### Compte à rebours

```python
total = 60.0
start = None

def draw(ui):
    global start
    if ui.button("Démarrer##minuteur"):
        start = ui.time()
    left = total if start is None else max(0.0, total - (ui.time() - start))
    ui.progress(left / total, f"{left:.0f} s")
```

### Courbe d'une fonction et ses paramètres

```python
import math

a, b = 1.0, 0.0
log_scale = False

def draw(ui):
    global a, b, log_scale
    a = ui.slider("a", a, -3.0, 3.0)
    b = ui.slider("b", b, -3.0, 3.0)
    log_scale = ui.checkbox("log", log_scale)
    xs = [i / 20 for i in range(1, 101)]
    ys = [a * x * x + b * x for x in xs]
    if log_scale:
        ys = [math.log10(abs(y) + 1e-9) for y in ys]
    ui.plot(ys, xs, color="#FFC84A", height=0.45)
```

### Échantillon aléatoire

```python
import random, statistics

values = [random.gauss(0, 1) for _ in range(200)]

def draw(ui):
    global values
    if ui.button("Nouvel échantillon"):
        values = [random.gauss(0, 1) for _ in range(200)]
    ui.text(f"moyenne {statistics.mean(values):+.3f}   écart type {statistics.stdev(values):.3f}")
    ui.plot(sorted(values))
```

## 8. Limites

- Les vidéos et les sons ne se pilotent pas depuis un script : ce sont des **widgets média** (voir le [mode d'emploi](MANUAL.fr.md#6-les-widgets)).
- Les contrôles ne tournent pas : un widget script n'est actif que s'il est droit à l'écran.
- L'état est perdu à la fermeture de la présentation ou quand son code change.
- Une image enregistre 2000 lignes au plus ; une compréhension de liste compte une ligne par élément.
- `ui.input` contient 1023 octets au plus.
- Pas de bac à sable : voir la section 5.
