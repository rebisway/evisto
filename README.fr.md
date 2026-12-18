# Evisto

*English version: [README.md](README.md).*

**Montrez comment ça marche, en direct.** Evisto est un outil de visualisation pour expliquer et démontrer : des instruments qui bougent, des simulations qui tournent, de vrais appareils qui répondent, sur des diapos que la caméra survole. Enseignants, ingénieurs, makers et formateurs montrent un système en marche au lieu de le décrire.

![Une station de pompage, un studio, de la mécanique, des appareils connectés, des courbes et des alarmes](docs/images/showcase.png)

## Faites bouger les choses

Posez sur une diapo des **instruments** (cadrans, 7 segments, cuves, enregistreurs, feux tricolores, pompes, vannes, tuyaux, journaux d'alarmes, oscilloscope XY, traceur de fonction) et des **commandes** que le public peut toucher (interrupteurs, curseurs, boutons rotatifs, joystick, pavé numérique, clavier de piano, table de mixage). Tirez un fil de l'une à l'autre : le cadran suit le curseur. Sans code.

| Un studio : piano, table de mixage et vumètres | Une station de pompage et ses alarmes |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Station](docs/images/plant.png) |

## Simulez sans code

Les **blocs** calculent à chaque image : générateurs, seuils, portes logiques, minuteries, lissages, intégrateurs, compteurs, régulateur PID, chronomètre, n'importe quelle formule, et deux systèmes physiques résolus en direct, un pendule et une masse sur un ressort. Reliez-les et un procédé tourne sur la diapo, prêt pour les « et si ? ».

| Mécanique : pendule et ressort | Courbes et figures de Lissajous |
| --- | --- |
| ![Mécanique](docs/images/lab.png) | ![Fonctions](docs/images/functions.png) |

## Branchez le monde réel

Les mêmes fils transportent les valeurs de vrais appareils, et les leur renvoient :

| Liaison | Pour |
| --- | --- |
| **MQTT** | capteurs Zigbee via Zigbee2MQTT, Home Assistant, ESPHome, tout broker |
| **HTTP** | prises Shelly et Tasmota, API REST qui répondent en JSON |
| **Modbus TCP** | automates, compteurs d'énergie, onduleurs |
| **Port série** | Arduino, ESP32 et autres cartes qui impriment leurs valeurs |
| **MIDI** | claviers, contrôleurs, synthétiseurs, en entrée et en sortie |
| **Manette** | joysticks et manettes en USB ou Bluetooth |

Une présentation ne touche au réseau qu'une fois que vous l'autorisez.

![Un capteur Zigbee, une prise Shelly et une carte Arduino](docs/images/tutorial-4.png)

## Racontez l'histoire

Vos diapos se placent sur une roue, une frise, une grille, une spirale, un arbre ou éparpillées sur une table, et la caméra vole de l'exposé entier jusqu'à un détail. Le public voit toujours où il en est.

![De l'exposé entier à une diapo, puis à l'un de ses éléments](docs/images/navigation.gif)

- **Présentez** avec un écran présentateur, des répétitions chronométrées, le dessin sur les diapos, un exposé qui se joue tout seul avec votre voix.
- **Créez** en Markdown sur la diapo, avec formes et connecteurs, dessins SVG et DXF, graphiques depuis un CSV ou un tableur, code en couleurs, images, vidéos et sons.
- **Démarrez vite** : **Fichier > Nouvelle présentation** montre en images chaque modèle, mise en page, forme de diapo et thème de couleurs.

| Mises en page | Écran présentateur |
| --- | --- |
| ![Mises en page](docs/images/layouts.png) | ![Écran présentateur](docs/images/presenter.png) |

## Allez plus loin avec Python et l'IA

Quelques lignes de **Python** dans une diapo font tout le reste : une figure de géométrie à déformer, une expérience de physique, un quiz dont les résultats remplissent une autre diapo, un jeu. Les scripts lisent et écrivent les mêmes canaux que les instruments.

| Déplacez les sommets | Regardez la physique à l'œuvre |
| --- | --- |
| ![Un triangle et ses droites remarquables](docs/images/canvas.gif) | ![Un double pendule et une orbite](docs/images/physics.gif) |

Votre assistant IA peut créer et mettre à jour des diapos grâce à **MCP**, le Model Context Protocol, par exemple un tableau de bord tenu à jour pendant que vous le présentez : [voir comment](docs/MCP.fr.md).

![Un tableau de bord passe au rouge, puis revient à la normale](docs/images/dashboard.gif)

## Partagez

Un seul fichier `.evo` contient tout ; les exports PDF, PNG et vidéo sont à un clic. Trois thèmes, sept langues : anglais, français, allemand, espagnol, italien, néerlandais et portugais du Brésil.

