# Evisto

*English version: [README.md](README.md).*

**Evisto est un logiciel de présentation où tout l'exposé tient dans une seule image : les diapos sont posées sur une roue, une frise, une grille ou une table, et la caméra vole et zoome de la vue d'ensemble jusqu'à une phrase.**

Oubliez le défilement de diapos. Les flèches mènent d'une diapo à chacun de ses éléments, puis à la diapo suivante. Un coup de dézoom, et le public voit où il en est dans l'histoire.

![La caméra vole de l'exposé entier à une diapo, puis à l'un de ses éléments](docs/images/navigation.gif)

## Ce que fait Evisto

**Présenter**
- **Une mise en page par exposé** : roue, frise, chemin en S, grille, ou diapos placées à la main. Les diapos sont des disques, des carrés, ou rien du tout : les éléments sont alors posés comme des papiers sur une table, tournés à volonté.
- **Des mouvements de caméra** : vol, fondu enchaîné ou page qui glisse, pour tout l'exposé, une diapo ou un élément. L'élément actif ressort par un voile, une ombre, un cadre ou un halo.
- **Des étapes au choix** : tout élément peut être retiré des étapes (un titre, une décoration) ; les flèches le sautent. Les numéros des diapos peuvent être masqués.
- **Écran présentateur** sur un second écran : chrono, heure, étape en cours et suivante, notes.
- **Démos en direct** : Alt+clic sur un élément ouvre une page ou un fichier, ou lance une commande.

**Créer**
- **Un texte net à tous les zooms** : Markdown avec titres, listes, tableaux, citations, liens, images flottantes. Des détails peuvent se cacher dans un coin et n'apparaître qu'au zoom.
- Du **code** en couleurs (10 langages), des **images** recadrées et mises en perspective, des **formes** le **dessin** à main levée, et les dessins **SVG** et **DXF** importés avec leurs couleurs.
- **Vidéo et son** dans les diapos (Windows), lus quand leur étape arrive.
- Des **modèles** pour démarrer un exposé, et des **styles de texte** modifiés en un seul endroit.
- **Mode création** : glisser, redimensionner et tourner les éléments sur les diapos ; annulation, historique nommé des modifications, versions gardées sur le disque, copier-coller entre fenêtres.
- **Orthographe et grammaire** vérifiées pendant la frappe.

**Python en direct**
- Des éléments script dessinent boutons, curseurs, listes, champs de saisie, courbes et graphiques (courbes, barres, points, aires, camemberts) dans la diapo, à chaque image : quiz, simulations, sondages, courbes pilotées par le public.
- Sous contrôle : les scripts d'une présentation ouverte restent désactivés jusqu'à leur examen ; confiance par empreinte SHA-256 ; pause et test pas à pas avec les valeurs des variables.

**Partout**
- **Export PDF** (une page par étape ou par diapo), **trois thèmes** (sombre, intermédiaire, clair), interface en **7 langues** (français, anglais, allemand, espagnol, italien, néerlandais, portugais du Brésil).

| Frise, feuille de route, aide-mémoire, table | Python en direct |
| --- | --- |
| ![Mises en page](docs/images/layouts.png) | ![Python en direct](docs/images/python.png) |

| Markdown, images flottantes | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

| Mode création, thème intermédiaire, test d'un script | Écran présentateur |
| --- | --- |
| ![Mode création](docs/images/editor-medium.png) | ![Écran présentateur](docs/images/presenter.png) |

| Graphiques dans un script | Un nouvel exposé depuis un modèle |
| --- | --- |
| ![Graphiques](docs/images/charts.gif) | ![Modèle](docs/images/template.png) |

## Prise en main

1. Lancez `evisto.exe`, ou installez-le avec `Evisto-<version>-setup.exe`. Le premier démarrage demande la langue et indique si Python a été trouvé.
2. **Aide > Exemples > welcome** : une visite d'Evisto, faite avec Evisto (en anglais). Les exemples sont installés dans `samples` à côté de `evisto.exe`.
3. **Origine** affiche tout l'exposé, les **flèches** le parcourent, la **molette** zoome et un **glisser avec le bouton droit** déplace la vue.
4. **F5** présente en plein écran, **Échap** revient. **Ctrl+E** passe en mode création, **Ctrl+P** ouvre l'écran présentateur.
5. **Fichier > Nouveau depuis un modèle** lance votre propre exposé à partir d'un plan : exposé, chronologie, fiches ou sections.

Une présentation est un seul fichier `.evo`, facile à partager, ou un dossier. Les deux contiennent `presentation.json` et un dossier `assets` pour les images, les vidéos et les sons ; le fichier est un zip ordinaire. Tous les chemins sont relatifs : la présentation se déplace et se copie sans rien casser.

## Exemples

