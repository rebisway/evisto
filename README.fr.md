# Evisto

*English version: [README.md](README.md).*

**Présentations dynamiques, tableaux de bord, simulation, pilotage.** Avec Evisto, vos diapos ne se contentent pas d'afficher du texte et des images : elles contiennent des instruments qui réagissent, des simulations qui tournent et des appareils réels branchés en direct.

![Une station de pompage, un studio, de la mécanique, des appareils connectés, des courbes et des alarmes](docs/images/showcase.png)

## Présentations dynamiques

Les diapos sont disposées sur une roue, une frise, une grille, une spirale, un arbre, ou librement sur une table. La caméra passe de la vue d'ensemble à un détail, et le public sait toujours où il en est.

![De l'exposé entier à une diapo, puis à l'un de ses éléments](docs/images/navigation.gif)

Evisto est aussi un logiciel de présentation complet : écran présentateur, répétitions chronométrées, annotations à main levée. Une vidéo ou un son démarre tout seul quand vient son étape.

Enregistrez votre exposé une fois, avec votre voix si vous le souhaitez, et Evisto le rejoue tout seul : sur un stand, sur l'écran d'un hall, ou pour les absents. La narration peut s'ajouter après coup, la durée de chaque étape se règle, et l'ensemble s'exporte en MP4 jusqu'en 4K, ou en vidéo verticale 9:16 pour les réseaux sociaux.

![Un exposé enregistré qui se déroule tout seul, puis mis en pause](docs/images/playback.gif)

Pour la création, Evisto met à disposition des outils pour écrire en Markdown sur la diapo, dessiner, relier des formes par des connecteurs, importer des fichiers SVG ou DXF, convertir un tableau de données en graphique, et insérer du code coloré, des images, des vidéos ou des sons. La fenêtre **Fichier > Nouvelle présentation** présente en vignettes les modèles, les mises en page et les thèmes.

| Mises en page | Écran présentateur |
| --- | --- |
| ![Mises en page](docs/images/layouts.png) | ![Écran présentateur](docs/images/presenter.png) |

## Tableaux de bord

La bibliothèque propose une vingtaine d'instruments (cadrans, afficheurs 7 segments, cuves, enregistreurs, feux, pompes, vannes, journal d'alarmes, oscilloscope XY, traceur de courbes…) et une douzaine de commandes à manipuler pendant l'exposé : interrupteurs, curseurs, boutons rotatifs, joystick, pavé numérique, clavier de piano, table de mixage.

Pour relier une commande à un instrument, il suffit de tirer un fil entre les deux. Le cadran suit alors le curseur, sans écrire une ligne de code.

| Un studio : piano, table de mixage et vumètres | Une station de pompage et ses alarmes |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Station](docs/images/plant.png) |

## Formulaires et sondages

Devis, quiz notés, budgets et enquêtes se construisent à la souris, sans code. Les réponses sont enregistrées avec la présentation et alimentent les textes et graphiques d'autres diapos.

Pour faire voter la salle, une diapo de vote affiche un QR code : le public le scanne, une page web s'ouvre sur son téléphone, et les barres grandissent à mesure que les réponses arrivent. Evisto sert lui-même cette page sur le réseau local, sans compte ni connexion à Internet. N'importe quelle adresse peut aussi devenir un QR code, qui peut suivre la réponse à un formulaire.

| Formulaires, quiz et récapitulatif | Vote du public par QR code |
| --- | --- |
| ![Formulaires](docs/images/forms.png) | ![Vote](docs/images/poll.png) |

## Simulation

Les blocs de calcul font tourner un procédé directement dans la diapo : générateurs de signaux, seuils, logique, temporisations, filtres, intégrateurs, compteurs, régulateur PID, chronomètre et formules libres. Un pendule et un système masse-ressort sont aussi résolus en temps réel.

Les blocs se câblent comme un schéma, et chaque réglage peut être modifié en pleine présentation pour observer son effet.

| Mécanique : pendule et ressort | Courbes et figures de Lissajous |
| --- | --- |
| ![Mécanique](docs/images/lab.png) | ![Fonctions](docs/images/functions.png) |

## Pilotage

Les instruments affichent des mesures réelles et les commandes pilotent de vrais équipements, grâce aux liaisons suivantes :

| Liaison | Exemples d'usage |
| --- | --- |
| **MQTT** | capteurs Zigbee (Zigbee2MQTT), Home Assistant, ESPHome |
| **HTTP** | prises Shelly et Tasmota, API REST en JSON |
| **Modbus TCP** | automates, compteurs d'énergie, onduleurs |
| **Port série** | Arduino, ESP32 et autres cartes |
| **MIDI** | claviers, contrôleurs et synthétiseurs |
| **Manette** | joysticks et manettes USB ou Bluetooth |

Par sécurité, une présentation n'accède au réseau qu'après votre accord.

![Un capteur Zigbee, une prise Shelly et une carte Arduino](docs/images/tutorial-4.png)

## Python et assistants IA

Pour aller au-delà des blocs, quelques lignes de **Python** suffisent : une figure de géométrie à déformer, une expérience de physique, un quiz dont les résultats s'affichent sur une autre diapo, un jeu. Les scripts partagent les mêmes canaux que les instruments.

| Déplacez les sommets | La physique en mouvement |
| --- | --- |
| ![Un triangle et ses droites remarquables](docs/images/canvas.gif) | ![Un double pendule et une orbite](docs/images/physics.gif) |