## Prise en main

1. Installez Evisto avec `Evisto-<version>-setup.exe`, ou décompressez la version portable et lancez `evisto.exe`.
2. Ouvrez **Aide > Exemples > tutorials**, puis suivez les [tutoriels](docs/TUTORIALS.fr.md) : un tableau de bord, une simulation, de la physique, de vrais appareils, en quelques minutes chacun.
3. Les **flèches** pour avancer, **F5** pour présenter, **Ctrl+E** pour créer.

## Exemples

Tous se trouvent dans le menu **Aide > Exemples**.

**Visualiser et simuler**

| Exemple | Ce qu'il montre |
| --- | --- |
| [`tutorials`](samples/tutorials) | le résultat de chaque [tutoriel](docs/TUTORIALS.fr.md) : tableau de bord, simulation, physique, appareils réels, manette et MIDI |
| [`plant`](samples/plant) | une station de pompage animée par des blocs : pompe, vanne, tuyaux, alarmes, arrêt d'urgence, puis la même avec un automate Modbus |
| [`lab`](samples/lab) | un pendule et un ressort résolus en direct, un traceur de fonction, des figures de Lissajous |
| [`studio`](samples/studio) | un clavier de piano et une table de mixage qui jouent sur le synthétiseur de l'ordinateur, puis un vrai clavier MIDI à l'écran |
| [`instruments`](samples/instruments) | cadrans, afficheurs, thermomètre, LED et multimètre, pilotés par un formulaire, un script, un pupitre de commande, une cuve régulée par des blocs, puis un train d'engrenages |
| [`signals`](samples/signals) | deux générateurs de fonctions, un multiplexeur et un oscilloscope avec déclenchement et mode X-Y |
| [`heating`](samples/heating) | une pièce chauffée simulée bloc par bloc, du thermostat à l'enregistreur |
| [`home`](samples/home) | les capteurs et une lampe d'une maison via MQTT (Zigbee2MQTT, Home Assistant) |
| [`dashboard`](samples/dashboard) | une salle de contrôle dont les chiffres et les couleurs changent en temps réel |

**Interagir et programmer**

| Exemple | Ce qu'il montre |
| --- | --- |
| [`interactive`](samples/interactive) | géométrie, physique, probabilités, fractales et deux jeux |
| [`forms`](samples/forms) | un devis, un quiz noté, un budget, une enquête et une synthèse qui se remplit toute seule |
| [`survey`](samples/survey) | un formulaire construit à la souris, sans Python, et la diapo qui montre ses réponses |
| [`data`](samples/data) | tableaux et graphiques, depuis des fichiers CSV ou saisis dans la présentation |
| [`python-examples`](samples/python-examples) | douze petits scripts pour apprendre |

**Présenter et raconter**

| Exemple | Ce qu'il montre |
| --- | --- |
| [`welcome`](samples/welcome) | une visite guidée d'Evisto |
| [`timeline`](samples/timeline) | une brève histoire de l'informatique, le long d'une frise |
| [`network`](samples/network) | quatre étoiles reliées par leurs centres |
| [`planets`](samples/planets) | le système solaire sur une spirale |
| [`orchestra`](samples/orchestra) | les instruments de l'orchestre en arbre |
| [`roadmap`](samples/roadmap) | les étapes d'un produit, avec un budget en direct |
| [`project`](samples/project) | une réunion de lancement : diagramme de Gantt, kanban, horloge, risques montrés pas à pas, compte à rebours |
| [`trip`](samples/trip) | un voyage préparé sur une table : carte, itinéraire, budget, liste |
| [`shapes`](samples/shapes) | formes, connecteurs, dessin à main levée, SVG et DXF |
| [`cheatsheet`](samples/cheatsheet) | Python en neuf cartes |
| [`japanese`](samples/japanese) | les quatre saisons du Japon, en japonais, avec des dessins animés et un quiz de lecture |

## Documentation

| | |
|---|---|
| [Tutoriels](docs/TUTORIALS.fr.md) | tableaux de bord, simulations et appareils réels, sans code |
| [Manuel](docs/MANUAL.fr.md) | chaque widget, bloc et liaison ; présenter, créer, partager |
| [Tutoriel des scripts](docs/SCRIPT-TUTORIAL.fr.md) | donner vie à une diapo en Python, pas à pas |
| [API Python](docs/PYTHON-API.fr.md) | toutes les fonctions offertes aux scripts |
| [Piloter Evisto de l'extérieur](docs/MCP.fr.md) | brancher un assistant ou votre propre programme, via MCP |
| [Format des fichiers](docs/FORMAT.fr.md) | le fichier de présentation, widget par widget |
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
