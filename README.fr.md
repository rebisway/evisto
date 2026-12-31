# Evisto

*English version: [README.md](README.md).*

**Evisto réunit présentation, supervision, pilotage et simulation :** sur vos diapos, les instruments mesurent, les commandes agissent sur vos équipements et les modèles calculent. Vous ne décrivez plus un système, vous le montrez à l’œuvre.

![Une station de pompage, un studio, de la mécanique, des objets connectés, des courbes et des alarmes](docs/images/showcase.png)

## Ses possibilités

### Présenter

Les diapos se rangent en carré ou en rectangle, sur une roue, une frise, une grille, une spirale, un arbre ou librement sur une table, et la caméra glisse de la vue d’ensemble jusqu’au détail. Écran du présentateur, répétition chronométrée, annotations, routes nommées. Un exposé enregistré se rejoue tout seul et s’exporte en MP4, horizontal ou vertical.

![De l’exposé entier à une diapo, puis à l’un de ses éléments](docs/images/navigation.gif)

### Créer

Markdown écrit sur la diapo, formes et connecteurs, dessin libre, SVG et DXF, images, vidéo, son, code coloré, tableaux et graphiques, formulaires, quiz, sondages auxquels le public répond par QR code, Gantt et Kanban. Palette de commandes (Ctrl+K), rechercher et remplacer, grille et guides. Les fichiers PowerPoint et Impress s’importent.

| Dispositions | Écran du présentateur |
| --- | --- |
| ![Dispositions](docs/images/layouts.png) | ![Présentateur](docs/images/presenter.png) |

### Simuler et mesurer

Instruments, commandes et blocs de calcul sont reliés par des canaux : tirez un fil, le cadran suit le curseur. Signaux, logique, filtres, PID, engrenages, mécanismes (came, bielle-manivelle, crémaillère, courroie, vérin), pendules, programmes visuels, logigrammes et grafcets qui s’exécutent. L’inspecteur des canaux montre, enregistre, force et arbitre les valeurs.

| Studio | Station de pompage |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Station](docs/images/plant.png) |

### Laisser tomber

