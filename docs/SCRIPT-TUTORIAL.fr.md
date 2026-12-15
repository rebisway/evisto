# Tutoriel : vos premiers scripts en direct

*English version: [SCRIPT-TUTORIAL.en.md](SCRIPT-TUTORIAL.en.md).*

En une demi-heure, ce tutoriel mène d'une diapo vide à une courbe animée que le public peut manipuler. Chaque étape ajoute une idée. La liste complète des fonctions est dans la [référence de l'API](PYTHON-API.fr.md) ; onze scripts achevés sont dans la présentation `samples/python-examples` (**Fichier > Ouvrir**).

Il faut Python 3.12 ou plus (python.org). La fenêtre du premier démarrage d'Evisto indique s'il a été trouvé.

## 1. Ajouter un widget script

1. Ouvrez ou créez une présentation, et passez en mode création avec **Ctrl+E**.
2. Choisissez une diapo dans la liste de gauche.
3. Cliquez sur **+ Script**. Un widget apparaît avec un script d'exemple : un curseur, une case à cocher et une sinusoïde qui bouge.
4. La fenêtre du widget s'ouvre (plus tard, un clic sur le widget dans la liste **Widgets** du panneau la rouvre). Le champ **Code** contient le script ; **Taille** règle la taille de son texte.

Changez un nombre dans le code : le widget exécute aussitôt le nouveau code.

## 2. Bonjour

Remplacez tout le code par :

```python
def draw(ui):
    ui.text("Bonjour depuis Python !")
```

`draw(ui)` est la seule chose qu'Evisto demande. Elle est appelée à chaque image (environ 60 fois par seconde) tant que le widget est à l'écran. Chaque appel à une fonction de `ui` dessine quelque chose tout de suite, sous le précédent.

Ajoutez une couleur et une deuxième ligne :

```python
def draw(ui):
    ui.text("Bonjour depuis Python !", color="#FFC84A")
    ui.text("Cette ligne est redessinée à chaque image.")
```

## 3. Garder un état : un bouton

Les variables écrites en haut du code gardent leur valeur d'une image à l'autre. Pour en changer une dans `draw`, déclarez-la `global`.

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Cliquez"):
        clicks += 1
    ui.same_line()
    ui.text(f"{clicks} clic(s)")
```

`ui.button` renvoie `True` à l'image du clic. `ui.same_line()` place l'élément suivant sur la même ligne.

Quittez le mode création (**Ctrl+E**) pour cliquer : en mode création, un clic sélectionne et déplace le widget.

## 4. Une valeur réglée par le public : le curseur

Les contrôles renvoient la valeur que l'utilisateur y a laissée. Rangez-la dans votre variable :

```python
speed = 1.0

def draw(ui):
    global speed
    speed = ui.slider("vitesse", speed, 0.0, 5.0)
    ui.text(f"la vitesse vaut {speed:.2f}")
```

Le type de la valeur choisit le curseur : `1.0` donne des décimales, `1` des entiers. Le même schéma vaut pour `ui.checkbox`, `ui.combo` et `ui.input`.

## 5. Une courbe

`ui.plot(ys, xs)` trace une courbe sur la largeur du widget :

```python
import math

freq = 1.0

def draw(ui):
    global freq
    freq = ui.slider("fréquence", freq, 0.2, 5.0)
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(freq * x) for x in xs], xs)
```

Les intervalles suivent les données. `height=0.3` aplatit la courbe, `color="#5AC85A"` change sa couleur.

Pour des axes gradués, plusieurs séries et une légende, ouvrez un graphique puis fermez-le :

```python
def draw(ui):
    if ui.begin_chart("Visiteurs", x_label="jour"):
        ui.bars("cette semaine", [12, 19, 15, 24, 31])
        ui.line("semaine passée", [10, 14, 16, 18, 22], markers=True)
        ui.end_chart()
```

`ui.scatter`, `ui.shade` et `ui.pie` complètent l'ensemble. Pour montrer une vidéo ou jouer un son, aucun script : utilisez **+ Vidéo/son** en mode création.

## 6. Animer avec le temps

`ui.time()` donne des secondes. Mettez-le dans la formule et la courbe bouge :

```python
import math

freq = 1.0
moving = True

def draw(ui):
    global freq, moving
    freq = ui.slider("fréquence", freq, 0.2, 5.0)
    moving = ui.checkbox("animer", moving)
    t = ui.time() if moving else 0.0
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(freq * x + t) for x in xs], xs, color="#FFC84A")
```

Gardez `draw` légère : elle s'exécute 60 fois par seconde. Calculez une seule fois, en haut du code, ce qui ne change pas.

## 7. Quand ça ne marche pas

Faites une erreur exprès : écrivez `ui.plot(ys)` sans définir `ys`. Le widget devient un message rouge avec la trace Python : la ligne et le nom en cause. Le même message est écrit une fois dans le journal (**Ctrl+L**). Corrigez le code : le script repart aussitôt.

Trois outils aident à comprendre un script, dans la section **Test** de sa fenêtre (mode création) :

- **`print()`** écrit dans le journal, précédé de la diapo et de l'élément. Écrivez dans une branche qui ne s'exécute pas à chaque image (après un clic), sinon le journal se remplit vite.
- **Pause** fige `ui.time()` : l'animation s'arrête sur une image, les contrôles restent utilisables.
- **Enregistrer une image** enregistre la prochaine exécution de `draw` ligne par ligne. Parcourez les étapes avec les flèches : vous voyez la ligne exécutée et la valeur de chaque variable à ce moment-là, locales en blanc, globales en gris.

## 8. Partager sans risque

Un script peut faire tout ce qu'un programme peut faire sur un ordinateur. Quand vous ouvrez une présentation qui contient des scripts, Evisto les garde désactivés et les montre avec ce qu'il juge risqué : modules système, fichiers, code dynamique. Vos propres scripts s'exécutent sans question. Pour donner une présentation à quelqu'un :

- servez-vous des modules de la liste sûre (`math`, `random`, `statistics`, `datetime`, `json`…) : l'examen affiche alors *aucun risque repéré* ;
- dites-lui de cocher *Toujours autoriser ces scripts tant qu'ils ne changent pas*, pour qu'on ne lui pose la question qu'une fois.

## 9. Aller plus loin

Ouvrez `samples/python-examples` et lisez les scripts. Chacun montre un procédé :

| Diapo | Procédé |
|---|---|
| Hello, button | un état dans une globale, `print` vers le journal |
| Quiz | un petit automate : question, vérification, suivante |
| Countdown | un temps mesuré depuis un clic, pause et reprise |
| Plotter | un dictionnaire de fonctions choisies dans une liste |
| Fourier series | un paramètre piloté par le temps ou par l'utilisateur |
| Projectile | de la physique, et une courbe qui grandit pendant son tracé |
| Poll | un bouton par réponse, les résultats en barres |
| Unit converter | saisie de texte, conversion, message d'erreur |
| Random draw | `random` et `statistics`, une moyenne qui se stabilise |
| Bubble sort | un algorithme exécuté pas à pas à vitesse réglable |
| Graphiques | courbes, barres, points et camembert choisis dans une liste |

La [référence de l'API](PYTHON-API.fr.md) donne ensuite chaque fonction, ses arguments et ses limites.
