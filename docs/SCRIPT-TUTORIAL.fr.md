# Tutoriel : donner vie à une diapo

*English version: [SCRIPT-TUTORIAL.en.md](SCRIPT-TUTORIAL.en.md).*

Dans ce tutoriel, vous allez créer un bouton, une courbe qui bouge, un quiz qui remplit une autre diapo, un triangle que l'on déforme à la souris et un tout petit jeu. Chaque étape tient en quelques lignes de Python et n'apporte qu'une idée nouvelle.

Il vous faut Python 3.12 ou plus récent, à télécharger sur [python.org](https://www.python.org). Pour aller plus loin, la [référence de l'API](PYTHON-API.fr.md) décrit chaque fonction.

![Le triangle de l'étape 6, avec quelques tracés de plus](images/canvas.gif)

## 1. Ajouter un script à une diapo

1. Appuyez sur **Ctrl+E** pour passer en mode création et sélectionnez une diapo.
2. Cliquez sur **+ Script**. Un petit exemple apparaît sur la diapo, avec un curseur et une onde qui bouge.
3. Double-cliquez dessus pour ouvrir l'éditeur de scripts. Changez un nombre : la diapo suit aussitôt.

Remplacez maintenant tout le code par celui-ci :

```python
def draw(ui):
    ui.text("Bonjour de Python !", color="#FFC84A")
```

C'est un script complet. Evisto appelle `draw` environ 60 fois par seconde, et chaque fonction de `ui` dessine quelque chose, de haut en bas.

## 2. Créer un bouton

```python
clics = 0

def draw(ui):
    global clics
    if ui.button("Cliquez"):
        clics += 1
    ui.same_line()
    ui.text(f"{clics} clics")
```

`clics` se trouve en dehors de `draw` : il garde donc sa valeur d'une image à l'autre. Le mot `global` permet à `draw` de le modifier.

Appuyez sur **Ctrl+E** pour quitter le mode création, puis cliquez sur le bouton.

## 3. Laisser le public choisir

Donnez à un contrôle sa valeur actuelle, et gardez celle qu'il renvoie :

```python
vitesse = 1.0

def draw(ui):
    global vitesse
    vitesse = ui.slider("Vitesse", vitesse, 0.0, 5.0)
    ui.text(f"Vitesse : {vitesse:.1f} km/h")
```

Cases à cocher, listes, boutons radio et champs de texte fonctionnent tous ainsi.

## 4. Tracer une courbe qui bouge

```python
import math

frequence = 1.0

def draw(ui):
    global frequence
    frequence = ui.slider("Fréquence", frequence, 0.2, 5.0)
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Onde", y_range=(-1.2, 1.2)):
        ui.line("sinus", [math.sin(frequence * x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

`ui.time()` compte les secondes : en l'ajoutant à la formule, l'onde se met en mouvement. Remplacez `ui.line` par `ui.bars`, `ui.scatter` ou `ui.shade` pour découvrir les autres graphiques.

## 5. Remplir une autre diapo

Voici un quiz d'une seule question :

```python
ui.register("quiz", "out")
reponse = -1

def draw(ui):
    global reponse
    reponse = ui.radio("Quelle est la plus grande planète ?", reponse, ["Mars", "Jupiter", "Vénus"])
    if reponse >= 0 and ui.button("Vérifier"):
        ui.shared["quiz"] = {"score": 1 if reponse == 1 else 0}
        ui.goto("Résultats")
```

`ui.shared` transmet des valeurs au reste de la présentation. Créez une deuxième diapo intitulée *Résultats* et écrivez ceci dans un texte :

```
Votre score : {{quiz.score|répondez d'abord au quiz}}
```

Ajoutez ensuite une forme qui dit *Bravo !* et saisissez `quiz.score >= 1` dans sa propriété **Visible si**. Répondez au quiz : le score se remplit, et la forme n'apparaît que pour la bonne réponse.

Pour garder les réponses quand la présentation est enregistrée, utilisez `ui.data` à la place de `ui.shared`.

![Le quiz de l'exemple forms](images/quiz.gif)

## 6. Déformer un triangle

Une zone de dessin a ses propres coordonnées :

```python
import math

ui.register("perimetre", "out")
A, B, C = (-4, -3), (5, -3), (-1, 4)

def draw(ui):
    global A, B, C
    ui.begin_canvas((-8, 8), (-6, 6), grid=True)
    ui.polygon([A, B, C], fill="#5AA0FF40", color="#5AA0FF")
    A = ui.point("A", A)
    B = ui.point("B", B)
    C = ui.point("C", C)
    ui.end_canvas()
    perimetre = math.dist(A, B) + math.dist(B, C) + math.dist(C, A)
    ui.shared["perimetre"] = perimetre
```

`ui.point` renvoie la nouvelle position d'un point quand quelqu'un le déplace. Tout le reste suit, car le dessin est refait à chaque image. Écrivez `{{perimetre:.1f}}` dans un texte pour afficher le résultat.

## 7. Créer un tout petit jeu

Rattrapez la balle qui tombe avec les flèches :

```python
import random

panier, balle, score = 0.0, [0.0, 10.0], 0

def draw(ui):
    global panier, score
    if ui.key_down("left"):
        panier -= 12 * ui.dt()
    if ui.key_down("right"):
        panier += 12 * ui.dt()
    balle[1] -= 6 * ui.dt()
    if balle[1] < 0:
        if abs(balle[0] - panier) < 1.5:
            score += 1
            ui.beep(880)
        else:
            score = 0
            ui.beep(200, wave="square")
        balle[:] = [random.uniform(-8, 8), 10.0]
    ui.text(f"Score : {score}")
    ui.begin_canvas((-10, 10), (-1, 10), background="#12151C")
    ui.circle(balle, 0.4, fill="#FFC84A")
    ui.segment((panier - 1.5, 0), (panier + 1.5, 0), width=10)
    ui.end_canvas()
```

`ui.dt()` est le temps écoulé depuis l'image précédente : le jeu garde ainsi le même rythme sur tous les ordinateurs. **Page suivante** vous emmène à la diapo d'après quand vous avez assez joué.

![Des blocs qui tombent et un casse-brique, dans l'exemple interactive](images/games.gif)

## 8. Trouver une erreur

En cas d'erreur, l'éditeur souligne la ligne en rouge et affiche le message en bas. Corrigez le code et le script repart.

![L'éditeur de scripts](images/script-editor.png)

La partie gauche de l'éditeur vous aide à comprendre ce qui se passe :

- **Pause** fige l'animation.
- **Enregistrer une image** permet de parcourir le code ligne par ligne et de voir la valeur de chaque variable.
- `print(...)` écrit dans le journal, que **Ctrl+L** ouvre.

## 9. Partager votre présentation

Quand quelqu'un ouvre votre présentation, Evisto lui montre ses scripts et lui demande son accord. Ceux qui n'utilisent que des modules courants, comme `math`, `random` ou `datetime`, sont signalés sans risque : la décision est vite prise.

## Pour continuer

Ouvrez ces présentations depuis **Aide > Exemples** et empruntez-leur ce qui vous plaît :

| Exemple | Les idées à y prendre |
|---|---|
| `python-examples` | des scripts courts : compte à rebours, convertisseur, sondage, tri, graphiques |
| `forms` | tableaux, dates, réponses enregistrées, résultats sur une autre diapo |
| `interactive` | géométrie, physique, fractales, jeux |
