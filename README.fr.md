# Rondo

*English version: [README.md](README.md).*

**Rondo est un logiciel de présentation où tout l'exposé tient dans une seule image : les diapos sont des disques posés sur une roue, et l'on zoome de la vue d'ensemble jusqu'à une phrase.**

Oubliez le défilement de diapos. Ici, la caméra se déplace : les flèches mènent d'une diapo à son premier élément, puis au suivant, puis au disque d'après. Un coup de dézoom, et le public voit où il en est dans l'histoire.

![La roue d'un exposé](docs/images/overview.png)

## Ce que fait Rondo

- **Une roue plutôt qu'une pile de diapos.** La diapo 1 est en haut, les suivantes tournent dans le sens des aiguilles d'une montre autour du titre de l'exposé, reliées par un cercle. Un clic sur une diapo lointaine la cadre en entier ; un second clic sur un élément zoome dessus ; un clic hors des diapos revient à l'ensemble de l'exposé.
- **D'autres mises en page.** La roue est proposée par défaut, mais les diapos peuvent aussi suivre un chemin en S, une frise ou une grille, ou se poser là où vous les faites glisser. Une diapo est un disque, un carré, ou rien du tout : on ne voit alors que ses éléments, comme des documents posés sur une table. Les éléments peuvent être tournés selon n'importe quel angle ; la caméra tourne avec eux quand elle zoome sur l'un d'eux.
- **L'élément actif ressort.** Le reste de l'exposé s'estompe, l'élément se soulève sur une carte avec une ombre et peut recevoir un cadre ou un halo de n'importe quelle couleur ; chaque effet se règle dans les propriétés de la présentation.
- **Formes et dessins.** Rectangles, ellipses, lignes et flèches, avec remplissage, trait et coins arrondis ; en mode création, le **crayon** dessine à main levée sur une diapo.
- **Python en direct.** Un widget script exécute du code Python qui dessine contrôles et courbes dans la diapo à chaque image : texte, boutons, curseurs, cases à cocher, listes, champs de saisie, barres de progression et courbes. Ses variables globales gardent son état et `print()` écrit dans le journal. Il faut Python 3.12 ou plus ; l'export PDF et l'écran présentateur n'en montrent que le panneau.
- **Scripts sous contrôle.** Les scripts d'une présentation ouverte restent désactivés tant que vous ne les autorisez pas ; autorisés pour de bon, ils sont reconnus par leur empreinte SHA-256 et s'exécutent d'office tant qu'ils ne changent pas (les préférences les listent et les retirent). Leur examen liste les risques lus dans le code sans l'exécuter : modules système, fichiers, code dynamique, mécanismes internes de Python. En mode création, un script peut être mis en pause (animation figée) et une de ses images enregistrée, pour la parcourir ligne par ligne avec les valeurs de ses variables. Le journal s'ancre en bas de la fenêtre ou reste libre.
- **Historique.** Chaque modification est nommée (diapo ajoutée, élément déplacé…) et toute étape se retrouve d'un clic. Des versions de la présentation sont gardées à part, à chaque enregistrement et toutes les deux minutes de modifications ; l'historique montre ce que la restauration d'une version changerait, et la restauration s'annule elle-même.
- **Premier démarrage.** Une fenêtre demande la langue, dit si Python est trouvé et si la dernière présentation s'ouvre au démarrage.
- **Des transitions.** La caméra vole d'une étape à l'autre, ou la nouvelle vue apparaît en fondu, ou l'ancienne s'en va comme une page ; pour tout l'exposé, une diapo ou un seul élément.
- **Un texte net à tous les zooms.** Les textes sont écrits en Markdown : titres, gras, italique, listes, citations, tableaux, liens, code. Les images se placent à gauche ou à droite et le texte les contourne. Les lignes se coupent toujours aux mêmes mots, de loin comme de près. On peut donc cacher de petits détails qui n'apparaissent qu'en zoomant.
- **Du code en couleurs.** C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell et SQL sont colorés.
- **Des images retouchables.** Recadrage, rotation, et perspective en déplaçant les coins.
- **Un écran présentateur.** Sur le second écran s'affichent le chrono, l'heure, l'étape en cours, la suivante et vos notes en gros caractères. Le public, lui, ne voit que la roue.
- **Export PDF.** **Fichier > Exporter en PDF** écrit une page par étape, ou une page par diapo, dessinées comme le public les voit (1920×1080, pages au format large), pour envoyer l'exposé à qui n'a pas Rondo.
- **Une aide à l'écriture.** L'orthographe (Hunspell) et la grammaire ([grammar-engine](https://github.com/rebisway/grammar-engine)) sont vérifiées pendant la frappe, avec des suggestions au clic droit.
- **Des démos en direct.** Un Alt+clic sur un élément ouvre une page web ou un fichier, ou lance une commande, par exemple la démo dont vous parlez. Chaque élément peut aussi afficher une infobulle. Rondo demande confirmation avant d'ouvrir un fichier ou de lancer une commande, car une présentation peut venir de n'importe qui.
- **Clair ou sombre.** L'interface et les diapos changent ensemble, et les couleurs choisies à la main ne bougent pas.

| Markdown et images flottantes | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

| Mode création, thème clair | Écran présentateur |
| --- | --- |
| ![Mode création](docs/images/editor-light.png) | ![Écran présentateur](docs/images/presenter.png) |

## Prise en main

1. Lancez `rondo.exe`, ou installez-le avec `Rondo-<version>-setup.exe`.
2. Avec **Fichier > Ouvrir**, choisissez le dossier [`samples/welcome`](samples/welcome) : une visite de Rondo, faite avec Rondo, avec un exemple de chaque fonction (en anglais).
3. **Origine** affiche la vue d'ensemble et les **flèches** font avancer l'exposé. La **molette** zoome, un **glisser** déplace la vue.
4. **Ctrl+E** passe en mode création : un panneau liste les diapos et leurs éléments, une fenêtre affiche les propriétés de l'élément choisi. Un **glisser** sur un élément le déplace, un glisser sur les bords de l'élément choisi le redimensionne.
5. **Ctrl+P** ouvre l'écran présentateur, sur le second écran s'il y en a un.

Une présentation est un dossier qui contient `presentation.json` et un dossier `assets` pour les images. Tous les chemins sont relatifs : le dossier se déplace, se copie ou se zippe sans rien casser.

## Raccourcis

| Touche | Action |
| --- | --- |
| → / Espace / Page suivante | Étape suivante (la diapo, puis chacun de ses éléments) |
| ← / Page précédente | Étape précédente |
| Origine | Vue d'ensemble de l'exposé |
| Molette, + / - | Zoom |
| Clic | Cadre une diapo, ou un élément si la diapo est déjà grande ; hors des diapos, revient à la vue d'ensemble |
| Alt+clic | Suit le lien d'un élément |
| Ctrl+E | Mode création |
| Glisser en mode création (Ctrl+Maj+glisser sinon) | Déplace ou redimensionne un élément ; la poignée au-dessus le fait tourner (Maj : pas de 15°) |
| Ctrl+P | Écran présentateur |
| Ctrl+L | Journal |
| Ctrl+Z / Ctrl+Y | Annuler / rétablir |
| Ctrl+H | Historique : modifications et versions |
| Ctrl+C / Ctrl+X / Ctrl+V | Copier, couper, coller l'élément ou la diapo choisie (aussi entre deux fenêtres de Rondo) |

## Compilation

Rondo est écrit en C++20 avec [Dear ImGui](https://github.com/ocornut/imgui) 1.92, dont l'atlas de polices dynamique garde le texte net à toutes les tailles, ainsi que GLFW et OpenGL 3. Il est développé sous Windows ; le code est portable sous Linux et macOS, qui ne sont pas encore testés.

Clonez le dépôt avec ses sous-modules, puis compilez avec Visual Studio (ouvrir `rondo.sln`) ou avec CMake :

```
git clone --recursive https://github.com/rebisway/rondo.git
cd rondo
cmake -S . -B build
cmake --build build --config Release
```

Trois bibliothèques arrivent en sous-modules dans `third/` :

| Sous-module | Ce que Rondo y prend |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Fenêtre, boucle principale, polices, pont de test, couche système ; Dear ImGui 1.92.1 et GLFW sont inclus |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Formulaires de propriétés, le rendu Markdown `imgui-md`, l'éditeur de texte `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | Le correcteur de grammaire, en Python |

Si un sous-module manque, la compilation prend le dossier du même nom à côté de `rondo` (`../imgui-app`...) : pratique pour travailler en même temps sur une bibliothèque et sur Rondo. Hunspell et les en-têtes de Python sont aussi dans `third/`.

**Python 3.12 ou plus est facultatif.** Il n'est chargé que lorsque le correcteur de grammaire en a besoin ; sans lui, Rondo se rabat sur un jeu de règles plus réduit, écrit en C++. La compilation copie le paquet `grammar-engine` à côté de l'exécutable.

Un script prépare une version pour Windows : compilation Release de la solution, installateur ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) et zip portable, dans `dist/`, avec la version de `src/common/version.h` (`-SkipBuild` garde la compilation existante) :

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

L'installateur seul, après une compilation Release :

```
iscc installer\rondo.iss
```

## Organisation du dépôt

| Dossier | Contenu |
| --- | --- |
| `src/model` | Présentation, diapos, éléments, JSON |
| `src/view` | Caméra, mises en page, rendu, polices, textures, coloration syntaxique |
| `src/ui` | Application : navigation, mode création, écran présentateur, liens, barre d'icônes, journal, préférences |
| `src/analysis` | Orthographe et grammaire |
| `lang` | Langues de l'interface (anglais, français) |
| `samples` | Présentation d'exemple |
| `installer` | Script Inno Setup |
| `third` | Sous-modules, Hunspell, en-têtes de Python |
| `tools` | Script de version, générateur de l'icône |

## Licence

Rondo est un logiciel libre sous licence **GNU Affero General Public License 3.0 ou ultérieure** (voir [LICENSE](LICENSE)). Les composants tiers gardent leur propre licence : Dear ImGui, GLFW, md4c, stb (MIT, zlib, domaine public), imgui-md, imgui-prose et grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), les en-têtes de CPython (licence PSF), le lexique de Grammalecte (MPL 2.0), les polices DejaVu et Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