Le widget Physique réunit des corps qui tombent, se heurtent et tiennent ensemble, avec liaisons, ressorts et moteurs, réglés sans code et pilotés par des canaux. Les textes, images et formes d’une diapo peuvent aussi tomber et rebondir. Les scripts y ajoutent personnages, véhicules, tissus et ballons ([manuel](docs/MANUAL.fr.md#physique)).

| Pendule inversé, tenu par un PID | Widgets qui tombent |
| --- | --- |
| ![Une tige tenue droite sur son chariot](docs/images/physics-pendulum.png) | ![Des textes et des formes tombent sur deux planches inclinées](docs/images/physics-widgets.png) |

### Piloter de vrais appareils

MQTT, HTTP et HTTPS, WebSocket, UDP et OSC, Modbus TCP et RTU, série, Bluetooth LE, HID, MIDI, manettes. Une présentation ne va sur le réseau qu’avec votre accord. Des fichiers texte, journal ou JSON se lient de la même façon, tout comme les bases SQLite, PostgreSQL et SQL Server, grâce à des [modules](https://github.com/rebisway/evisto-modules) installés à la demande ([connecteurs](docs/CONNECTORS.fr.md)).

![Un capteur Zigbee, une prise Shelly et une carte Arduino](docs/images/tutorial-4.png)

### Programmer en Python

Quand les blocs ne suffisent pas : figures interactives, physique, jeux, avec un débogueur. Les scripts partagent les canaux des instruments.

| Tirez les sommets | Physique en mouvement |
| --- | --- |
| ![Un triangle et ses droites remarquables](docs/images/canvas.gif) | ![Un double pendule et une orbite](docs/images/physics.gif) |

### Un véritable environnement applicatif

Evisto ne sert pas qu’à présenter : il peut être utilisé comme un véritable environnement applicatif. Une diapo devient un programme dans son onglet, avec ses boutons, commandes, formulaires, scripts et liaisons avec des appareils, ses données enregistrées à part, ses langues et l’impression. Une présentation peut même s’ouvrir directement sur ses applications. Par exemple, planning Gantt et tableau Kanban liés, dans **Applications > Modèles**. Les textes d’une présentation peuvent se traduire en plusieurs langues.

![Un planning de projet ouvert dans un onglet application](docs/images/application-tabs.png)

![Les mêmes tâches sur le tableau Kanban](docs/images/application-board.png)

### Exploiter la carte graphique

Shaders, solides 3D, caméras et images calculées (fractales, bruit, paysages) dans les widgets et les scripts, sous Vulkan ou OpenGL. Pour les jeux et les simulations, les scripts gardent leurs maillages sur la carte (`ui.scene3d`) et, sous Vulkan, y font leurs calculs.

### Travailler avec un assistant

Un assistant IA ou votre propre programme crée et modifie les diapos par [MCP](docs/MCP.fr.md).

![Un tableau de bord passe au rouge puis revient à la normale](docs/images/dashboard.gif)

Une présentation est un seul fichier `.evo`, exportable en PDF, PNG ou vidéo. Trois thèmes, sept langues.

## Démarrage rapide

1. Lancez `Evisto-<version>-setup.exe`, ou décompressez la version portable et lancez `evisto.exe` (Windows 10 et 11, 64 bits).
2. Ouvrez **Aide > Exemples** et suivez les [tutoriels](docs/TUTORIALS.fr.md).
3. Les **flèches** font avancer l’exposé, **F5** présente en plein écran, **Ctrl+E** passe en mode création.

## Exemples

Tous dans **Aide > Exemples**, par thème ; sources dans [`samples`](samples).

| Thème | Exemples |
| --- | --- |
| Découverte | [`welcome`](samples/welcome), [`tutorials`](samples/tutorials), [`interactive`](samples/interactive), [`shapes`](samples/shapes), [`nested`](samples/nested), [`network`](samples/network) |
| Contrôle et simulation | [`plant`](samples/plant), [`lab`](samples/lab), [`instruments`](samples/instruments), [`signals`](samples/signals), [`blocks`](samples/blocks), [`logic`](samples/logic), [`heating`](samples/heating), [`home`](samples/home), [`dashboard`](samples/dashboard), [`automation`](samples/automation), [`quay`](samples/quay) |
| Données et formulaires | [`data`](samples/data), [`files`](samples/files), [`forms`](samples/forms), [`survey`](samples/survey), [`generative`](samples/generative) |
| Scripts | [`python-examples`](samples/python-examples), [`algorithms`](samples/algorithms), [`cheatsheet`](samples/cheatsheet) |
| Carte graphique | [`gpu-tutorial`](samples/gpu-tutorial), [`physics`](samples/physics), [`shader`](samples/shader), [`bourgade`](samples/bourgade), [`tidewatch-3d`](samples/tidewatch-3d) |
| Audio | [`audio`](samples/audio), [`studio`](samples/studio), [`mixer`](samples/mixer), [`orchestra`](samples/orchestra) |
| Jeux | [`gamepad`](samples/gamepad), [`falling-blocks`](samples/falling-blocks), [`brick-breaker`](samples/brick-breaker), [`maze-chase`](samples/maze-chase), [`ion-patrol`](samples/ion-patrol), [`glasshouse-leap`](samples/glasshouse-leap), [`canyon-rally`](samples/canyon-rally), [`rivage-grand-prix`](samples/rivage-grand-prix), [`last-parcel`](samples/last-parcel), [`tide-lighthouse`](samples/tide-lighthouse), [`port-of-bad-deals`](samples/port-of-bad-deals), [`wildlands`](samples/wildlands) |
| Travail | [`project`](samples/project), [`project-management`](samples/project-management), [`roadmap`](samples/roadmap), [`trip`](samples/trip), [`cybersecurity`](samples/cybersecurity) |
| Culture | [`planets`](samples/planets), [`timeline`](samples/timeline), [`japanese`](samples/japanese) |

### Des jeux plus ambitieux

Eux aussi créés avec Evisto, dans leur propre dépôt : [evisto-games](https://github.com/rebisway/evisto-games).

| [Wildlands 2](https://github.com/rebisway/evisto-games/blob/main/README.fr.md#wildlands-2) | [Mendlands](https://github.com/rebisway/evisto-games/blob/main/README.fr.md#mendlands) |
| --- | --- |
| [![Une fusée sur une planète qui reverdit](docs/images/game-wildlands-2.jpg)](https://github.com/rebisway/evisto-games/blob/main/README.fr.md#wildlands-2) | [![Une carrière où reviennent les arbres et l’eau](docs/images/game-mendlands.jpg)](https://github.com/rebisway/evisto-games/blob/main/README.fr.md#mendlands) |
| Six mondes de blocs à explorer et à réparer. **Disponible** | Faire revivre une terre dévastée. En cours |

## Documentation

| | |
| --- | --- |
| [Tutoriels](docs/TUTORIALS.fr.md) | sans code |
| [Manuel](docs/MANUAL.fr.md) | chaque widget, bloc et connexion |
| [Connecteurs](docs/CONNECTORS.fr.md) | chaque liaison, avec exemples |
| [Tutoriel des scripts](docs/SCRIPT-TUTORIAL.fr.md) | Python pas à pas |
| [API Python](docs/PYTHON-API.fr.md) | toutes les fonctions des scripts |
| [MCP](docs/MCP.fr.md) | piloter Evisto de l’extérieur |
| [Bridge](docs/BRIDGE.fr.md) | tester une présentation par script, avec captures |
| [Format de fichier](docs/FORMAT.fr.md) | le fichier de présentation |
| [Langues](docs/LANGUAGES.md) | traduire l’interface |

## Compilation

C++20 avec [Dear ImGui](https://github.com/ocornut/imgui), GLFW, Vulkan et OpenGL. Clonez avec les sous-modules, puis ouvrez `evisto.sln` avec Visual Studio, ou utilisez CMake :

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Le son passe par miniaudio ; la vidéo et les PDF par Media Foundation et Windows.Data.Pdf sous Windows, GStreamer et Poppler ailleurs (macOS : `brew install gstreamer poppler pkg-config`). Les scripts demandent Python 3.12 ou plus récent, chargé à la demande.

Tests du cœur et de son Python : cibles CMake `evisto_core_tests` et `evisto_python_tests`.

Version Windows (installateur avec [Inno Setup](https://jrsoftware.org/isinfo.php) 6 et zip portable, dans `dist/`) :

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

Paquet Debian sous Linux (Ubuntu 24.04, Linux Mint 22 ou dérivée) :

```
sh linux/build-deb.sh
sudo apt install ./build-linux/evisto_*.deb
```

## Organisation

| Dossier | Contenu |
| --- | --- |
| `src/model` | Présentation, diapos, widgets |
| `src/core` | Canaux et simulation, séparés de l’affichage |
| `src/view` | Affichage : caméra, dispositions, rendu |
| `src/app` | Application : navigation, présentateur, historique |
| `src/editor` | Mode création et panneaux de propriétés |
| `src/devices` | Réseau, audio, vidéo |
| `src/script` | Python |
| `src/remote` | MCP |
| `src/generation` | Moteurs de génération |
| `src/import`, `src/export` | Import, export |
| `lang`, `docs`, `samples` | Langues, documentation, exemples |
| `installer`, `tools` | Installateur et outils |

## Licence

Logiciel libre sous **GNU Affero General Public License 3.0 ou ultérieure** (voir [LICENSE](LICENSE)). Les composants tiers gardent leur licence : Dear ImGui, ImPlot, GLFW, md4c, stb, miniaudio, TinySoundFont, imgui-md, imgui-prose, grammar-engine, glslang, Jolt Physics (MIT, BSD, zlib, domaine public), Hunspell (MPL/GPL/LGPL), en-têtes CPython (PSF), lexique de Grammalecte (MPL 2.0), polices DejaVu et Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
