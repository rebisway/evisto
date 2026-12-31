# Référence de l'API Python

*English version: [PYTHON-API.en.md](PYTHON-API.en.md).*

Si vous n'en avez jamais écrit, commencez par le [tutoriel](SCRIPT-TUTORIAL.fr.md). Pour des scripts complets et prêts à l'emploi, ouvrez les exemples `forms`, `interactive` et `python-examples` depuis le menu **Aide**.

![Un triangle dont on déplace les sommets](images/canvas.gif)

## Sommaire

1. [Comment fonctionne un script](#1-comment-fonctionne-un-script)
2. [Texte et mise en page](#2-texte-et-mise-en-page)
3. [Contrôles](#3-contrôles)
4. [Formulaires](#4-formulaires)
5. [Enregistrer et partager des données](#5-enregistrer-et-partager-des-données)
6. [Graphiques](#6-graphiques)
7. [Dessiner dans un repère](#7-dessiner-dans-un-repère)
8. [Temps et animation](#8-temps-et-animation)
9. [Se déplacer dans l'exposé](#9-se-déplacer-dans-lexposé)
10. [Clavier, manette et son](#10-clavier-manette-et-son)
11. [Tester](#11-tester)
12. [Sécurité](#12-sécurité)

## 1. Comment fonctionne un script

Il faut Python 3.12 ou plus récent, et une fonction, `draw(ui)` :

```python
clics = 0

def draw(ui):
    global clics
    if ui.button("Cliquez"):
        clics += 1
    ui.text(f"{clics} clics")
```

Evisto exécute le code une fois, puis appelle `draw` environ 60 fois par seconde tant que le script est à l'écran. Chaque fonction de `ui` dessine aussitôt quelque chose, sous l'élément précédent, et les contrôles renvoient leur valeur du moment. Pas d'objets à créer, pas d'événements à brancher.

Quelques règles à connaître dès le départ :

- **Les variables déclarées hors de `draw`** gardent leur valeur d'une image à l'autre. Déclarez-les `global` pour les modifier. Chaque script a ses propres variables.
- **Le libellé** identifie un contrôle : il doit donc être unique dans un script. Ce qui suit `##` reste caché : `"OK##1"` et `"OK##2"` affichent tous deux *OK*, et `"##nom"` n'affiche rien.
- **Les couleurs** s'écrivent `"#RRVVBB"`, ou `"#RRVVBBAA"` dans les graphiques et les dessins pour ajouter de la transparence.
- **La vitesse compte.** Gardez `draw` léger et préparez les gros calculs une fois pour toutes, en dehors.
- **En mode création**, la souris sélectionne et déplace le script. Appuyez sur **Ctrl+E** pour quitter ce mode et utiliser ses contrôles.

La taille du texte et de tous les contrôles vient de la propriété **Taille** du script.

## 2. Texte et mise en page

| Fonction | Effet |
|---|---|
| `ui.text(text, color=None)` | écrit un paragraphe, qui passe à la ligne selon la largeur du widget |
| `ui.shader(code, width=1, height=None, params=(), images=(), name="", repeat=False)` | une image calculée par la carte graphique ; voir plus bas |
| `ui.mesh(shape="cube", width=1, height=None, turn=0, tilt=0.5, ...)` | un solide en 3D ; voir plus bas |
| `ui.mesh_upload(vertices, indices=None)`, `ui.mesh_shape(shape, *size)`, `ui.mesh_update(handle, ...)`, `ui.mesh_release(handle)` | géométrie gardée sur la carte graphique |
| `ui.scene3d(draws, eye=..., target=..., fov=45, near=0.1, far=500, ...)` | maillages gardés dans une même vue ; voir plus bas |
| `ui.physics_world(nom, ...)`, `ui.physics_spawn(...)` et les autres | corps qui tombent, se heurtent et se tiennent ; voir [Physique](#physique) |
| `ui.read(name, places)` | les valeurs d’une passe ; voir plus bas |
| `ui.save_picture(name, scene)` | garde l’image d’une passe ; voir [Afficher et garder une passe](#afficher-et-garder-une-passe) |
| `ui.gpu_time(scene=None)` | le temps que prend la carte graphique ; voir [plus bas](#le-temps-de-la-carte-graphique) |
| `ui.image(file, width=1, opacity=1, button=False)` | affiche une image de la présentation ; voir plus bas |
| `ui.same_line()` | place l'élément suivant sur la même ligne |
| `ui.copy(text)` | met un texte dans le presse-papiers, par exemple à l'appui d'un bouton |
| `ui.separator()` | trace une ligne horizontale |
| `ui.spacing()` | laisse un peu d'espace vertical |
| `ui.begin_columns(widths)` | commence des colonnes : un nombre, ou des largeurs relatives comme `[3, 1]` |
| `ui.next_column()` | passe à la colonne suivante |
| `ui.end_columns()` | termine les colonnes |
| `ui.begin_overlay(name, width=0.27, edge=2.5, opened=False, pinned=False)` | superpose un panneau au bord droit de l’élément précédent |
| `ui.end_overlay()` | ferme le panneau et rétablit le curseur de mise en page |
| `ui.message_box(title, text, buttons=("OK",), size=1, fixed=False)` | ouvre une boîte de dialogue ; renvoie le bouton choisi, sinon `None` |
| `ui.input_box(title, question, value="", buttons=("OK", "Cancel"), size=1, fixed=False)` | la même boîte avec un champ de saisie ; renvoie `(accepté, texte)`, sinon `None` |
| `ui.toast(text, seconds=3)` | message bref en bas de l’écran, qui disparaît seul |
| `ui.tooltip(text)` | bulle d’aide sur l’élément précédent |
| `ui.tabs(label, index, names)` | rangée d’onglets ; renvoie l’indice de l’onglet choisi |

`ui.message_box` ne bloque pas le script : appelez-la à chaque image tant que la question se pose, et cessez dès qu’elle renvoie un bouton. **Entrée** choisit le premier bouton, **Échap** le dernier. Elle ne s’ouvre qu’en présentation ou lecture, quand le script reçoit les entrées.

```python
def draw(ui):
    if ui.button("Effacer"):
        ui.data["ask"] = True
    if ui.data.get("ask"):
        answer = ui.message_box("Effacer", "Effacer le meilleur score ?", ("Effacer", "Annuler"))
        if answer:
            ui.data["ask"] = False
            if answer == "Effacer":
                ui.data["best"] = 0
```

`size` règle le texte des deux boîtes : 1 est celui du script, 0,7 un texte plus petit, de 0,25 à 4. Ce texte suit le zoom de la diapo ; avec `fixed=True`, il se mesure au texte de l’interface d’Evisto et garde la même taille à l’écran quel que soit le zoom : `ui.message_box("Effacer", "Effacer le meilleur score ?", ("Effacer", "Annuler"), size=1.1, fixed=True)`.

`ui.input_box` s’appelle comme `ui.message_box`. `value` remplit le champ à l’ouverture, le premier bouton ou **Entrée** accepte. `ui.toast` s’appelle une fois, au moment de l’événement : appelée à chaque image, elle resterait affichée. Comme `ui.radio`, `ui.tabs` reçoit l’indice en cours et renvoie celui choisi ; le script dessine ensuite le contenu de l’onglet.

Appelez la superposition immédiatement après l’élément à couvrir, par exemple une vue `scene3d`, hors d’une disposition en colonnes, et après `end_canvas()` ou `end_chart()` pour un canevas ou un graphique. L’élément conserve sa taille. `width` est une fraction de sa largeur et `edge` la largeur du bandeau replié en multiples de la taille de police. Le résultat est `(visible, expanded, hovered)`. Passez la dernière valeur de `expanded` dans `opened` pour garder le panneau ouvert au survol, ou utilisez `pinned=True` pour l’épingler. Dessinez le contenu uniquement si `visible` est vrai. Appelez toujours `end_overlay()`. Lorsque `hovered` est vrai, ignorez les actions de la souris renvoyées par l’élément sous le panneau.

```python
def draw(ui):
    ui.begin_columns([2, 1])
    ui.text("Cette colonne est deux fois plus large.")
    ui.next_column()
    ui.text("Que celle-ci.", color="#FFC84A")
    ui.end_columns()
```

### Les images

`ui.image` affiche un fichier PNG, JPEG, BMP, GIF ou TGA rangé avec la présentation. Pour en ajouter un, le bouton **Insérer un fichier** de l'éditeur de scripts copie le fichier dans la présentation et écrit son nom là où vous tapez.

Partout où un fichier image est attendu, `"gen:nom"` désigne l'image du widget Génératif nommé `nom`.

`width` est une part de la place qui reste sur la ligne, de 0 à 1, et la hauteur suit. `opacity` va de 0 à 1. Avec `button=True`, l'image réagit à la souris et la fonction renvoie `True` quand on clique dessus.

```python
clics = 0

def draw(ui):
    global clics
    # la moitié de la largeur du widget ; True quand on clique dessus
    if ui.image("assets/bird.png", width=0.5, button=True):
        clics += 1
    ui.text(f"{clics} clics")
```

## 3. Contrôles

Donnez à un contrôle sa valeur actuelle et gardez celle qu'il renvoie.

| Fonction | Renvoie |
|---|---|
| `ui.button(label)` | `True` quand on clique dessus |
| `ui.checkbox(label, value)` | `True` ou `False` |
| `ui.slider(label, value, low, high)` | la valeur : des entiers si vous donnez un `int`, des décimales si vous donnez un `float` |
| `ui.combo(label, index, items)` | l'indice choisi dans une liste déroulante |
| `ui.radio(label, index, items, inline=False)` | l'indice choisi ; donnez -1 pour commencer sans réponse |
| `ui.input(label, text)` | le texte saisi sur une ligne |
| `ui.progress(fraction, text=None)` | rien : dessine une barre remplie de 0 à 1 |

```python
onde, pas = 0, 10

def draw(ui):
    global onde, pas
    onde = ui.combo("Onde", onde, ["sinus", "carré", "triangle"])
    pas = ui.slider("Pas", pas, 1, 50)
    ui.progress(pas / 50, f"{pas} sur 50")
```

## 4. Formulaires

![Un devis, un quiz, les résultats d'un questionnaire et un bilan](images/forms.png)

### `ui.number(label, value, low=None, high=None, step=None, format="%.2f")`

Un nombre à saisir, maintenu entre `low` et `high`. `step` ajoute des boutons - et +. Un `int` reste un `int`.

### `ui.date(label, value, days=None)`

Une date écrite `"2026-01-15"`, avec un calendrier pour la choisir. `days` reçoit sept noms courts, à partir du lundi : `["Lu", "Ma", "Me", "Je", "Ve", "Sa", "Di"]` pour un calendrier en français.

### `ui.text_area(label, text, lines=4)`

Un champ de texte sur plusieurs lignes.

### `ui.table(label, columns, rows, edit=False, new_row=None, widths=None, format="%.2f")`

Un tableau. `rows` est une liste de listes, et chaque cellule prend la forme qui convient à sa valeur : texte, nombre ou case à cocher.

| Argument | Rôle |
|---|---|
| `edit` | `True` pour rendre toutes les colonnes modifiables, ou la liste des indices de colonnes |
| `new_row` | la ligne ajoutée par le bouton **+** ; ajoute aussi un bouton **x** pour retirer une ligne |
| `widths` | les largeurs relatives des colonnes |
| `format` | l'écriture des nombres décimaux |

Le tableau modifie directement `rows`, et renvoie alors `True`.

```python
lignes = [["Conception", 2, 450.0], ["Formation", 1, 600.0]]

def draw(ui):
    ui.table("devis", ["Article", "Jours", "Prix"], lignes, edit=True,
             new_row=["", 1, 0.0], widths=[3, 1, 1.5])
    total = sum(jours * prix for _, jours, prix in lignes)
    ui.text(f"Total : {total:.2f} €", color="#FFC84A")
```

**Paquets d'une présentation.** Un dossier `packages` à côté de la présentation est ajouté au `sys.path` de ses scripts une fois ceux-ci autorisés. Il contient ce dont l'exposé a besoin, sans rien installer sur l'ordinateur : `python -m pip install --target packages <nom>`, lancé dans le dossier de la présentation, avec la même version de Python qu'Evisto. Copiez ce dossier avec la présentation. Ces fichiers ne font pas partie de l'examen des scripts : n'autorisez que les présentations dont l'origine est connue. L'éditeur de scripts les ouvre : la liste à côté du script choisit un fichier `.py` de `packages`, ou en crée un. **Enregistrer** l'écrit et relance les scripts ; un fichier `.evo` est enregistré avec lui.

L'éditeur de scripts affiche sous le code le temps pris par `draw` et `step`.

## 5. Enregistrer et partager des données

Deux dictionnaires sont communs à tous les scripts d'une présentation :

| Dictionnaire | Sa durée de vie | À utiliser pour |
|---|---|---|
| `ui.data` | enregistré avec la présentation | réponses, devis, meilleurs scores |
| `ui.shared` | jusqu'à la fermeture de la présentation | résultats transmis à d'autres diapos |

Pour une partie de jeu, voir [`ui.save`](#sauver-une-partie-en-plusieurs-versions).

`ui.data` contient tout ce qui s'écrit en JSON : textes, nombres, booléens, listes et dictionnaires.

Une liste ou un dictionnaire rangé dans `ui.data` ou `ui.shared` y est gardé en copie, qui note ses écritures (`append`, `lignes[i] = …`, `sort`, `ui.table` avec `edit=True`). Modifiez-le par la valeur lue dans `ui.data`, pas par l’objet que vous y avez rangé.

Un canal tableau (bloc **Tableau**) se lit comme une liste de nombres dans `ui.shared` et `ui.data`, et une liste de nombres qu'on y écrit peut être lue par le bloc **Lecture de tableau** et l'instrument **Barres d'un tableau** : `ui.shared["doubled"] = [2 * v for v in ui.shared.get("history", [])]`.

```python
ui.register("reponses", "inout")
ui.register("participants", "out")
reponses = ui.data.setdefault("reponses", [])
nom = ""

def draw(ui):
    global nom
    nom = ui.input("Votre nom", nom)
    if ui.button("Envoyer") and nom:
        reponses.append(nom)
        nom = ""
    ui.shared["participants"] = len(reponses)
    ui.text(", ".join(reponses))
```

### Sauver une partie, en plusieurs versions

`ui.data` garde une seule valeur, dans la présentation. `ui.save` garde plusieurs versions numérotées sous un même nom, à part : la présentation n’est pas modifiée.

```python
game = {"level": 1, "gold": 0}

def draw(ui):
    global game
    if ui.button("Explorer"):
        game["gold"] += 5
    if ui.button("Sauver"):
        ui.save("adventure", game, label=f"{game['gold']} pièces", keep=10)
    for saved in ui.saves("adventure"):
        if ui.button(f"{saved['version']}: {saved['label']}"):
            game = ui.load("adventure", saved["version"])
    ui.text(str(game))
```

![Une liste de parties sauvées, à charger ou à supprimer](images/saves.png)

| Fonction | Effet |
|---|---|
| `ui.save(name, value, version=None, label="", keep=0)` | sauve et renvoie le numéro de la version |
| `ui.load(name, version=None, default=None)` | relit une version, la plus récente par défaut ; `default` s’il n’y en a pas |
| `ui.saves(name)` | liste des versions : `{"version", "label", "time"}`, `time` en secondes comme `time.time()` |
| `ui.saves()` | liste des noms |
| `ui.delete_save(name, version=None)` | supprime une version, ou toutes |

- Sans `version`, chaque `save` crée la suivante ; `version=1` remplace la première. `keep=10` ne garde que les dix plus récentes.
- `value` contient ce qui s’écrit en JSON : textes, nombres, booléens, listes, dictionnaires. Un tuple revient en liste, et les clés d’un dictionnaire en textes.
- Les mêmes fonctions existent dans `io`, pour sauver depuis `step(io)`.
- Chaque présentation a ses propres sauvegardes, retrouvées d’après l’emplacement de son fichier ; elle doit donc avoir été enregistrée. Elles sont rangées dans le dossier `saves` des données d’Evisto.

Exemple : la diapo « Saved games » de `samples/python-examples`.

### Remplir d'autres diapos

N'importe quel texte ou forme peut afficher ces valeurs entre doubles accolades : `{{participants}}`, `{{reponses.0}}` pour le premier élément d'une liste, `{{quiz.score}}` pour une valeur rangée dans un dictionnaire. Evisto retient la dernière écriture d’un canal, quelle que soit sa source. Les accès par nom (`ui.shared["speed"]`, `ui.data.get("speed")`) lisent tous deux cette valeur. Les écritures dans `ui.data` sont enregistrées ; celles dans `ui.shared` restent temporaires. Les constantes globales `on`, `true` (1), `off`, `false` (0), `pi`, `tau`, `e` et `g` (9,80665 m/s²) sont accessibles par nom dans les deux dictionnaires et restent fixes.

| Écrit dans le texte | Affiché |
|---|---|
| `{{total:.2f}}` | deux décimales |
| `{{total:d}}` | un nombre entier |
| `{{taux:.1%}}` | un pourcentage |
| `{{nom\|à compléter}}` | le texte après la barre, en attendant la valeur |

Les mêmes noms servent dans la propriété **Visible si** d'un widget, avec des conditions comme `quiz`, `!quiz`, `quiz.score >= 3` ou `ville == Paris`. Le [manuel](MANUAL.fr.md#8-des-diapos-interactives) montre comment s'en servir.

### Canaux, propriétés et données

| Besoin | Fonction | Où la valeur se règle |
|---|---|---|
| relier le script aux autres widgets | `ui.register` | fils et listes de canaux |
| un réglage propre à ce widget | `ui.property` | propriétés du widget Script |
| garder ou partager un résultat | `ui.data`, `ui.shared` | dans le code |

### `ui.print_slide(slide=None)`, `ui.print_widget(element, slide=None)` et `ui.print_setup()`

Sous Windows, `ui.print_slide` imprime une diapo par feuille : la courante par défaut, `ui.print_slide(3)` la troisième, `ui.print_slide(0)` toutes. `ui.print_widget(2)` imprime le deuxième widget de la diapo, seul. `ui.print_setup` ouvre la fenêtre d’impression (imprimante, papier, orientation) ; sans elle, l’imprimante par défaut est utilisée en paysage. À appeler depuis un bouton : un seul document à la fois, à 5 s d’intervalle au moins.

```python
if ui.button("Imprimer le graphique"):
    ui.print_widget(2)
```

### `ui.lang`

Langue des textes de la présentation (`"fr-fr"`, `"en-us"`…), lue et modifiable dans `draw(ui)` ; une chaîne vide revient à celle de l’interface.

```python
if ui.button("English"):
    ui.lang = "en-us"
```

### Déclarer les canaux d'un script

`ui.register(name, direction="inout", kind=None, label=None, low=None, high=None)` affiche un canal dans les propriétés du widget Script et sur ses connecteurs. Elle retourne le nom du canal et ne modifie pas sa valeur.

| Argument | Contenu |
|---|---|
| `name` | nom du canal |
| `direction` | côté du connecteur, voir ci-dessous |
| `kind` | nature de la valeur, voir ci-dessous |
| `label` | libellé de l'infobulle, unité entre parenthèses : `"Pression (bar)"` |
| `low`, `high` | plage annoncée ; sans `kind`, le canal est un nombre |

| `direction` | Le script | Connecteur |
|---|---|---|
| `"in"` | lit le canal | à gauche |
| `"out"` | écrit le canal | à droite |
| `"inout"` | lit et écrit | des deux côtés |

| `kind` | Valeur attendue |
|---|---|
| `"switch"` | 0 ou 1 |
| `"number"` | nombre réel |
| `"index"` | rang dans une liste |
| `"note"` | note MIDI |

```python
ui.register("pression", "in", kind="number", label="Pression (bar)", low=0, high=10)
ui.register("alarme", "out", kind="switch")

def draw(ui):
    ui.shared["alarme"] = ui.shared.get("pression", 0) > 8
```

`kind`, `label` et la plage servent aux infobulles : la valeur n'est pas bornée. Les déclarations écrites en toutes lettres apparaissent avant l'exécution du script ; les noms calculés, à l'exécution. Les canaux déclarés figurent dans les listes de canaux des autres widgets.

Tirez un fil d'une sortie de script vers l'entrée d'un autre widget. Déposer une sortie modifiable sur une entrée de script attribue le nom du canal déclaré à cette sortie.

### Déclarer des propriétés

`ui.property(name, default="", kind=None, options=None)` ajoute une ligne aux propriétés du widget Script et retourne la valeur qu'on y saisit, ou `default`.

| `kind` | Champ dans les propriétés | Valeur retournée | Déduit sans `kind` quand |
|---|---|---|---|
| `"text"` | zone de saisie | `str` | `default` est un texte, ou absent |
| `"number"` | nombre | `int` ou `float` | `default` est un nombre |
| `"check"` | case à cocher | `bool` | `default` est `True` ou `False` |
| `"color"` | choix de couleur | `str` `"#RRGGBB"` | jamais |
| `"file"` | choix d'un fichier, copié dans la présentation | `str`, chemin du fichier | jamais |
| `"choice"` | liste déroulante | `str`, une des `options` | `options` est donné |
| `"list"` | un élément par ligne | `list` de `str` | `default` est une liste |

Écrivez les arguments en toutes lettres pour que les lignes apparaissent avant l'exécution du script.

```python
def draw(ui):
    titre = ui.property("titre", "Bonjour")
    couleur = ui.property("couleur", "#3090E0", kind="color")
    unite = ui.property("unité", "km", options=["km", "mi"])
    ui.text(f"{titre} ({unite})", color=couleur)
```

### Calculer sans dessiner : `step(io)`

Une fonction `step(io)`, définie en début de ligne, est appelée environ 60 fois par seconde dès que les scripts sont autorisés, quelle que soit la diapo affichée.

| Appel | Effet |
|---|---|
| `io.read(canal)` | valeur du canal |
| `io.take(canal)` | valeur du prochain événement du canal, `True` pour un événement sans valeur, `None` quand il n'y en a pas |
| `io.write(canal, valeur)` | écrit la valeur ; sans valeur, vide le canal |
| `io.add(canal, valeur)` | ajoute à la valeur actuelle |
| `io.emit(canal, valeur)` | envoie un événement |
| `io.log(*valeurs)` | écrit une ligne dans le journal, comme `print` et `ui.log` |
| `io.dt` | temps écoulé, en secondes |
| `io.save(nom, valeur)`, `io.load(nom)`, `io.saves(nom)`, `io.delete_save(nom)` | [sauver et relire](#sauver-une-partie-en-plusieurs-versions), comme dans `ui` |
| `io.physics_world(nom, ...)` et les autres | les fonctions de la [physique](#physique), les mêmes que dans `ui` |

| Valeur d'un canal | En Python |
|---|---|
| interrupteur | `bool` |
| nombre | `float` |
| texte | `str` |
| signal, tableau de nombres | `list` de `float` |
| fil libre, état indéterminé | `"Z"`, `"X"` |
| pas encore de valeur | `None` |

`step` a ses propres variables globales, distinctes de celles de `draw(ui)` : les deux échangent par les canaux. Un `step` qui dure plus d'une demi-seconde est arrêté par une erreur `TimeoutError` et n'est plus appelé tant que le code ne change pas. `io.emit("midi:keys", [0x90, 60, 100])` envoie un message MIDI aux instruments du bus `keys`.

Les événements d'un canal sont reçus à partir du premier `io.take`, et chacun est donné une seule fois : deux scripts qui prennent le même canal se les partagent. Une propriété déclarée au premier niveau (`vitesse = ui.property("vitesse", 2)`) a dans `step` la valeur réglée dans le panneau.

```python
ui.register("temperature", "in")
ui.register("chauffage", "out")

def step(io):
    io.write("chauffage", (io.read("temperature") or 0) < 20)

def draw(ui):
    ui.text(str(ui.shared.get("chauffage", False)))
```

### Piloter des instruments

Un widget **Instrument** montre la valeur d'un nom de `ui.shared` ou de `ui.data`, donné dans sa propriété **Canal**. Un script qui écrit la valeur fait bouger l'aiguille, sans code de dessin :

```python
import math

ui.register("speed", "out")
ui.register("overheat", "out")

def draw(ui):
    ui.shared["speed"] = 100 + 60 * math.sin(ui.time())
    ui.shared["overheat"] = ui.shared["speed"] > 150
```

Les nombres s'affichent tels quels ; `True` et `False` comptent pour 1 et 0, si bien qu'une LED s'allume avec une condition. Les instruments de toutes les diapos lisent ces valeurs, même quand le script est sur une autre diapo. Le [manuel](MANUAL.fr.md#instruments) décrit leurs propriétés.

Les widgets **Commande** (interrupteur, bouton, curseur, bouton rotatif, sélecteur) font l'inverse : ils écrivent leur valeur dans `ui.data` sous le nom de leur canal. Un script la lit, par exemple `if ui.data.get("pump"): ...`, et peut aussi l'écrire, pour bouger la commande.

Les widgets **Bloc** écrivent leur sortie à chaque image dans `ui.shared`, où un script la lit ; une valeur d'un script peut aussi alimenter un bloc, par le nom donné à son entrée. Les valeurs reçues par une **Connexion** (MQTT) arrivent de même dans `ui.shared`.

## 6. Graphiques

![Barres, courbes, points et camembert](images/charts.gif)

### `ui.plot(ys, xs=None, color=None, height=0.5)`

La façon la plus rapide de tracer une courbe. `height` est une fraction de la largeur.

### `ui.begin_chart(...)` et `ui.end_chart()`

Un graphique complet, avec des axes et une légende. Ajoutez autant de séries que vous voulez entre les deux appels.

```python
import math

def draw(ui):
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Ondes", x_label="x", y_range=(-1.2, 1.2)):
        ui.line("sinus", [math.sin(x + ui.time()) for x in xs], xs)
        ui.line("cosinus", [math.cos(x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

`begin_chart` accepte ces arguments :

| Argument | Rôle |
|---|---|
| `title=None` | affiché au-dessus du graphique ; prenez-en un différent pour chaque graphique d'un script |
| `height=0.5` | en fraction de la largeur |
| `x_label=None`, `y_label=None` | les noms des axes |
| `legend=True` | affiche les noms des séries |
| `equal=False` | prend la même échelle sur les deux axes |
| `x_range=None`, `y_range=None` | des limites fixes, sous la forme `(bas, haut)` ; sinon elles suivent les données |

| Série | Tracé |
|---|---|
| `ui.line(label, ys, xs=None, color=None, width=2, markers=False)` | une courbe |
| `ui.scatter(label, ys, xs=None, color=None, size=4)` | des points |
| `ui.bars(label, values, positions=None, color=None, width=0.67, horizontal=False)` | des barres |
| `ui.shade(label, ys, xs=None, color=None, base=0, alpha=0.35)` | une aire colorée |

### `ui.pie(labels, values, title=None, height=0.5, format="%.0f")`

Un camembert avec sa légende, en un seul appel. `format` règle l'écriture des valeurs, par exemple `"%.0f %%"`.

## 7. Dessiner dans un repère

![Pendule, orbites, interférences, lentille, ensemble de Julia et planche de Galton](images/interactive.png)

La zone de dessin a ses propres coordonnées : x va vers la droite et y vers le haut, comme en mathématiques. Un point est un couple `(x, y)`. Les tailles et les épaisseurs sont dans les unités de la diapo.

```python
import math

A, B, C = (-4, -3), (5, -3), (-1, 4)

def draw(ui):
    global A, B, C
    ui.begin_canvas((-8, 8), (-6, 6), grid=True)
    ui.polygon([A, B, C], fill="#5AA0FF40", color="#5AA0FF")
    ui.angle(B, A, C, color="#FFC84A")
    A = ui.point("A", A)
    B = ui.point("B", B)
    C = ui.point("C", C)
    ui.label(f"AB = {math.dist(A, B):.1f}", ((A[0] + B[0]) / 2, (A[1] + B[1]) / 2 - 0.6))
    ui.end_canvas()
```

### Ouvrir une zone de dessin

`ui.begin_canvas(x_range=(-10, 10), y_range=None, height=None, grid=False, axes=False, background=None, equal=True, mouse=False, over=False)`

| Argument | Rôle |
|---|---|
| `x_range`, `y_range` | la partie du plan à montrer |
| `height` | en fraction de la largeur ; par défaut, la zone remplit le reste du widget |
| `grid`, `axes` | dessine une grille, ou des axes gradués |
| `background` | une couleur de fond |
| `equal` | garde les cercles bien ronds ; mettez `False` pour étirer le dessin sur toute la zone |
| `mouse` | permet à `ui.mouse()` de suivre le pointeur |
| `over` | dessine sur l’élément précédent, un `ui.scene3d` par exemple, au lieu de se placer dessous : textes, mini-carte, viseur. L’élément reste visible et garde la souris |

Fermez-la avec `ui.end_canvas()`. Entre les deux, `ui.view()` renvoie la partie visible sous la forme `(x0, x1, y0, y1)`.

### Les figures

| Fonction | Tracé |
|---|---|
| `ui.segment(a, b, color=None, width=2, dashed=False)` | un segment |
| `ui.straight(a, b, color=None, width=2, dashed=False)` | la droite entière passant par deux points |
| `ui.arrow(a, b, color=None, width=2)` | une flèche |
| `ui.polyline(points, color=None, width=2, closed=False, dashed=False)` | un tracé passant par plusieurs points |
| `ui.polygon(points, fill=None, color=None, width=2)` | un polygone rempli |
| `ui.circle(center, radius, color=None, width=2, fill=None, dashed=False)` | un cercle |
| `ui.arc(center, radius, start, end, color=None, width=2)` | un arc, avec des angles en radians |
| `ui.angle(a, vertex, b, color=None, size=1, text=None)` | la marque d'un angle ; un angle droit reçoit un carré |
| `ui.dot(p, color=None, size=4, label=None)` | un point, avec un nom si vous voulez |
| `ui.label(text, p, color=None, size=1, align="center")` | un texte ; `align` vaut `"left"`, `"center"` ou `"right"` |
| `ui.cells(values, columns, palette, low=None, high=None)` | une grille de cases colorées |
| `ui.sprite(file, center, width=1, height=None, angle=0, flip=False, part=None, opacity=1)` | une image de la présentation |

`ui.cells` convient aux images et aux plateaux de jeu. `values` donne, ligne par ligne en partant du haut, l'indice de chaque couleur dans `palette` ; -1 laisse la case vide. `low` et `high` sont les coins inférieur gauche et supérieur droit de la grille, qui remplit sinon toute la zone. Pour une grande grille, donnez des `bytes` : c'est la forme la plus rapide.

### Des images dans le repère

`ui.sprite` pose une image par son centre, dans les unités du repère. Sans `height`, elle garde ses proportions. `angle` est en radians, dans le sens inverse des aiguilles d'une montre, et `flip=True` retourne l'image vers l'autre côté.

Un même fichier peut contenir plusieurs images côte à côte, comme les poses d'un personnage. `part=(colonne, ligne, colonnes, lignes)` en choisit une, en comptant à partir de 0 en haut à gauche. Après la dernière, on revient à la première : le temps suffit donc à l'animer.

```python
import math

def draw(ui):
    t = ui.time()
    ui.begin_canvas((-10, 10), (-5, 5), background="#16202E")
    # quatre poses côte à côte dans le fichier : la colonne tourne toute seule
    ui.sprite("assets/bird.png", (7 * math.sin(t), 2), width=4,
              flip=math.cos(t) < 0, part=(t * 10, 0, 4, 1))
    ui.end_canvas()
```

![Un oiseau qui suit la souris](images/pictures.png)

### La souris

- `ui.point(label, p, color=None, size=7)` dessine un point que l'on peut déplacer, et renvoie sa nouvelle position.
- `ui.mouse()` renvoie `(x, y, appuyé)` tant que le pointeur survole une zone ouverte avec `mouse=True`, et `None` sinon.

- `ui.wheel()` renvoie les crans de la molette pendant cette image (positifs en s'éloignant de vous), quand la diapo du script est affichée. Appelée à chaque image, elle empêche la molette de zoomer la vue.

- `ui.capture_keys(enabled=True, keys=None)` retire des touches à Evisto, qui n'y réagit plus : tout le clavier, ou les noms donnés dans `keys`. **F5** et **F6** restent toujours à Evisto. Appelez-la à chaque image ; elle agit quand la diapo du script est affichée. `ui.key` lit alors aussi `escape`, `home`, `end`, `pageup`, `pagedown` et `f1` à `f12`.

- `ui.capture_mouse(enabled=True, button="left")` capture la souris à la suite d’un clic gauche dans une zone ouverte avec `mouse=True` sur la diapo active. Le pointeur est masqué et la fonction renvoie `(dx, dy, gauche, droite)` avec les déplacements relatifs dans le repère du dessin et l’état des deux boutons. Elle renvoie `None` sans capture.

Appelez `ui.capture_mouse()` à chaque image pour garder la capture. Passez `False` pour la rendre explicitement. Échap ou la perte du focus rendent aussi la souris.

Sans canevas ouvert, `ui.capture_mouse()` s’applique à la vue `ui.scene3d(..., hover=True)` dessinée juste avant : le clic se fait dans la vue, et les déplacements sont des parts de sa largeur (1 = toute la largeur). Avec `button="right"`, c’est un appui du bouton droit dans la vue qui commence la capture : pour tourner une caméra tant qu’il est tenu, passez `False` dès que la dernière valeur, le bouton droit, vaut `False`. Le pointeur revient où il était.

```python
trace = []

def draw(ui):
    ui.begin_canvas((-10, 10), (-10, 10), background="#12151C", mouse=True)
    m = ui.mouse()
    if m and m[2]:
        trace.append((m[0], m[1]))
    ui.polyline(trace, "#FFC84A", 3)
    ui.end_canvas()
```

## 8. Temps et animation

![Un pendule double et une planète en orbite](images/physics.gif)

- `ui.time()` donne le temps en secondes. Utilisez-le quand une position ne dépend que du temps.
- `ui.dt()` donne le temps écoulé depuis l'image précédente. Utilisez-le pour faire avancer une simulation au même rythme sur tous les ordinateurs.

Les deux s'arrêtent quand le script est en pause.

```python
y, vitesse = 8.0, 0.0

def draw(ui):
    global y, vitesse
    vitesse -= 9.81 * ui.dt()
    y += vitesse * ui.dt()
    if y < 1:
        y, vitesse = 1.0, abs(vitesse) * 0.9
    ui.begin_canvas((-5, 5), (0, 10), axes=True)
    ui.circle((0, y), 1, fill="#F2785C")
    ui.end_canvas()
```

## 9. Se déplacer dans l'exposé

| Fonction | Où elle mène |
|---|---|
| `ui.goto(slide, element=None)` | à une diapo, désignée par son numéro ou son titre, et à l'un de ses éléments si vous donnez son numéro |
| `ui.next()`, `ui.previous()` | à l'étape suivante ou précédente |
| `ui.overview()` | à la vue d'ensemble |
| `ui.quit(always=False)` | hors de l'exposé |

`ui.quit` quitte l'exposé comme on y est entré : s'il a démarré seul à l'ouverture, Evisto se ferme ; si vous l'avez lancé, vous revenez en mode création. Avec `always=True`, Evisto se ferme dans les deux cas. Ce que contient `ui.data` est gardé comme à la fermeture de la fenêtre, et Evisto demande toujours quoi faire des modifications non enregistrées.

`ui.goto` ouvre aussi une diapo dont la case **Visible** est décochée : un moyen simple de garder une solution ou des détails en réserve.

```python
def draw(ui):
    if ui.button("Voir la solution"):
        ui.goto("Solution")
```

## 10. Clavier, manette et son

![Des blocs qui tombent et un casse-brique](images/games.gif)

### Les touches

| Fonction | Renvoie |
|---|---|
| `ui.key(name, repeat=False)` | `True` quand on appuie sur la touche ; avec `repeat=True`, de nouveau tant qu'on la maintient |
| `ui.key_down(name)` | `True` aussi longtemps que la touche est enfoncée |
| `ui.active()` | `True` tant que la diapo du script est celle en cours |
| `ui.action(nom)` | `True` une fois, après un clic sur un widget dont le **Lien** est **Action d'un script** avec ce nom |

Les noms sont les lettres, les chiffres, `+`, `-`, `left`, `right`, `up`, `down`, `space`, `enter`, `tab`, `backspace`, `delete`, `shift`, `ctrl` et `alt`.

**Des boutons dessinés sur la diapo.** N'importe quel widget, une forme, une image ou un objet, peut agir sur un script : donnez-lui le **Lien** **Action d'un script** et un nom, comme `suivant`. Pendant l'exposé, un clic dessus rend `ui.action("suivant")` vrai une fois, dans chaque script qui le demande. Le bouton garde l'allure que vous lui avez donnée, et le script reste un simple dessin.

Le script reçoit les touches tant que sa diapo est celle en cours. Une touche qu'il utilise ne fait plus avancer l'exposé ; Page précédente, Page suivante, Origine et Échap restent toujours à vous.

### Les manettes et joysticks

`ui.gamepad(name, device=0)` lit une entrée sur la diapo active. Les emplacements de manette commencent à 0. La fonction renvoie `None` si la diapo est inactive, si la manette est absente ou si l’entrée est indisponible.

| Entrées | Valeurs |
|---|---|
| `left_x`, `left_y`, `right_x`, `right_y` | De −1 à 1. Droite et haut sont positifs. |
| `left_trigger`, `right_trigger` | De 0 à 1. |
| `a`, `b`, `x`, `y`, `start`, `back`, `guide`, `left_bumper`, `right_bumper`, `left_thumb`, `right_thumb`, `up`, `right`, `down`, `left` | 0 au repos, 1 si enfoncé. |
| `axis0`, `button0`, `hat0`, etc. | Entrées brutes du joystick. Pour un chapeau, additionnez les bits haut 1, droite 2, bas 4 et gauche 8. |

Le script peut appliquer une zone morte aux axes et comparer l’état d’un bouton à celui de l’image précédente pour détecter un appui. L’exemple [Manette](../samples/gamepad/) affiche les axes et le bouton principal.

### Les sons

| Fonction | Son |
|---|---|
| `ui.sound(file, volume=1, loop=False, pan=0, pitch=1)` | un fichier son de la présentation, par exemple `"assets/cloche.wav"` |
| `ui.beep(frequency=440, duration=0.15, volume=0.3, wave="sine")` | une seule note |
| `ui.tune(notes, tempo=120, volume=0.3, wave="square", loop=False)` | une mélodie |
| `ui.stop_sound(file=None)` | arrête les sons du script, ou seulement ceux de ce fichier |
| `ui.sounding()` | rien : renvoie `True` pendant qu'un son est joué |

Une mélodie est un texte : `"C4 E4:0.5 -:1 G4:2"`. Les notes suivent la notation anglaise (C = do, D = ré, E = mi, F = fa, G = sol, A = la, B = si), suivies de l'octave et de la durée en temps ; `-` est un silence, `#` et `b` sont le dièse et le bémol, et `|` peut séparer les mesures. Les ondes disponibles sont `sine` (sinus), `square` (carré), `triangle` et `noise` (bruit).

Les sons en boucle s'arrêtent quand vous quittez la diapo, et les scripts restent silencieux en mode création.

`pan` place un son entre le haut-parleur gauche (-1) et le droit (1). `pitch` est sa vitesse, de 0,25 à 4 : à 2, il est une octave plus haut et deux fois plus court. Pour déplacer un son en boucle, rappelez `ui.sound` avec `loop=True` et le même fichier : il continue avec le nouveau volume, la nouvelle place et la nouvelle vitesse.

```python
import math

def draw(ui):
    side = math.sin(ui.time())
    ui.begin_canvas((-10, 10), (-5, 5))
    ui.circle((9 * side, 0), 1, fill="#6FCF97")
    ui.end_canvas()
    ui.sound("assets/moteur.wav", volume=0.5, loop=True, pan=0.8 * side, pitch=1 + 0.1 * side)
```

```python
x = 0.0

def draw(ui):
    global x
    if ui.key_down("left"):
        x -= 8 * ui.dt()
    if ui.key_down("right"):
        x += 8 * ui.dt()
    if ui.key("space"):
        ui.tune("C5:0.25 E5:0.25 G5:0.5")
    ui.begin_canvas((-10, 10), (-5, 5))
    ui.circle((x, 0), 1, fill="#6FCF97")
    ui.label("Gauche, Droite, Espace", (0, -4))
    ui.end_canvas()
```

## 11. Tester

Double-cliquez sur le script en mode création pour ouvrir l'[éditeur de scripts](MANUAL.fr.md#écrire-et-tester-un-script). Le script redémarre à chaque changement, et la ligne à corriger est soulignée en rouge.

![L'éditeur de scripts](images/script-editor.png)

- `print(...)` ou `ui.log(...)` écrit dans le journal, que **Ctrl+L** ouvre.
- **Pause** fige l'animation.
- **Enregistrer une image** enregistre une exécution de `draw`. Parcourez-la ligne par ligne en observant la valeur de chaque variable.

## 12. Sécurité

Un script s'exécute avec vos droits, comme tout programme de votre ordinateur. C'est pourquoi Evisto vous montre les scripts d'une présentation que vous recevez avant de les lancer. **Autorisez ceux des personnes en qui vous avez confiance.**

Pour vous aider à les lire, la fenêtre **Scripts Python** (aussi dans le menu **Édition**) signale ce qui mérite votre attention :

| Couleur | Signification |
|---|---|
| rouge | un accès aux fichiers, au système ou au réseau (`open`, `os`, `subprocess`, `socket`...), ou du code fabriqué à la volée (`exec`, `eval`...) |
| orange | un module qu'Evisto ne connaît pas, ou un accès indirect aux objets (`getattr`, `globals`...) |

Les scripts qui s'appuient sur les modules courants passent sans remarque : `math`, `random`, `statistics`, `time`, `datetime`, `itertools`, `functools`, `collections`, `fractions`, `decimal`, `colorsys`, `string`, `re`, `json`, `dataclasses` et quelques autres.

Cochez **Toujours autoriser ces scripts tant qu'ils ne changent pas** et Evisto retiendra votre choix, jusqu'au moindre caractère modifié. Vous pouvez revenir dessus dans **Préférences > Scripts de confiance**.

## Shaders

`ui.shader` dessine un shader de fragment : du GLSL qui définit `vec4 shade(vec2 uv)`, avec `uv` partant de (0, 0) en haut à gauche. `width` est une part de la place restante, `height` est dans l’unité des tailles de l’interface (carré si absent). Le shader lit `param[0].xyz` (temps, largeur, hauteur) ; `params` remplit les nombres suivants, de `param[0].w` à `param[7].w`. Une erreur de compilation lève `ValueError` avec le journal du compilateur. `images` liste jusqu’à quatre fichiers image de la présentation, lus comme `sampler2D image0` à `image3`, par exemple `texture(image0, uv)`. Avec `name`, l’image est une passe : une entrée `"@name"` de `images` lit sa dernière image, y compris depuis le même appel (rétroaction : traînées, ondes). Une passe garde des nombres flottants sur 16 bits, négatifs compris : elle peut tenir l’état d’une simulation.

```python
RINGS = '''
vec4 shade(vec2 uv)
{
    float d = length(uv - 0.5);
    return vec4(vec3(0.5 + 0.5 * sin(d * param[0].w - 3.0 * param[0].x)), 1.0);
}
'''

def draw(ui):
    ui.shader(RINGS, width=0.5, params=[60])
```

## Solides 3D

Deux fonctions dessinent dans l’espace : `ui.mesh` pour un solide, décrit à chaque image, et `ui.scene3d` pour une scène de plusieurs maillages gardés sur la carte graphique.

### Un solide

```python
def draw(ui):
    for i, shape in enumerate(("cube", "sphere", "torus", "relief")):
        if i:
            ui.same_line()
        ui.mesh(shape, width=1 / (4 - i), turn=0.1, tilt=0.65, color="#2E7D6B", accent="#FFC857")
```

![Cube, sphère, tore et relief](images/solids.png)

| Paramètre | Effet |
|---|---|
| `shape` | `"cube"`, `"sphere"`, `"torus"`, `"relief"`, ou une liste de points |
| `turn`, `tilt` | la vue : `turn` tourne autour de la verticale (1 = un tour) ; `tilt` vaut 0,5 de face, 1 de dessus |
| `color`, `accent`, `background` | couleurs du bas, du haut et du fond |
| `detail`, `seed` | pour le relief : finesse de 1 à 10, et tirage |
| `image` | un fichier image posé sur le solide |

Pour votre propre solide, donnez une liste de points, trois par triangle (60 000 au plus), entre -1,3 et 1,3 environ. Écrit `(x, y, z, u, v)`, un point place aussi l’image.

```python
PYRAMID = [(-0.75, -0.7, -0.75), (0.75, -0.7, -0.75), (0, 0.75, 0),   (0.75, -0.7, -0.75), (0.75, -0.7, 0.75), (0, 0.75, 0),
           (0.75, -0.7, 0.75), (-0.75, -0.7, 0.75), (0, 0.75, 0),     (-0.75, -0.7, 0.75), (-0.75, -0.7, -0.75), (0, 0.75, 0)]

def draw(ui):
    ui.mesh(PYRAMID, turn=0.1, tilt=0.65)
```

### Des copies

`instances` répète le solide : une liste de `(x, y, z)`, suivis au choix d’une échelle et d’une rotation en tours (20 000 copies au plus).

```python
import math

def draw(ui):
    cercle = [(3 * math.cos(a), 0, 3 * math.sin(a), 0.5, a / math.tau)   # x, y, z, échelle, rotation
            for a in (i * math.tau / 12 for i in range(12))]
    ui.mesh("cube", instances=cercle, distance=11, tilt=0.7)
```

![Douze cubes en cercle et une sphère rayée](images/solids-copies.png)

### La caméra

| Paramètre | Effet |
|---|---|
| `distance` | éloignement, 4 par défaut |
| `target` | le point regardé |
| `fov` | ouverture, en degrés |
| `eye` | place la caméra librement ; remplace `turn`, `tilt` et `distance` |
| `smooth` | temps, en secondes, que met la caméra à suivre `target` et `eye` |
| `path`, `at` | un parcours de caméra, et l’avancement, de 0 à 1 |

Après un clic sur le solide, la souris et le clavier déplacent la caméra, sauf quand `eye` la place :

| `camera` | Glisser | Bouton droit | Molette | Touches |
|---|---|---|---|---|
| `"orbit"` | tourne | déplace | zoome | |
| `"iso"`, sans perspective | déplace | déplace | zoome | flèches gauche et droite : un quart de tour |
| `"fps"` | regarde autour | regarde autour | | flèches, ZQSD ou WASD : avancer |

Suivre un objet :

```python
import math

def draw(ui):
    auto = (6 * math.cos(ui.time()), 0, 6 * math.sin(ui.time()))
    ui.mesh("cube", instances=[auto, (0, 0, 0)], target=auto, distance=10, tilt=0.7, smooth=0.4)
```

Le long d’un parcours, une liste de positions ou de couples `(position, cible)` :

```python
PARCOURS = [((0, 1, -6), (0, 0, 0)),
        ((6, 2, 0), (0, 0, 0)),
        ((0, 4, 6), (0, 0, 0))]

def draw(ui):
    at = ui.slider("Avancement", ui.data.get("at", 0.0), 0.0, 1.0)
    ui.data["at"] = at
    ui.mesh("torus", path=PARCOURS, at=at)
```

### Son propre shader

`shader` remplace l’éclairage : du code GLSL qui définit `shade` et renvoie une couleur.

```python
BANDES = """
vec4 shade(vec3 position, vec3 normal, vec2 uv)
{
    float lumiere = 0.3 + 0.7 * max(dot(normal, param[0].xyz), 0.0);
    float bande = step(0.5, fract(position.y * param[3].x + param[0].w));
    return vec4(mix(param[1].rgb, param[2].rgb, bande) * lumiere, 1.0);
}
"""

def draw(ui):
    ui.mesh("sphere", shader=BANDES, params=[4], color="#1B4965", accent="#FFC857")
```

| Lu par le shader | Contenu |
|---|---|
| `position`, `normal`, `uv` | le point dessiné |
| `param[0]` | `xyz` : direction de la lumière, `w` : temps en secondes |
| `param[1]`, `param[2]` | `color` et `accent` |
| `param[3]` | les quatre nombres de `params` |
| `image0` à `image3` | les fichiers de `images` ; `image` est le premier, et `"@nom"` lit une passe |

Avec `name`, l’image du solide devient une passe, qu’un `ui.shader` peut retraiter : `ui.mesh("torus", name="tore")`, puis `ui.shader(FLOU, images=["@tore"])`.

### Les clics

`ui.mesh` renvoie `(i, x, y, z)` quand on clique sur le solide : le numéro de la copie, puis le point dans son espace. Sinon, il renvoie `None`.

```python
CUBES = [(-2, 0, 0), (0, 0, 0), (2, 0, 0)]
touche = None

def draw(ui):
    global touche
    clic = ui.mesh("cube", instances=CUBES, distance=9)
    if clic:
        touche = clic[0]
    ui.text("Cliquez sur un cube" if touche is None else f"Cube {touche}")
```

Avec `hover=True`, il renvoie `(i, x, y, z, appuyé)` tant que le pointeur est sur le solide. Le bouton gauche revient alors au script, et le droit déplace la caméra.

### Une scène de plusieurs maillages

Gardez les maillages une fois, puis donnez leurs numéros et leurs places à chaque image.

```python
maillages = {}

def draw(ui):
    if not maillages:   # envoyés une fois, puis gardés sur la carte graphique
        maillages["sol"] = ui.mesh_shape("box", 12, 0.2, 12)
        maillages["tronc"] = ui.mesh_shape("cylinder", 0.2, 1.5)
        maillages["feuilles"] = ui.mesh_shape("sphere", 0.9)
    objets = [{"mesh": maillages["sol"], "at": (0, -0.1, 0), "color": "#4E7A45"}]
    for x in (-3, 0, 3):
        objets.append({"mesh": maillages["tronc"], "at": (x, 0.75, 0), "color": "#8A5A33"})
        objets.append({"mesh": maillages["feuilles"], "at": (x, 2.1, 0), "color": "#7FB069"})
    ui.scene3d(objets, eye=(5, 5, -9), target=(0, 1, 0), background="#1B2430")
```

![Trois arbres sur une pelouse](images/scene3d.png)

| Fonction | Effet |
|---|---|
| `ui.mesh_shape(forme, *taille)` | garde une forme simple : `("box", largeur, hauteur, profondeur)`, `("sphere", rayon)`, `("capsule", rayon, hauteur)`, `("cylinder", rayon, hauteur)` |
| `ui.mesh_upload(vertices, indices=None)` | garde vos propres triangles |
| `ui.mesh_update(numéro, vertices, indices=None)` | les remplace sous le même numéro |
| `ui.mesh_release(numéro)` | les libère |
| `ui.copies_upload(transforms)` | garde des copies, voir `transforms` plus bas |
| `ui.copies_update(numéro, transforms)` | les remplace sous le même numéro |
| `ui.copies_release(numéro)` | les libère |
| `ui.scene3d(draws, eye, target, fov, near, far, ...)` | dessine la scène |

Une forme est placée autour de son centre, l’axe vertical ; la hauteur d’une capsule comprend ses bouts arrondis. `vertices` est un tampon de flottants 32 bits (`array("f")`, `memoryview`), 8 par sommet : position, normale, uv. `indices` contient des entiers non signés de 16 ou 32 bits. Un script garde au plus 8192 maillages, libérés quand son code change ou que la présentation est fermée.

Chaque élément de `draws` est le numéro d’un maillage, ou un dictionnaire :

| Clé | Contenu |
|---|---|
| `mesh` | son numéro |
| `at` | `(x, y, z)` |
| `turn` | en tours : lacet, ou `(lacet, tangage, roulis)` |
| `scale`, `color` | taille et couleur |
| `params` | quatre nombres pour le shader |
| `transforms` | de nombreuses copies d’un coup : un tampon, ou le numéro de copies gardées |
| `bodies` | `"monde/groupe"` : une copie par corps de la [physique](#physique) |
| `soft` | `"monde/nom"`, à la place de `mesh` : un [corps mou](#corps-mous) |
| `buffer` | nom d’un tampon : une copie par élément [calculé](#dessiner-les-éléments-calculés) |
| `blend` | `True` : [transparent](#éléments-transparents) |
| `shadow` | `False` : ne porte pas d’[ombre](#lumière-et-ombres) |
| `shown` | `False` : seule son [ombre](#lumière-et-ombres) est là |
| `pick` | `False` : ignoré par [le pointeur](#pointer-dans-une-scène) |

`transforms` est un tampon de flottants 32 bits, 8 par copie : `x, y, z, échelle`, puis un quaternion unitaire `x, y, z, w` (`0, 0, 0, 1` : pas de rotation), pour 1 000 000 de copies au plus. `at`, `turn` et `scale` placent alors tout le groupe. OpenGL dessine les copies une par une, plus lentement. Des copies qui ne changent pas d’une image à l’autre gagnent à être gardées par `ui.copies_upload` : elles ne sont envoyées qu’une fois.

`shader`, `images` et `name` s’emploient comme pour `ui.mesh`, pour toute la scène. Avec `name` et `shown=False`, la scène n’est qu’une passe : elle ne prend pas de place, `width` et `height` donnent la taille de son image, et une autre scène dessinée ensuite peut la lire (miroir, écran, reflet sur l’eau).

### Déplacer les sommets

`vertex` est du GLSL qui définit `vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at)`, appelé pour chaque sommet : il renvoie sa nouvelle place. `position` est dans la scène, `at` est la place de sa copie, et `param[]` est celui du shader. Le vent dans les feuilles, des vagues ou un drapeau ne coûtent alors rien au script. Le pointeur et les normales ne suivent pas ce déplacement. S’emploie avec ou sans `shader`.

```python
WIND = """
vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at)
{
    float high = position.y - at.y;
    return position + vec3(0.2 * high * high * sin(2.0 * param[0].w + at.x), 0.0, 0.0);
}
"""
ui.scene3d([{"mesh": herbe, "transforms": champ}], vertex=WIND)
```

### Éléments transparents

Avec `"blend": True`, l’alpha de la couleur (`"#66CCFF66"`) laisse voir ce qui est derrière : vitre, eau, fumée. Un `shader` le trouve dans `param[1].a`, qui vaut 1 sinon, et décide par l’alpha qu’il renvoie. Ces éléments sont dessinés après les autres, du plus lointain au plus proche ; les copies d’un même élément ne sont pas triées.

### Lumière et ombres

`light=(x, y, z)` est la direction du soleil, vue de la scène. `shadow=(x, y, z, rayon)` lui fait porter des ombres dans cette boule, à placer autour de ce qu’on regarde : plus elle est petite, plus elles sont nettes. Un cinquième nombre règle les pixels de l’image où elles sont lues, de 64 à 8192 (2048 par défaut). Tout est dessiné une fois de plus pour elle.

```python
ui.scene3d(objets, light=(0.5, 0.7, -0.4), shadow=(0, 0, 0, 14))
```

Un `shader` appelle `float sunlight()` : 0 à l’ombre, 1 à la lumière. Vulkan seulement : ailleurs, elle vaut toujours 1. Les éléments transparents ne portent pas d’ombre.

Avec `"shown": False`, un élément porte son ombre sans être dessiné, ni trouvé par le pointeur. Un maillage simple peut ainsi porter l’ombre d’un maillage détaillé : dessinez l’arbre avec `"shadow": False`, et un arbre grossier à la même place avec `"shown": False`.

### Répéter les images

Une image lue par un shader s’arrête à ses bords : au-delà, ses derniers pixels se prolongent. Avec `repeat=True`, dans `ui.scene3d` et `ui.shader`, les fichiers image recommencent, sans raccord visible : une petite image d’herbe ou de pierre couvre tout un sol. Les passes (`"@nom"`) s’arrêtent toujours à leurs bords.

```python
SOL = "vec4 shade(vec3 position, vec3 normal, vec2 uv) { return texture(image0, position.xz * 0.5); }"
ui.scene3d([sol], shader=SOL, images=["assets/herbe.png"], repeat=True)
```

### Pointer dans une scène

Avec `hover=True`, `ui.scene3d` indique ce qui se trouve sous le pointeur : `(élément, copie, x, y, z, gauche, droit)`, ou `None` s’il n’y a rien.

| Valeur | Contenu |
|---|---|
| `élément` | la place de l’élément dans `draws`, à partir de 0 |
| `copie` | le numéro de la copie dans `transforms` ou `bodies`, 0 sans copies |
| `x`, `y`, `z` | le point, dans la scène |
| `gauche`, `droit` | `True` tant que le bouton est enfoncé |

```python
maillages = {}
ARBRES = [(-3, 0, 0), (0, 0, 2), (3, 0, 0)]
vise = choisi = None

def draw(ui):
    global vise, choisi
    if not maillages:
        maillages["sol"] = ui.mesh_shape("box", 12, 0.2, 12)
        maillages["arbre"] = ui.mesh_shape("capsule", 0.7, 3)
        maillages["repère"] = ui.mesh_shape("cylinder", 0.4, 0.05)
    objets = [{"mesh": maillages["sol"], "at": (0, -0.1, 0), "color": "#4E7A45"}]
    for i, (x, y, z) in enumerate(ARBRES):
        objets.append({"mesh": maillages["arbre"], "at": (x, 1.5, z), "color": "#FFC857" if choisi == i + 1 else "#7FB069"})
    if vise and vise[0] == 0:                       # un repère au sol, sous le pointeur
        objets.append({"mesh": maillages["repère"], "at": vise[2:5], "color": "#FFFFFF", "pick": False})
    vise = ui.scene3d(objets, eye=(5, 6, -9), target=(0, 1, 0), background="#1B2430", hover=True)
    if vise and vise[5]:                            # bouton gauche
        choisi = vise[0]
```

![L’arbre choisi est jaune, un repère suit le pointeur au sol](images/scene3d-hover.png)

`"pick": False` écarte un élément : le pointeur passe au travers, comme ici pour le repère. Les copies d’un `buffer` sont toujours écartées : leurs places ne sont que sur la carte graphique.

### Lisser les bords

`samples` lisse les bords, dans `ui.mesh` comme dans `ui.scene3d` : 1 (tels quels), 2, 4 ou 8. Plus il y en a, plus les bords sont lisses, et plus la carte graphique travaille.

```python
def draw(ui):
    ui.mesh("cube", width=0.5, turn=0.1, tilt=0.6, distance=9)
    ui.same_line()
    ui.mesh("cube", turn=0.1, tilt=0.6, distance=9, samples=8)
```

![Le même cube, agrandi : des bords en escalier, puis lissés](images/smooth-edges.png)

Une carte graphique qui en propose moins prend le nombre le plus proche en dessous.

### Une image plus légère

`resolution`, de 0,1 à 1, fait calculer à `ui.scene3d` une image plus petite, puis l’étire à sa place. La scène garde sa taille sur la diapo, et le pointeur trouve toujours ce qui est dessous. À 0,7, la carte graphique calcule deux fois moins de pixels : l’image est un peu plus douce, et une scène lourde bien plus rapide. Avec `samples`, les bords restent nets.

```python
cube = None

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    sharp = ui.slider("Résolution", ui.data.get("sharp", 1.0), 0.1, 1.0)
    ui.data["sharp"] = sharp
    ui.scene3d([{"mesh": cube, "turn": 0.1}], eye=(2, 2, -3), height=300, samples=4, resolution=sharp)
```

## Physique

Un *monde* contient des *groupes* de corps de même forme. Tous deux sont désignés par un nom, valable dans toute la présentation : le `step(io)` d’un script peut faire bouger ce que montre le `draw(ui)` d’un autre. Les fonctions sont les mêmes dans `ui` et dans `io`.

```python
cube = None

def step(io):
    if io.physics_world("demo"):   # vrai s'il vient d'être créé : le moment de le remplir
        io.physics_spawn("demo", "sol", ("box", 40, 1, 40), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("demo", "cubes", ("box", 1, 1, 1), [(i % 10, 2 + i // 10, 0) for i in range(200)])
    io.physics_push("demo", "cubes", force=(io.read("vent") or 0, 0, 0))

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    ui.scene3d([{"mesh": cube, "bodies": "demo/cubes", "color": "#CC9933"}], eye=(5, 12, -30), target=(5, 6, 0))
```

Les unités sont le mètre, la seconde, le kilogramme et le newton ; Y va vers le haut. Les mondes suivent l’horloge de la simulation : pause, pas à pas, vitesse. Quand un pas demande plus de calcul que le 1/60 s qu’il couvre, la simulation ralentit et l’affichage reste fluide. Le résultat d’un pas se lit au pas suivant. Un monde disparaît avec le script qui l’a créé, quand son code change et à la remise à zéro ; il se fige tant que ce script est inactif, ou n’est plus dessiné pour un monde créé par `draw(ui)`. L’exemple `physics` montre des cubes, des liaisons, un moteur, un capteur et un rayon.

| Fonction | Effet |
|---|---|
| `physics_world(name, gravity=(0, -9.81, 0), bodies=4096, plane=False, manual=False, precision=1)` | ouvre un monde, `True` s'il vient d'être créé ; `bodies` : nombre de corps au plus ; `plane` : les corps restent dans le plan X, Y ; `manual` : il n'avance que par `physics_step` ; `precision` : calculs de collision par pas |
| `physics_spawn(world, group, shape, places, motion="dynamic", mass=1, friction=0.5, bounce=0, fast=False)` | crée un groupe, un corps par place ; `fast` : pour les corps qui traverseraient un mur entre deux pas |
| `physics_remove(world, group=None)` | retire un groupe, ou le monde entier ; `False` s'il n'y en a pas |
| `physics_body(world, group, index=0)` | `{"at", "turn", "velocity", "spin", "active"}`, ou `None` |
| `physics_set(world, group, index=0, at=None, turn=None, velocity=None, spin=None)` | impose ce qui est donné |
| `physics_push(world, group, force=None, torque=None, impulse=None, index=None, forces=None)` | pousse un corps, ou tout le groupe sans `index` ; une force dure un pas, une impulsion est un choc ; `forces` : un tampon de flottants 32 bits, 8 par corps (force x, y, z, 0, couple x, y, z, 0), ou le nom d’un [tampon de la carte graphique](#des-forces-pour-la-physique) |
| `physics_joint(world, name, kind, a, b=None, at=(0, 0, 0), to=None, axis=(0, 0, 1), limits=None, spring=0, damping=0, collide=False, over=None, ratio=1)` | attache `a` à `b`, ou au monde |
| `physics_unjoin(world, name)` | retire une liaison |
| `physics_motor(world, joint, speed=None, target=None, limit=0, spring=2, damping=1)` | mène un pivot ou une glissière à une vitesse ou à une position ; sans l'une ni l'autre : arrêté |
| `physics_reel(world, joint, length)` | fixe la plus grande longueur d'une `"distance"` ou d'une `"pulley"` : un treuil, à appeler à chaque pas |
| `physics_joint_value(world, joint)` | angle d'un pivot (radians), position d'une glissière, longueur d'une distance ou d'une poulie, ou `None` |
| `physics_ray(world, origin, direction, distance=1000)` | premier corps rencontré : `{"body", "distance", "at", "normal"}`, ou `None` ; une liste d'origines donne une liste |
| `physics_around(world, center, radius)` | les corps dans une sphère, `[(groupe, indice), ...]` |
| `physics_contacts(world, group=None, state=None)` | contacts du dernier pas : `{"a", "b", "at", "normal", "state", "sensor"}` ; `state` vaut `"began"` (début), `"stays"` (continue) ou `"ended"` (fin) |
| `physics_transforms(world, group)` | tableau de flottants 32 bits, 8 par corps, comme `transforms` ; ou `None` |
| `physics_step(world, dt)` | fait avancer un monde manuel |
| `physics_stats(world)` | `{"bodies", "active", "contacts", "ms", "full"}`, ou `None` |

- **Formes** : `("box", largeur, hauteur, profondeur)`, `("sphere", rayon)`, `("capsule", rayon, hauteur)`, `("cylinder", rayon, hauteur)`, `("hull", points)` (enveloppe), `("mesh", points, indices)` (triangles), `("relief", largeur, hauteur, profondeur, colonnes, hauteurs)`. Les quatre premières sont celles de `ui.mesh_shape`, avec les mêmes mesures. Maillages et reliefs sont immobiles.
- **Places** : une liste de `(x, y, z)`, `(x, y, z, échelle)` ou `(x, y, z, échelle, qx, qy, qz, qw)`, ou un tampon de flottants 32 bits, 8 par corps.
- **Mouvement** : `"dynamic"` tombe et se pousse, `"static"` ne bouge jamais, `"kinematic"` va où `physics_set` l’envoie et pousse les autres, `"sensor"` n’arrête rien et signale seulement ses contacts.
- **Liaisons** : `"fixed"` (encastrement), `"point"` (rotule), `"hinge"` (pivot), `"slider"` (glissière), `"distance"`, `"pulley"` (poulie). Un corps s’écrit `"groupe"` (le premier) ou `("groupe", indice)` ; `at`, `to` et `axis` sont des places et une direction du monde, au moment de la création. `limits` vaut `(bas, haut)`, en radians ou en mètres. Une poulie est une corde de `at` sur `a` à `to` sur `b`, qui passe par les deux points de `over`, `((x, y, z), (x, y, z))`, du côté de `a` puis de `b` ; sa longueur est celle de `b` à son point, plus `ratio` fois celle de `a` : avec un rapport de 2, `a` bouge deux fois moins et est tiré deux fois plus fort. La corde peut se détendre.
- **Rotations** : un quaternion de la physique et `turn` de `ui.scene3d` vont dans le même sens : autour d’un axe pointé vers vous, un angle positif tourne dans le sens des aiguilles d’une montre.
- Pour un groupe entier, `bodies` et `physics_push` font le travail sans boucle Python.

Un script atteint aussi les corps d’un widget **Physique**, par le nom de son monde et ceux de ses corps. Ici, un bouton lance en l’air la balle de l’exemple *Physics* :

```python
def draw(ui):
    balle = ui.physics_body("cubes and ball", "ball")
    if balle and ui.button("Lancer"):
        ui.physics_push("cubes and ball", "ball", impulse=(0, 200, 0))
```

### Personnages

Un personnage est une capsule qui marche, monte les marches, glisse sur les pentes trop raides, saute et pousse ce qui le gêne.

```python
meshes = {}

def step(io):
    if io.physics_world("yard"):
        io.physics_spawn("yard", "ground", ("box", 20, 1, 20), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("yard", "stairs", ("box", 1, 0.3, 3), [(2 + i, 0.15 + 0.3 * i, 0) for i in range(6)], motion="static")
        io.physics_character("yard", "hero", at=(-2, 1, 0))

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 20, 1, 20)
        meshes["stairs"] = ui.mesh_shape("box", 1, 0.3, 3)
        meshes["hero"] = ui.mesh_shape("capsule", 0.3, 1.8)
    ui.capture_keys(keys=["left", "right", "space"])
    way = ui.key_down("right") - ui.key_down("left")
    if ui.physics_body("yard", "hero"):
        ui.physics_walk("yard", "hero", (4 * way, 0, 0), jump=1.2 if ui.key("space") else 0)
    colors = {"ground": "#4E7A45", "stairs": "#8D99AE", "hero": "#6FC3F7"}
    ui.scene3d([{"mesh": meshes[k], "bodies": f"yard/{k}", "color": c} for k, c in colors.items()], eye=(1, 5, -13), target=(1, 1, 0))
```

![Un personnage en haut d’un escalier](images/physics-character.png)

| Fonction | Effet |
|---|---|
| `physics_character(world, name, at, radius=0.3, height=1.8, mass=70, strength=100, step=0.4, slope=50)` | place un personnage, `at` étant son centre |
| `physics_walk(world, name, velocity=(0, 0, 0), jump=0)` | le fait marcher à cette vitesse, jusqu’au prochain appel ; `jump` : hauteur d’un saut, en mètres. `True` s’il a les pieds au sol |

| Réglage | Sens |
|---|---|
| `mass` | son poids sur ce qui le porte |
| `strength` | la force avec laquelle il pousse, en newtons |
| `step` | la plus haute marche qu’il monte, en mètres |
| `slope` | la pente la plus raide où il tient debout, en degrés |

- Il est aussi un groupe d’un seul corps : `"monde/nom"` le dessine, `physics_body` donne sa place, `physics_contacts` dit quels capteurs il traverse, `physics_remove` le retire.
- `physics_set` le déplace d’un coup avec `at`, et le projette avec `velocity`.
- Un corps `"kinematic"` l’emporte avec lui : ascenseur, tapis, plateforme.

Exemple : la diapo « Walk and jump » de `samples/physics`, avec des pièces à ramasser, des caisses et un ascenseur.

### Véhicules

Un véhicule est un corps `"dynamic"` auquel on accroche des roues, avec suspension, moteur, boîte automatique, direction et freins. Il avance vers le z de son corps.

```python
meshes = {}
WHEELS = [(-0.9, -0.35, 1.3), (0.9, -0.35, 1.3), (-0.9, -0.35, -1.3), (0.9, -0.35, -1.3)]

def step(io):
    if io.physics_world("track"):
        io.physics_spawn("track", "ground", ("box", 200, 1, 200), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("track", "car", ("box", 1.6, 0.7, 4), [(0, 0.8, 0)], mass=1200)
        io.physics_vehicle("track", "wheels", "car", WHEELS)

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 200, 1, 200)
        meshes["car"] = ui.mesh_shape("box", 1.6, 0.7, 4)
        meshes["wheels"] = ui.mesh_shape("cylinder", 0.35, 0.2)
    ui.capture_keys(keys=["left", "right", "up", "down"])
    car = ui.physics_body("track", "car")
    if not car:
        return
    gas = ui.key_down("up") - ui.key_down("down")
    turn = ui.key_down("right") - ui.key_down("left")
    state = ui.physics_drive("track", "wheels", gas, turn)
    ui.text(f"{state['speed'] * 3.6:.0f} km/h")
    colors = {"ground": "#4E7A45", "car": "#C83E4D", "wheels": "#20242C"}
    x, y, z = car["at"]
    ui.scene3d([{"mesh": meshes[k], "bodies": f"track/{k}", "color": c} for k, c in colors.items()], eye=(x, y + 5, z - 12), target=(x, y, z))
```

![Une voiture devant une rampe et un mur de caisses](images/physics-vehicle.png)

| Fonction | Effet |
|---|---|
| `physics_vehicle(world, name, body, wheels, radius=0.35, width=0.2, drive="all", steer=35, torque=0, travel=0.3, suspension=1.5, grip=1)` | accroche des roues à un corps ; `wheels` : leurs centres `(x, y, z)` à l’arrêt, vus du corps, trois au moins |
| `physics_drive(world, name, gas=0, turn=0, brake=0, handbrake=0)` | conduit jusqu’au prochain appel, et renvoie `{"speed", "rpm", "gear", "ground"}` |

| Réglage | Sens |
|---|---|
| `radius`, `width` | taille des roues, en mètres |
| `drive` | roues motrices : `"all"`, `"front"` ou `"rear"` |
| `steer` | braquage des roues avant, en degrés |
| `torque` | couple du moteur, en newtons-mètres ; 0 : selon la masse |
| `travel` | course de la suspension, en mètres |
| `suspension` | sa dureté : 1 souple, 3 ferme |
| `grip` | adhérence des pneus : 0,3 sur la glace |

- `gas` et `turn` vont de -1 à 1, `brake` et `handbrake` de 0 à 1. Un `gas` contraire au mouvement freine d’abord, puis repart dans l’autre sens. Le frein à main bloque les roues arrière.
- `speed` est en mètres par seconde, négative en marche arrière ; `gear` vaut -1 en marche arrière ; `ground` compte les roues qui touchent le sol.
- Plus la voiture va vite, moins les roues braquent : elle garde son adhérence.
- `"monde/nom"` dessine les roues avec un `ui.mesh_shape("cylinder", rayon, largeur)`. `physics_remove` les retire et laisse le corps.

Exemple : la diapo « Drive a car » de `samples/physics`, avec une rampe, des caisses et un frein à main.

### Corps mous

Un tissu pend, se plie et se drape sur ce qu’il rencontre. Un ballon s’écrase un peu et rebondit. Tous deux se dessinent avec la clé `"soft"` de `scene3d`, sans maillage à préparer.

```python
meshes = {}

def step(io):
    if io.physics_world("yard"):
        io.physics_spawn("yard", "ground", ("box", 20, 1, 20), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("yard", "crate", ("box", 1, 1, 1), [(2, 0.5, 0)], motion="static")
        io.physics_cloth("yard", "flag", 2.4, 1.5, (-2, 2.5, 0), pins="left", mass=0.3)
        io.physics_cloth("yard", "sheet", 2, 2, (2, 1.6, 0), turn=(0.7071, 0, 0, 0.7071), mass=0.5)   # à plat
        io.physics_balloon("yard", "balloon", 0.5, (0, 1.5, -1), mass=2)
    io.physics_wind("yard", (3, 0, 1))

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 20, 1, 20)
        meshes["crate"] = ui.mesh_shape("box", 1, 1, 1)
    draws = [{"mesh": meshes["ground"], "bodies": "yard/ground", "color": "#4E7A45"},
             {"mesh": meshes["crate"], "bodies": "yard/crate", "color": "#C08552"}]
    for name, color in {"flag": "#C83E4D", "sheet": "#6FA8DC", "balloon": "#F2C14E"}.items():
        draws.append({"soft": f"yard/{name}", "color": color})
    ui.scene3d(draws, eye=(0, 4, -8), target=(0, 1.2, 0))
```

![Un drapeau, un drap tendu et des ballons dans le vent](images/physics-soft.png)

| Fonction | Effet |
|---|---|
| `physics_cloth(world, name, width, height, at, pins=None, turn=(0, 0, 0, 1), mass=1, grid=(25, 25), stretch=0, stiffness=0.1, friction=0.5, thickness=0.02)` | un tissu autour de `at`, pendu selon x et y |
| `physics_balloon(world, name, radius, at, mass=1, hardness=1, bounce=0.3, friction=0.5, detail=3)` | un ballon plein d’air |
| `physics_wind(world, velocity)` | vitesse de l’air, jusqu’au prochain appel |
| `physics_pin(world, name, point, at=None)` | tient un point, là où il est ou en `at` |
| `physics_unpin(world, name, point=None)` | le lâche ; sans numéro, tous |
| `physics_points(world, name)` | les `x, y, z` de tous les points, en `array("f")` |

| Réglage | Sens |
|---|---|
| `pins` | points tenus : `"top"`, `"bottom"`, `"left"`, `"right"`, `"corners"`, ou leurs numéros |
| `grid` | points en largeur et en hauteur, numérotés ligne par ligne depuis le coin en haut à gauche |
| `stretch` | allongement sous son propre poids : 0,1 pour un dixième |
| `stiffness` | raideur des plis : 0 pour de la soie, 1 pour du carton |
| `hardness` | fermeté du ballon : 0,3 mou, 5 dur |
| `detail` | finesse du ballon, de 1 à 5 |

- `turn=(0.7071, 0, 0, 0.7071)` pose le tissu à plat, sa face vers le haut.
- `physics_body`, `physics_set`, `physics_push`, `physics_remove`, les contacts et les recherches s’emploient comme pour un groupe d’un seul corps.
- Une image donnée à `scene3d(images=...)` s’étale sur tout le tissu.
- Un objet lourd qui tombe sur un tissu est mieux retenu avec un tissu plus lourd, ou avec `precision=2` dans `physics_world`.

Exemple : la diapo « Soft bodies » de `samples/physics`, avec un vent réglable et des balles à lâcher sur le drap.

## Calculer sur la carte graphique

Un shader de calcul ne dessine rien : il lit et écrit des listes de nombres, pour des milliers d’éléments à la fois. Il lui faut Vulkan. Les fonctions sont les mêmes dans `ui` et dans `io` ; appelé depuis `step(io)`, le calcul continue quand la diapo n’est pas affichée.

| Fonction | Effet |
|---|---|
| `gpu_buffer(name, count, vectors=2, data=None)` | garde sur la carte graphique une liste de `count` éléments de `vectors` vec4 ; `True` si elle vient d’être créée. Elle est remplie de zéros, ou de `data`, un tampon de flottants 32 bits |
| `gpu_compute(code, buffers, count, params=())` | lance le shader pour `count` éléments, sur 4 tampons au plus, donnés par leur nom |
| `gpu_read(name)` | tableau des valeurs d’un tampon, ou `None` tant qu’elles ne sont pas arrivées |

Appeler `gpu_buffer` à chaque pas ne coûte rien : la liste est créée la première fois, puis garde ses valeurs.

### Le shader

C’est du GLSL qui définit `void compute(uint i)`, appelée une fois par élément.

| Dans le shader | Contenu |
|---|---|
| `i` | numéro de l’élément, de 0 à `count` - 1 |
| `buffer0` à `buffer3` | les `buffers`, dans l’ordre : des tableaux de `vec4`, lus et écrits |
| `param[0].x`, `param[0].y` | le temps, et `count` |
| `param[0].w` à `param[7].w` | les nombres de `params` |

La chaleur se répand dans une barre. Chaque étape lit une liste et écrit l’autre, puis elles échangent leurs rôles :

```python
from array import array

HEAT = """
void compute(uint i)
{
    float left = buffer0[max(i, 1u) - 1u].x, right = buffer0[min(i + 1u, uint(param[0].y) - 1u)].x;
    buffer1[i] = vec4(mix(buffer0[i].x, 0.5 * (left + right), param[0].w));   // la moyenne de ses voisins
}
"""
turn = 0

def draw(ui):
    global turn
    ui.gpu_buffer("bar0", 200, vectors=1, data=None if turn else array("f", [100.0 if 80 <= i < 120 else 0.0 for i in range(200) for k in range(4)]))
    ui.gpu_buffer("bar1", 200, vectors=1)
    ui.gpu_compute(HEAT, [f"bar{turn % 2}", f"bar{(turn + 1) % 2}"], 200, params=(0.9,))   # de l’une à l’autre
    turn += 1
    values = ui.gpu_read("bar1")
    if values:
        if ui.begin_chart("Température", y_range=(0, 100)):
            ui.line("barre", list(values[0::4]))
            ui.end_chart()
```

Le calcul ne retarde pas la diapo : `gpu_read` donne les dernières valeurs revenues, avec une ou deux images de retard.

### Des forces pour la physique

Deux noms relient un calcul à la [physique](#physique) :

- `"monde/groupe"` parmi les `buffers` donne les places d’un groupe : `buffer0[2 * i]` contient x, y, z et l’échelle, `buffer0[2 * i + 1]` le quaternion.
- `physics_push(..., forces="nom")` applique à un groupe les forces d’un tampon : deux vec4 par corps, la force puis le couple.

Un tourbillon soulève 2 000 cubes :

```python
WHIRL = """
void compute(uint i)
{
    vec3 at = buffer0[2 * i].xyz;                                             // place du cube
    vec3 around = vec3(-at.z, 0.0, at.x) / (1.0 + length(at.xz));
    buffer1[2 * i] = vec4(around * param[0].w * sin(param[0].x) + vec3(0.0, 20.0, 0.0) - 1.5 * at, 0.0);
    buffer1[2 * i + 1] = vec4(0.0);                                           // pas de couple
}
"""
cube = None

def step(io):
    if io.physics_world("whirl"):
        io.physics_spawn("whirl", "ground", ("box", 60, 1, 60), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("whirl", "cubes", ("box", 1, 1, 1), [(i % 20 - 10, 1 + i // 400, i // 20 % 20 - 10) for i in range(2000)])
    io.gpu_buffer("whirl.forces", 2000)
    io.gpu_compute(WHIRL, ["whirl/cubes", "whirl.forces"], 2000, params=(12,))
    io.physics_push("whirl", "cubes", forces="whirl.forces")

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    ui.scene3d([{"mesh": cube, "bodies": "whirl/cubes", "color": "#6FC3F7"}], eye=(0, 25, -45), target=(0, 6, 0))
```

![2 000 billes s’attirent](images/gpu-swarm.png)

Dans la diapo « Swarm » de l’exemple `physics`, chacune des 2 000 billes est attirée par toutes les autres : quatre millions de forces, 60 fois par seconde.

### Dessiner les éléments calculés

La clé `buffer` d’un élément de `ui.scene3d` dessine une copie du maillage par élément d’un tampon. Les places restent sur la carte graphique, du calcul au dessin : 100 000 cubes ne demandent presque rien au processeur.

Chaque élément tient dans deux vec4 : x, y, z et l’échelle, puis un quaternion unitaire. À l’échelle 0, la copie ne se voit pas.

```python
WAVES = """
void compute(uint i)
{
    int side = int(param[0].w);
    vec2 at = 0.3 * (vec2(int(i) % side, int(i) / side) - 0.5 * side);
    float r = length(at), phase = 0.8 * r - 2.0 * param[0].x;
    float half_turn = 0.4 * cos(phase);
    buffer0[2 * i] = vec4(at.x, 3.0 * sin(phase) / (1.0 + 0.08 * r), at.y, 1.0);   // x, y, z, échelle
    buffer0[2 * i + 1] = vec4(sin(half_turn), 0.0, 0.0, cos(half_turn));            // quaternion
}
"""
SIDE = 320
cube = None


def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 0.22, 0.22, 0.22)
    ui.gpu_buffer("waves", SIDE * SIDE)
    ui.gpu_compute(WAVES, ["waves"], SIDE * SIDE, params=(SIDE,))
    ui.scene3d([{"mesh": cube, "buffer": "waves", "color": "#6FC3F7"}], eye=(0, 22, -40), background="#0B1020")
```

![Une onde de 102 400 cubes](images/gpu-waves.png)

Exemple : la dernière diapo de `samples/gpu-tutorial`.

## Afficher et garder une passe

`ui.image` et `ui.sprite` montrent la dernière image d’une passe quand le fichier est `"@nom"` : une petite carte, la vue d’une seconde caméra, un avant et un après.

`ui.save_picture(nom, scène)` garde cette image à part de la présentation, avec les [sauvegardes](#sauver-une-partie-en-plusieurs-versions) : affichez-la de nouveau par `"saved:nom"`, y compris à la prochaine ouverture. La fonction renvoie `False` tant que la passe n’a pas été dessinée. Une autre image sous le même nom remplace la première ; `ui.delete_save(nom)` la supprime. Sous le nom d’une partie enregistrée, elle en fait la vignette.

```python
def draw(ui):
    ui.scene3d(draws, eye=(5, 5, -9), name="vue")
    if ui.button("Prendre une photo"):
        ui.save_picture("photo", "vue")
        ui.data["prise"] = True
    if ui.data.get("prise"):
        ui.image("saved:photo", width=0.4)
```

## Le temps de la carte graphique

`ui.gpu_time("vue")` renvoie les millisecondes que la carte graphique a passées sur la dernière image d’une scène ou d’un shader nommé ; sans nom, sur celles de toutes les scènes et de tous les shaders affichés. La valeur arrive une ou deux images plus tard et dit ce qui ralentit une diapo : à 60 images par seconde, tout doit tenir en 16,7 ms. Vulkan seulement : ailleurs, elle vaut 0.

## Lire une passe

`ui.read(nom, places)` renvoie les valeurs de la dernière image d’une passe aux places `(u, v)` (0 à 1 depuis le haut à gauche, 10 000 au plus) : une liste de `(r, g, b, a)`, ou `None` tant que la passe n’est pas affichée. Une passe de `ui.shader` rend ses nombres flottants, un solide des couleurs de 0 à 1. La lecture attend la carte graphique : quelques places par image ne coûtent presque rien de plus qu’une seule.

```python
def draw(ui):
    value = ui.read("water", [(0.5, 0.5)])
    if value:
        ui.data["height"] = value[0][0]
```
