# Rondo

*English version: [README.md](README.md).*

**Rondo est un logiciel de présentation où tout l'exposé tient dans une seule image : les diapos sont des disques posés sur une roue, et l'on zoome de la vue d'ensemble jusqu'à une phrase.**

Oubliez le défilement de diapos. Ici, la caméra se déplace : les flèches mènent d'une diapo à son premier élément, puis au suivant, puis au disque d'après. Un coup de dézoom, et le public voit où il en est dans l'histoire.

![La roue d'un exposé](docs/images/overview.png)

## Ce que fait Rondo

- **Une roue plutôt qu'une pile de diapos**, ou un chemin en S, une frise, une grille, ou des diapos placées à la main ; des disques, des carrés, ou des éléments seuls posés sur une table.
- **Des mouvements de caméra** d'une étape à l'autre : vol, fondu enchaîné ou page qui glisse ; l'élément actif ressort par un voile, une ombre, un cadre ou un halo.
- **Un texte net à tous les zooms** (Markdown, images flottantes), du **code** en couleurs, des **images** recadrées et mises en perspective, des **formes** et le **dessin** à main levée.
- **Python en direct** : des widgets script dessinent contrôles et courbes dans la diapo, sous contrôle (examen des risques, confiance par empreinte, test pas à pas).
- **Écran présentateur**, **export PDF**, **historique** des modifications et des versions, **copier-coller** entre fenêtres, correction orthographique et grammaticale, liens qui ouvrent une page, un fichier ou une démo.
- **Trois thèmes** (sombre, intermédiaire, clair) et une interface en plusieurs langues.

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

## Documentation

| | |
|---|---|
| [Mode d'emploi](docs/MANUAL.fr.md) | chaque fonction, les préférences et les raccourcis |
| [Tutoriel des scripts](docs/SCRIPT-TUTORIAL.fr.md) | vos premiers scripts Python en direct, pas à pas |
| [API Python](docs/PYTHON-API.fr.md) | référence des fonctions des scripts |
| [Langues](docs/LANGUAGES.md) | les langues de l'interface, et comment en ajouter une |

Présentations d'exemple : [`samples/welcome`](samples/welcome) (une visite de Rondo) et [`samples/python-examples`](samples/python-examples) (dix scripts en direct).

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
| `lang` | Langues de l'interface |
| `docs` | Mode d'emploi, tutoriel des scripts, API Python, langues |
| `samples` | Présentations d'exemple |
| `installer` | Script Inno Setup |
| `third` | Sous-modules, Hunspell, en-têtes de Python |
| `tools` | Script de version, générateur de l'icône |

## Licence

Rondo est un logiciel libre sous licence **GNU Affero General Public License 3.0 ou ultérieure** (voir [LICENSE](LICENSE)). Les composants tiers gardent leur propre licence : Dear ImGui, GLFW, md4c, stb (MIT, zlib, domaine public), imgui-md, imgui-prose et grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), les en-têtes de CPython (licence PSF), le lexique de Grammalecte (MPL 2.0), les polices DejaVu et Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
