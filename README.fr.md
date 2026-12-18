# Evisto

*English version: [README.md](README.md).*

**Tout votre exposé dans une seule image.** Evisto dispose vos diapos sur une roue, une frise, une grille ou là où vous voulez, et la caméra vole de la vue d'ensemble jusqu'à une simple phrase.

![De l'exposé entier à une diapo, puis à l'un de ses éléments](docs/images/navigation.gif)

Les flèches vous mènent d'une idée à l'autre. Prenez du recul à tout moment, et votre public voit où il en est dans l'histoire.

## Présenter

- **Donnez une forme à votre exposé** : une roue, une frise, un chemin sinueux, une grille, des étoiles reliées comme un réseau, une spirale, un arbre, ou des papiers éparpillés sur une table.
- **Déplacez-vous en douceur** : vols de caméra, fondus enchaînés ou pages qui glissent, avec un texte net quel que soit le zoom.
- **Gardez vos notes pour vous** : l'écran présentateur affiche le temps, la prochaine étape et vos notes.
- **Dessinez sur les diapos** pendant l'exposé : stylo, surligneur et gomme.
- **Soignez l'entrée** : la roue tourne et ralentit, la frise arrive en glissant, les papiers se distribuent sur la table.
- **Laissez-le tourner tout seul** : enregistrez votre exposé une fois, avec votre voix, et Evisto le refait, en boucle si vous voulez.
- **Passez à la démo** : Alt+clic ouvre une page web ou un fichier, ou lance une commande.

| Frise, feuille de route, aide-mémoire, placement libre | Écran présentateur |
| --- | --- |
| ![Mises en page](docs/images/layouts.png) | ![Écran présentateur](docs/images/presenter.png) |

## Créer

- **Écrivez directement sur la diapo**, en Markdown, avec des listes, des tableaux, des images que le texte contourne, et une correction de l'orthographe pendant la frappe (et de la grammaire, dans l'édition grammaire).
- **Dessinez** : formes prêtes à l'emploi, tracés à main levée, connecteurs qui suivent vos cadres, formes à combiner, dessins SVG et DXF à importer.
- **Transformez des chiffres en graphique** : déposez un fichier CSV sur une diapo, collez des cellules d'un tableur ou saisissez-les, choisissez un des tableaux ou graphiques proposés, puis les axes, les unités et les titres.
- **Montrez** du code en couleurs, des images en perspective, des vidéos et des sons.
- **Organisez** le tout avec les guides, les groupes et l'alignement. Gardez une diapo en réserve, ou verrouillez celle qui est terminée.
- **Revenez en arrière** quand vous voulez : chaque modification porte un nom, et les versions précédentes sont conservées.

![Une forme que l'on déplace sur une diapo, avec les guides d'alignement](docs/images/editing.gif)

![Un fichier CSV transformé en graphique](docs/images/data-import.gif)

| Mode création | Formes et connecteurs |
| --- | --- |
| ![Mode création](docs/images/editor-medium.png) | ![Formes](docs/images/shapes.png) |

| Markdown | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

Douze modèles vous donnent une longueur d'avance : pitch, projet, rapport, réunion, leçon, quiz, carte d'idées et d'autres. Ajoutez des diapos depuis une bibliothèque de modèles, et enregistrez les vôtres.