Un assistant IA peut aussi créer et modifier vos diapos via **MCP** (Model Context Protocol), et même tenir un tableau de bord à jour pendant que vous le présentez : [voir comment](docs/MCP.fr.md).

![Un tableau de bord passe au rouge, puis revient à la normale](docs/images/dashboard.gif)

## Carte graphique

Des shaders et des solides 3D dans les widgets et les scripts (`ui.shader`, `ui.mesh`, `ui.read`), sous Vulkan ou OpenGL, avec le choix de la carte et un test de vitesse. Le tutoriel GPU et le jeu Bourgade, dans le menu des exemples, les mettent en pratique.

## Partage

Une présentation tient dans un seul fichier `.evo`. Elle s'exporte en PDF, en images PNG ou en vidéo. L'interface existe en trois thèmes et sept langues : anglais, français, allemand, espagnol, italien, néerlandais et portugais du Brésil.

## Prise en main

1. Installez Evisto avec `Evisto-<version>-setup.exe`, ou décompressez la version portable et lancez `evisto.exe`.
2. Ouvrez **Aide > Exemples > tutorials** et suivez les [tutoriels](docs/TUTORIALS.fr.md) : chacun prend quelques minutes.
3. Les **flèches** font avancer l'exposé, **F5** lance la présentation en plein écran et **Ctrl+E** passe en mode création.

## Exemples

Tous se trouvent dans le menu **Aide > Exemples**.

**Visualiser et simuler**

| Exemple | Objectif |
| --- | --- |
| [`tutorials`](samples/tutorials) | le résultat de chaque [tutoriel](docs/TUTORIALS.fr.md) : tableau de bord, simulation, physique, appareils réels, manette et MIDI |
| [`plant`](samples/plant) | une station de pompage simulée (pompe, vanne, alarmes, arrêt d'urgence), puis la même raccordée à un automate Modbus |
| [`lab`](samples/lab) | un pendule et un ressort résolus en direct, un traceur de fonction, des figures de Lissajous |
| [`studio`](samples/studio) | un clavier de piano et une table de mixage reliés au synthétiseur de l'ordinateur, et un vrai clavier MIDI affiché à l'écran |
| [`blocks`](samples/blocks) | les blocs de signal sur des courbes : limites, rampe, dérivée, moyenne, crête, fronts, anti-rebond et retard |
| [`instruments`](samples/instruments) | cadrans, afficheurs, thermomètre, LED et multimètre, pilotés par un formulaire, un script, un pupitre de commande, une cuve régulée par des blocs, puis un train d'engrenages |
| [`signals`](samples/signals) | deux générateurs de fonctions, un multiplexeur et un oscilloscope avec déclenchement et mode X-Y |
| [`heating`](samples/heating) | une pièce chauffée simulée bloc par bloc, du thermostat à l'enregistreur |
| [`home`](samples/home) | les capteurs et une lampe d'une maison via MQTT (Zigbee2MQTT, Home Assistant) |
| [`dashboard`](samples/dashboard) | une salle de contrôle dont les chiffres et les couleurs changent en temps réel |

**Interagir et programmer**

| Exemple | Objectif |
| --- | --- |
| [`interactive`](samples/interactive) | géométrie, physique, probabilités, fractales et deux jeux |
| [`forms`](samples/forms) | un devis, un quiz noté, un budget, une enquête et une synthèse qui se remplit toute seule |
| [`survey`](samples/survey) | un formulaire construit à la souris, sans Python, et la diapo qui montre ses réponses |
| [`data`](samples/data) | tableaux et graphiques, depuis des fichiers CSV ou saisis dans la présentation |
| [`python-examples`](samples/python-examples) | douze petits scripts pour apprendre |

**Présenter et raconter**

| Exemple | Objectif |
| --- | --- |
| [`welcome`](samples/welcome) | une visite guidée d'Evisto |
| [`cybersecurity`](samples/cybersecurity) | une formation complète d'une heure, en français, anglais, allemand et espagnol : huit chapitres reliés, quiz, votes et simulations |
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

Evisto est écrit en C++20 avec [Dear ImGui](https://github.com/ocornut/imgui) 1.92, ainsi que GLFW, et Vulkan ou OpenGL 3 pour le dessin.

Clonez le dépôt avec ses sous-modules, puis compilez avec Visual Studio (ouvrir `evisto.sln`) ou avec CMake :

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Trois bibliothèques arrivent en sous-modules dans `third/` :

| Sous-module | usage |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Fenêtre, boucle principale, polices, pont de test, couche système ; Dear ImGui 1.92.1 et GLFW sont inclus |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Formulaires de propriétés, le rendu Markdown `imgui-md`, l'éditeur de texte `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | Le correcteur de grammaire, en Python |

Pour travailler en même temps sur l'une de ces bibliothèques et sur Evisto, placez-la dans un dossier du même nom à côté de `evisto` (`../imgui-app`...) et laissez le sous-module de côté. Hunspell, ImPlot et les en-têtes de Python sont aussi dans `third/`.

**Multimédia** utilise miniaudio pour l’audio sur toutes les plateformes. Windows utilise Media Foundation pour la vidéo et Windows.Data.Pdf pour les PDF. Linux et macOS utilisent GStreamer et Poppler. Sur macOS, installez les dépendances avant de compiler avec `brew install gstreamer poppler pkg-config`.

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
| `src/media` | Routage et scripts audio (miniaudio), vidéo et export (Media Foundation ou GStreamer), PDF (Windows.Data.Pdf ou Poppler) |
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
