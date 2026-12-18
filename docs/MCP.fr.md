# Piloter Evisto depuis un autre programme

Evisto se laisse piloter de l'extérieur : par un assistant IA, mais tout aussi bien par un script, une tâche planifiée, un instrument de mesure ou votre propre application. Aucune IA n'intervient si vous n'en branchez pas une.

Les échanges suivent **MCP**, le Model Context Protocol : de courts messages JSON, transmis par l'entrée et la sortie standard d'un programme. Tout langage capable de lancer un programme et de lire du JSON convient.

| Vous voulez... | Utilisez |
|---|---|
| changer quelques valeurs sur une diapo | [la commande `--set`](#au-plus-court--une-commande) |
| créer des diapos, déplacer la vue, lire des réponses, prendre des images | [votre propre client](#votre-propre-client) |
| demander des diapos avec vos mots | [un assistant IA](#un-assistant-ia) |

## Sommaire

1. [Donner l'autorisation](#donner-lautorisation)
2. [Au plus court : une commande](#au-plus-court--une-commande)
3. [Votre propre client](#votre-propre-client)
4. [Trois exemples](#trois-exemples)
5. [Les outils](#les-outils)
6. [Décrire des diapos](#décrire-des-diapos)
7. [Le protocole en détail](#le-protocole-en-détail)
8. [Un assistant IA](#un-assistant-ia)
9. [Ce qui reste entre vos mains](#ce-qui-reste-entre-vos-mains)

## Donner l'autorisation

Dans les préférences (**Ctrl+,**), cochez **Laisser un assistant piloter Evisto**. Cette case vaut pour tous les programmes, assistants ou non. Evisto écoute alors les programmes de votre session, sur cet ordinateur : aucun port n'est ouvert sur le réseau.

## Au plus court : une commande

Pour afficher des chiffres qui changent, il suffit d'une présentation où des noms sont écrits entre doubles accolades, comme `{{cpu}}`, et de cette commande :

```
evisto --set cpu=93 memoire=61 "note=Sauvegarde terminée"
```

La diapo suit aussitôt, même en plein écran. Une valeur est un nombre, `true`, `false`, ou une liste ou un objet en JSON ; tout le reste est un texte. Ces noms servent aussi dans la condition **Visible si** d'un widget : `cpu >= 90` fait apparaître une alerte.

La commande renvoie `0` quand les valeurs sont arrivées, `1` quand Evisto est fermé ou les refuse, et `2` quand une paire est mal écrite.

## Votre propre client

Voici un client complet en Python, sans rien à installer. Enregistrez-le sous le nom `evisto_client.py` et adaptez le chemin du programme.

```python
"""Un petit client pour Evisto."""
import base64
import json
import subprocess


class Evisto:
    def __init__(self, programme="C:/Evisto/evisto.exe"):
        # --mcp n'ouvre pas de fenêtre : il transmet les messages à celle d'Evisto
        self.process = subprocess.Popen([programme, "--mcp"], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, encoding="utf-8")
        self.numero = 0
        self.demander("initialize", protocolVersion="2025-06-18", capabilities={},
                      clientInfo={"name": "mon-programme", "version": "1.0"})
        self.envoyer(method="notifications/initialized")

    def envoyer(self, **message):
        """Écrit un message, sur une seule ligne."""
        self.process.stdin.write(json.dumps({"jsonrpc": "2.0", **message}) + "\n")
        self.process.stdin.flush()

    def demander(self, methode, **params):
        """Envoie une demande et attend sa réponse."""
        self.numero += 1
        self.envoyer(id=self.numero, method=methode, params=params)
        reponse = json.loads(self.process.stdout.readline())
        if "error" in reponse:
            raise RuntimeError(reponse["error"]["message"])
        return reponse["result"]

    def appeler(self, outil, **arguments):
        """Appelle un outil. Renvoie son texte, ou le PNG d'une capture."""
        resultat = self.demander("tools/call", name=outil, arguments=arguments)
        textes = [c["text"] for c in resultat["content"] if c["type"] == "text"]
        if resultat["isError"]:
            raise RuntimeError("\n".join(textes))
        for contenu in resultat["content"]:
            if contenu["type"] == "image":
                return base64.b64decode(contenu["data"])
        return "\n".join(textes)

    def fermer(self):
        """Termine la connexion. La fenêtre d'Evisto reste ouverte."""
        self.process.stdin.close()
        self.process.wait()
```

Si Evisto est fermé, le premier appel ouvre sa fenêtre.

## Trois exemples

### Un rapport chaque matin

Ce programme compose une présentation à partir de vos chiffres, l'enregistre à la date du jour et garde une image du graphique.

```python
import datetime
from evisto_client import Evisto

commandes = {"Nord": 120, "Sud": 95, "Est": 143, "Ouest": 88}
fichier = f"C:/Rapports/commandes-{datetime.date.today()}"

evisto = Evisto()

# Une présentation et sa diapo de titre, enregistrée d'emblée : on peut alors y ajouter des fichiers
evisto.appeler("new_presentation", title="Commandes du jour", path=fichier + ".evo",
               settings={"layout": "line", "slide_shape": "square"},
               slides=[{
                   "title": "Titre",
                   "notes": "Remercier les équipes.",
                   "widgets": [{
                       "type": "text",
                       "frame": {"x": 80, "y": 420, "w": 1040, "h": 300},
                       "markdown": f"# {sum(commandes.values())} commandes aujourd'hui",
                       "size": 60,
                       "align": "center"
                   }]
               }])

# Les chiffres vont dans un fichier CSV de la présentation, qu'un graphique affiche
tableau = "Région,Commandes\n" + "\n".join(f"{nom},{nombre}" for nom, nombre in commandes.items())
evisto.appeler("add_file", name="commandes.csv", text=tableau)
evisto.appeler("add_slides", slides=[{
    "title": "Par région",
    "widgets": [{
        "type": "data",
        "frame": {"x": 80, "y": 120, "w": 1040, "h": 900},
        "file": "assets/commandes.csv",
        "view": "bars",
        "x_column": 0,
        "series": [{"column": 1, "color": "#5AA0FF"}],
        "size": 34
    }]
}])

# Une image de la deuxième diapo, à envoyer ou à archiver
with open(fichier + ".png", "wb") as image:
    image.write(evisto.appeler("screenshot", slide=2))

evisto.appeler("save_presentation")
evisto.fermer()
```

### Un écran de surveillance

Les valeurs changent toutes les cinq secondes, et la vue se rend sur la diapo de l'alerte quand il y en a une. Ouvrez d'abord la présentation : l'exemple `dashboard` du menu **Aide** est un bon point de départ.

```python
import shutil
import time
from evisto_client import Evisto

evisto = Evisto()
alerte = False
while True:
    disque = shutil.disk_usage("C:/")
    occupe = round(100 * disque.used / disque.total)
    # {{disque}} dans un texte l'affiche, et « disque >= 90 » dans « Visible si » révèle un widget
    evisto.appeler("set_data", values={"disque": occupe, "heure": time.strftime("%H:%M:%S")})

    # La vue ne bouge que lorsque la situation change : le présentateur garde la main
    if (occupe >= 90) != alerte:
        alerte = occupe >= 90
        if alerte:
            evisto.appeler("show", slide=1)
        else:
            evisto.appeler("show", to="overview")
    time.sleep(5)
```

### Lire les réponses d'un formulaire

Ce que les visiteurs saisissent dans un formulaire revient en JSON, dans `saved`. Les valeurs données par `set_data` ou `--set` sont dans `until_closed`.

```python
import json
from evisto_client import Evisto

evisto = Evisto()
valeurs = json.loads(evisto.appeler("get_data"))
for nom, reponse in valeurs["saved"].items():
    print(nom, ":", reponse)
evisto.fermer()
```

## Les outils

Les diapos et les widgets sont numérotés à partir de 1, dans l'ordre de l'exposé. Un argument en *italique* est facultatif.

### Lire

| Outil | Arguments | Ce qu'il fait |
|---|---|---|
| `get_presentation` | | la présentation ouverte : fichier, réglages, ce qui est à l'écran, liste des diapos et de leurs widgets |
| `get_slide` | `slide` | tout le contenu d'une diapo, en JSON |
| `get_data` | | les valeurs connues de la présentation, dont les réponses aux formulaires, et dans `channels` la valeur actuelle de chaque canal : commandes, blocs, liaisons |
| `screenshot` | *`slide`*, *`widget`* | une image PNG : d'une diapo, de la vue d'ensemble avec `slide` à 0, ou de la fenêtre telle quelle sans argument |
| `get_guide` | *`topic`* | la description des diapos (`format`), des scripts Python (`scripts`), des tableaux de bord (`live`) ou des panneaux de commandes, instruments, blocs et liaisons (`panels`), en anglais |

### Présentation et fichiers

| Outil | Arguments | Ce qu'il fait |
|---|---|---|
| `new_presentation` | *`title`*, *`path`*, *`template`*, *`settings`*, *`slides`* | une nouvelle présentation, enregistrée d'emblée avec `path` |
| `open_presentation` | `path` | ouvre un fichier `.evo` ou un dossier |
| `save_presentation` | *`path`* | enregistre, sous un nouveau nom avec `path` |
| `set_presentation` | `settings` | change le titre, la mise en page, les couleurs, la transition... |
| `add_file` | `path`, ou `name` et `text` ; *`replace`* | copie un fichier dans la présentation, ou écrit un `.csv`, `.tsv` ou `.svg` ; renvoie son nom pour un widget. Avec `replace`, les graphiques qui montrent ce fichier suivent |

### Diapos et widgets

| Outil | Arguments | Ce qu'il fait |
|---|---|---|
| `add_slides` | `slides`, *`position`* | ajoute des diapos |
| `update_slide` | `slide`, `changes` | change les éléments donnés, garde les autres |
| `move_slide` | `slide`, `position` | change l'ordre |
| `delete_slide` | `slide` | supprime une diapo |
| `add_widgets` | `slide`, `widgets`, *`position`* | ajoute des widgets |
| `update_widget` | `slide`, `widget`, `changes` | change les éléments donnés ; `null` en retire un |
| `delete_widget` | `slide`, `widget` | supprime un widget |
| `undo` | | annule la dernière modification |

### Pendant l'exposé

| Outil | Arguments | Ce qu'il fait |
|---|---|---|
| `set_data` | `values`, *`saved`* | donne aussitôt des valeurs aux diapos ; `null` en retire une. Elles durent jusqu'à la fermeture de la présentation, ou y restent avec `saved` |
| `show` | *`slide`*, *`widget`*, ou *`to`* | déplace la vue : vers une diapo, un widget, ou `overview` (vue d'ensemble), `next` (étape suivante), `previous` (précédente) |
| `present` | `action` | `start` : plein écran, `stop` : retour à la fenêtre, `play` : rejoue l'exposé enregistré |

## Décrire des diapos

Une diapo est un carré de 1200 × 1200 unités, dont l'origine est en haut à gauche. Chaque widget a un `type` et un cadre, `frame` :

```json
{
  "title": "Résultats",
  "notes": "Ce que le présentateur veut retenir",
  "widgets": [
    {
      "type": "text",
      "frame": {"x": 80, "y": 70, "w": 1040, "h": 130},
      "markdown": "**Ventes en hausse de {{hausse|--}} %**",
      "size": 80,
      "align": "center"
    },
    {
      "type": "shape",
      "frame": {"x": 250, "y": 940, "w": 700, "h": 150},
      "shape": "rectangle",
      "radius": 30,
      "fill": "#FFC84A",
      "text": "Meilleur trimestre",
      "text_size": 54,
      "text_color": "#23262E",
      "visible_if": "hausse >= 10"
    }
  ]
}
```

Les types sont `text`, `shape`, `image`, `drawing`, `media`, `data`, `code`, `form`, `qr`, `camera` et `script`. Evisto les décrit tous, avec leurs éléments et leurs valeurs, toujours à jour de votre version :

```python
from evisto_client import Evisto

evisto = Evisto()
print(evisto.appeler("get_guide", topic="format"))
evisto.fermer()
```

Autre bonne façon d'apprendre : dessinez une diapo à la souris, puis lisez-la avec `get_slide`.

## Le protocole en détail

Pour un autre langage que Python, voici tout ce qui passe dans le tuyau. Lancez `evisto --mcp`, puis écrivez un message JSON par ligne, en UTF-8. Les réponses arrivent sur la sortie standard, une par ligne elles aussi, avec l'`id` de leur demande.

**1. Se présenter.** Evisto répond avec sa version et celle du protocole.

```json
{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "mon-programme", "version": "1.0"}}}
{"jsonrpc": "2.0", "method": "notifications/initialized"}
```

**2. Demander la liste des outils**, si vous voulez leur description complète en schémas JSON.

```json
{"jsonrpc": "2.0", "id": 2, "method": "tools/list"}
```

**3. Les appeler.**

```json
{"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "set_data", "arguments": {"values": {"cpu": 93}}}}
```

La réponse contient une liste de contenus : des textes, ou une image en base64.

```json
{"jsonrpc": "2.0", "id": 3, "result": {"content": [{"type": "text", "text": "..."}], "isError": false}}
```

Quand un outil refuse, `isError` vaut `true` et le texte dit pourquoi. Un message qu'Evisto ne comprend pas reçoit, à la place de `result`, un `error` avec un `code` et un `message`.

**4. Partir** en fermant l'entrée standard. La fenêtre reste ouverte.

Le protocole est public et dispose de bibliothèques toutes prêtes pour de nombreux langages : voir [modelcontextprotocol.io](https://modelcontextprotocol.io).

## Un assistant IA

Un assistant compatible MCP se sert des mêmes outils. Cliquez sur **Copier la configuration** dans les préférences, collez-la dans ses réglages MCP, et demandez vos diapos avec vos mots. Le [manuel](MANUAL.fr.md#15-travailler-avec-un-assistant) montre comment.

## Ce qui reste entre vos mains

- Chaque modification des diapos s'annule avec **Ctrl+Z**.
- Une diapo ou un widget verrouillé ne bouge pas.
- Une présentation non enregistrée n'est jamais remplacée, ni un fichier existant par une autre présentation.
- Un script Python venu de l'extérieur attend que vous l'ayez lu et autorisé.
- Décochez la case dans les préférences, et Evisto cesse d'écouter.