![Pitch, projet, rapport, réunion, leçon et carte d'idées](docs/images/templates.png)

## Interagir

Quelques lignes de **Python** dans une diapo, et elle prend vie : le public bouge un curseur, répond à un quiz, déforme un triangle ou joue à un jeu.

| Déplacez les sommets | Observez la physique à l'œuvre |
| --- | --- |
| ![Un triangle et ses droites remarquables](docs/images/canvas.gif) | ![Un pendule double et une orbite](docs/images/physics.gif) |

| Répondez à un quiz, voyez le résultat sur une autre diapo | Jouez au clavier, et avec du son |
| --- | --- |
| ![Quiz et bilan](docs/images/quiz.gif) | ![Blocs qui tombent et casse-brique](docs/images/games.gif) |

| Formulaires : devis, quiz, questionnaire | Des graphiques qui suivent vos données |
| --- | --- |
| ![Formulaires](docs/images/forms.png) | ![Graphiques](docs/images/charts.gif) |

Les réponses sont enregistrées avec la présentation, et les résultats peuvent remplir les textes d'autres diapos. Evisto vous montre les scripts que vous recevez et les lance une fois que vous êtes d'accord.

## Travailler avec un assistant

Demandez des diapos à votre assistant IA et regardez-les apparaître : Evisto parle **MCP**, le Model Context Protocol. L'assistant crée, corrige et montre vos diapos, et tient un tableau de bord à jour pendant que vous le présentez. C'est vous qui l'y autorisez dans les préférences, et vous pouvez annuler tout ce qu'il fait. Vos propres programmes peuvent en faire autant, sans IA : [voir comment](docs/MCP.fr.md).

![Un tableau de bord passe au rouge, puis revient à la normale](docs/images/dashboard.gif)

## Partager

Envoyez un seul fichier `.evo` qui contient tout, ou exportez un PDF au texte sélectionnable, des images PNG, ou une vidéo de votre exposé enregistré, avec votre voix. L'interface existe en trois thèmes et sept langues : français, anglais, allemand, espagnol, italien, néerlandais et portugais du Brésil.

## Prise en main

1. Installez Evisto avec `Evisto-<version>-setup.exe`, ou décompressez la version portable et lancez `evisto.exe`.
2. Ouvrez **Aide > Exemples > welcome** pour une visite guidée (en anglais).
3. Parcourez l'exposé avec les **flèches**, affichez-le en entier avec **Origine** et zoomez avec la **molette**.
4. Appuyez sur **F5** pour présenter en plein écran, sur **Échap** pour revenir.
5. Choisissez **Fichier > Nouvelle présentation...**, prenez un modèle, une mise en page et des couleurs, et appuyez sur **Ctrl+E** pour créer votre propre exposé.

## Exemples

Ils sont tous dans le menu **Aide > Exemples**, en anglais sauf mention contraire.

| Exemple | Ce qu'il montre |
| --- | --- |
| [`welcome`](samples/welcome) | une visite guidée d'Evisto |
| [`timeline`](samples/timeline) | une brève histoire de l'informatique, sur une frise |
| [`network`](samples/network) | quatre étoiles reliées par leurs centres |
| [`planets`](samples/planets) | le système solaire en spirale |
| [`orchestra`](samples/orchestra) | les instruments de l'orchestre en arbre |
| [`roadmap`](samples/roadmap) | les étapes d'un produit, avec un budget en direct |
| [`project`](samples/project) | une réunion de lancement : diagramme de Gantt, tableau kanban, horloge, risques montrés pas à pas, compte à rebours |
| [`cheatsheet`](samples/cheatsheet) | Python en neuf fiches |
| [`trip`](samples/trip) | un voyage préparé sur une table : carte, itinéraire, budget, liste |
| [`shapes`](samples/shapes) | formes, connecteurs, dessin à main levée, SVG et DXF |
| [`data`](samples/data) | des tableaux et des graphiques, tirés de fichiers CSV ou saisis dans la présentation |
| [`dashboard`](samples/dashboard) | une salle de contrôle dont les chiffres et les couleurs changent en direct |
| [`survey`](samples/survey) | un formulaire construit à la souris, sans Python, et la diapo qui montre ses réponses |
| [`home`](samples/home) | capteurs et lampe d'une maison par MQTT (Zigbee2MQTT, Home Assistant) |
| [`instruments`](samples/instruments) | cadrans, afficheurs, thermomètre, LED et multimètre, pilotés par un formulaire, un script, un pupitre de commande, une cuve régulée par des blocs, puis un train d'engrenages |
| [`forms`](samples/forms) | un devis, un quiz noté, un budget, un questionnaire et un bilan qui se remplit tout seul |
| [`interactive`](samples/interactive) | géométrie, physique, probabilités, fractales et deux jeux |
| [`tutorials`](samples/tutorials) | le résultat de chaque [tutoriel](docs/TUTORIALS.fr.md) : tableau de bord, simulation, physique, appareils réels, manette et MIDI |
| [`signals`](samples/signals) | deux générateurs de fonctions, un multiplexeur et un oscilloscope avec déclenchement et mode X-Y |
| [`heating`](samples/heating) | une pièce chauffée simulée bloc par bloc, du thermostat à l'enregistreur |
| [`japanese`](samples/japanese) | les quatre saisons du Japon, en japonais, avec des dessins animés et un quiz de lecture |
| [`python-examples`](samples/python-examples) | douze scripts courts pour apprendre |

## Documentation

| | |
|---|---|
| [Manuel](docs/MANUAL.fr.md) | présenter, créer, partager |
| [Tutoriels](docs/TUTORIALS.fr.md) | tableaux de bord, simulations et appareils réels, sans code |
| [Tutoriel des scripts](docs/SCRIPT-TUTORIAL.fr.md) | donner vie à une diapo, pas à pas |
| [API Python](docs/PYTHON-API.fr.md) | toutes les fonctions offertes aux scripts |
| [Piloter Evisto depuis un autre programme](docs/MCP.fr.md) | brancher un assistant ou votre propre programme, par MCP |
| [Langues](docs/LANGUAGES.md) | traduire l'interface |

## Compilation

Evisto est écrit en C++20 avec [Dear ImGui](https://github.com/ocornut/imgui) 1.92, dont l'atlas de polices dynamique garde le texte net à toutes les tailles, ainsi que GLFW, et Vulkan ou OpenGL 3 pour le dessin (Vulkan si le système l'a, sinon OpenGL ; `--renderer opengl|vulkan` ou la variable `IMGUI_APP_RENDERER` en impose un). Il est développé sous Windows.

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

Pour travailler en même temps sur l'une de ces bibliothèques et sur Evisto, placez-la dans un dossier du même nom à côté de `evisto` (`../imgui-app`...) et laissez le sous-module de côté. Hunspell, ImPlot et les en-têtes de Python sont aussi dans `third/`.

**La vidéo et le son** passent par Media Foundation et XAudio2, tous deux fournis avec Windows.

**Python 3.12 ou plus récent** anime les widgets script et le correcteur grammatical complet. Evisto le charge à la demande, et la compilation copie le paquet `grammar-engine` à côté de l'exécutable.

Un script prépare une version pour Windows : compilation Release de la solution, installateur ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) et zip portable, dans `dist/`, avec la version de `src/common/version.h` (`-SkipBuild` garde la compilation existante ; `-Grammar` fait l'édition avec le moteur de grammaire, environ 64 Mo de plus) :

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

L'installateur seul, après une compilation Release :

```
iscc installer\evisto.iss
```

Sous **Linux**, un script installe les paquets nécessaires, compile Evisto et fabrique un paquet Debian dans `build-linux` (Ubuntu 24.04, Linux Mint 22 ou une dérivée ; lancez-le sur le plus ancien système à prendre en charge) :

```
sh linux/build-deb.sh
sudo apt install ./build-linux/evisto_*.deb
```

Le paquet place le programme et ses ressources dans `/usr/lib/evisto`, avec un lien dans `/usr/bin`, une entrée de menu et les icônes ; les fichiers `.evo` s'ouvrent avec Evisto. Il fonctionne avec le Python 3.12 ou ultérieur du système. Vos réglages sont rangés dans `~/.local/share/evisto`.

## Organisation du dépôt

| Dossier | Contenu |
| --- | --- |
| `src/model` | Présentation, diapos, widgets, champs remplis par les scripts, JSON |
| `src/view` | Caméra, mises en page, rendu, polices, textures, coloration syntaxique |
| `src/ui` | Application : navigation, mode création, écran présentateur, historique, liens, barre d'icônes, journal, préférences |
| `src/analysis` | Orthographe et grammaire |
| `src/script` | Python : widgets script, formulaires, dessin, graphiques, touches et sons, analyse des risques |
| `src/media` | La vidéo et son export (Media Foundation), et les sons des scripts (XAudio2) |
| `src/export` | Export PDF (images PNG : `ui/app_export`) |
| `src/common` | Langues, journal, JSON, SHA-256, utilitaires |
| `lang` | Langues de l'interface |
| `docs` | Mode d'emploi, tutoriel des scripts, API Python, MCP, langues |
| `samples` | Présentations d'exemple |
| `templates` | Plans pour une nouvelle présentation |
| `installer` | Script Inno Setup |
| `third` | Sous-modules, Hunspell, ImPlot, en-têtes de Python |
| `tools` | Script de version, générateur de l'icône |

## Licence

Evisto est un logiciel libre sous licence **GNU Affero General Public License 3.0 ou ultérieure** (voir [LICENSE](LICENSE)). Les composants tiers gardent leur propre licence : Dear ImGui, ImPlot, GLFW, md4c, stb (MIT, zlib, domaine public), imgui-md, imgui-prose et grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), les en-têtes de CPython (licence PSF), le lexique de Grammalecte (MPL 2.0), les polices DejaVu et Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