| Dossier | Mise en page | Contenu |
| --- | --- | --- |
| [`welcome`](samples/welcome) | roue | une visite de chaque fonction |
| [`timeline`](samples/timeline) | frise, diapos carrées | une brève histoire de l'informatique |
| [`roadmap`](samples/roadmap) | chemin en S | les étapes d'un produit, avec un budget en direct |
| [`cheatsheet`](samples/cheatsheet) | grille | Python en neuf fiches de code |
| [`trip`](samples/trip) | libre, sans forme de diapo | un voyage préparé sur une table : carte, itinéraire, budget, liste |
| [`shapes`](samples/shapes) | grille | les formes, les traits, les formes libres, les dessins SVG et DXF |
| [`python-examples`](samples/python-examples) | roue | onze scripts en direct : quiz, graphiques, minuteur, courbes, physique, sondage... |

Les exemples sont en anglais.

## Documentation

| | |
|---|---|
| [Mode d'emploi](docs/MANUAL.fr.md) | chaque fonction, les préférences et les raccourcis |
| [Tutoriel des scripts](docs/SCRIPT-TUTORIAL.fr.md) | vos premiers scripts Python en direct, pas à pas |
| [API Python](docs/PYTHON-API.fr.md) | référence des fonctions des scripts |
| [Langues](docs/LANGUAGES.md) | les langues de l'interface, et comment en ajouter une |

## Compilation

Evisto est écrit en C++20 avec [Dear ImGui](https://github.com/ocornut/imgui) 1.92, dont l'atlas de polices dynamique garde le texte net à toutes les tailles, ainsi que GLFW et OpenGL 3. Il est développé sous Windows ; le code est portable sous Linux et macOS, qui ne sont pas encore testés.

Clonez le dépôt avec ses sous-modules, puis compilez avec Visual Studio (ouvrir `evisto.sln`) ou avec CMake :

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Trois bibliothèques arrivent en sous-modules dans `third/` :

| Sous-module | Ce qu'Evisto y prend |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Fenêtre, boucle principale, polices, pont de test, couche système ; Dear ImGui 1.92.1 et GLFW sont inclus |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Formulaires de propriétés, le rendu Markdown `imgui-md`, l'éditeur de texte `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | Le correcteur de grammaire, en Python |

Si un sous-module manque, la compilation prend le dossier du même nom à côté de `evisto` (`../imgui-app`...) : pratique pour travailler en même temps sur une bibliothèque et sur Evisto. Hunspell, ImPlot et les en-têtes de Python sont aussi dans `third/`.

**La vidéo et le son** passent par Media Foundation, fourni avec Windows : rien à installer. Sous Linux et macOS, les éléments média affichent une carte à la place, en attendant un lecteur basé sur FFmpeg.

**Python 3.12 ou plus est facultatif.** Il n'est chargé que lorsque le correcteur de grammaire en a besoin ; sans lui, Evisto se rabat sur un jeu de règles plus réduit, écrit en C++. La compilation copie le paquet `grammar-engine` à côté de l'exécutable.

Un script prépare une version pour Windows : compilation Release de la solution, installateur ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) et zip portable, dans `dist/`, avec la version de `src/common/version.h` (`-SkipBuild` garde la compilation existante) :

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

L'installateur seul, après une compilation Release :

```
iscc installer\evisto.iss
```

## Organisation du dépôt

| Dossier | Contenu |
| --- | --- |
| `src/model` | Présentation, diapos, éléments, JSON |
| `src/view` | Caméra, mises en page, rendu, polices, textures, coloration syntaxique |
| `src/ui` | Application : navigation, mode création, écran présentateur, historique, liens, barre d'icônes, journal, préférences |
| `src/analysis` | Orthographe et grammaire |
| `src/script` | Python : widgets script, graphiques, analyse des risques |
| `src/media` | Lecture de la vidéo et du son (Media Foundation sous Windows) |
| `src/export` | Export PDF |
| `src/common` | Langues, journal, JSON, SHA-256, utilitaires |
| `lang` | Langues de l'interface |
| `docs` | Mode d'emploi, tutoriel des scripts, API Python, langues |
| `samples` | Présentations d'exemple |
| `templates` | Plans pour une nouvelle présentation |
| `installer` | Script Inno Setup |
| `third` | Sous-modules, Hunspell, ImPlot, en-têtes de Python |
| `tools` | Script de version, générateur de l'icône |

## Licence

Evisto est un logiciel libre sous licence **GNU Affero General Public License 3.0 ou ultérieure** (voir [LICENSE](LICENSE)). Les composants tiers gardent leur propre licence : Dear ImGui, ImPlot, GLFW, md4c, stb (MIT, zlib, domaine public), imgui-md, imgui-prose et grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), les en-têtes de CPython (licence PSF), le lexique de Grammalecte (MPL 2.0), les polices DejaVu et Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
