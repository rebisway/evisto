# Tutoriels : des présentations dynamiques sans code

*English version: [TUTORIALS.en.md](TUTORIALS.en.md).*

Ces cinq tutoriels montrent comment construire des diapos vivantes sans programmer : un tableau de bord, une simulation, une expérience de physique, une maison connectée et un poste de commande avec manette et clavier MIDI. Le résultat de chacun se trouve dans l'exemple `samples/tutorials`, que vous pouvez garder ouvert pour comparer.

## Le principe

Tout repose sur les **canaux**. Un canal est simplement un nom, par exemple `vitesse`, qui porte une valeur.

- Une **commande** (curseur, interrupteur, bouton…) écrit sa valeur dans un canal.
- Un **instrument** (cadran, voyant, enregistreur…) affiche la valeur du canal qu'il lit.
- Un **fil** relie les deux. En mode création, faites glisser le point situé à droite d'un widget jusqu'à un autre widget.

Les tutoriels se font en mode création (**Ctrl+E**). Les widgets s'ajoutent depuis la bibliothèque, avec le bouton **+ Widget**.

## 1. Un tableau de bord

![Un curseur pilote un cadran, un afficheur et un feu](images/tutorial-1.png)

1. Créez une présentation (**Ctrl+N**). Dans la bibliothèque, ajoutez un **curseur** (catégorie *Commandes*), puis un **cadran à aiguille**, un **7 segments** et un **feu tricolore** (catégorie *Instruments*).
2. Sélectionnez le curseur et réglez-le dans ses propriétés : canal `vitesse`, minimum 0, maximum 160, unité `km/h`.
3. Tirez un fil du curseur vers le cadran, puis vers l'afficheur et le feu. Ils lisent désormais tous le canal `vitesse`.
4. Sur le cadran et le feu, indiquez 110 dans **Alerte à partir de** et 140 dans **Alarme à partir de**. Le cadran affiche ses zones orange et rouge, et le feu change de couleur au passage des seuils.
5. Pour finir, ajoutez un **interrupteur** et une **LED**, et reliez-les.

Lancez la présentation (**F5**) et déplacez le curseur : les trois instruments réagissent ensemble. Pour que le public voie aussi les fils, cochez **Fils pendant l'exposé** dans les propriétés de la présentation.

## 2. Une simulation sans code

![Un procédé simulé, un enregistreur et un journal d'alarmes](images/tutorial-2.png)

Les **blocs** effectuent un calcul à chaque image et écrivent le résultat dans un canal, comme le ferait une commande.

1. Ajoutez un bloc **Générateur** (catégorie *Blocs*) : forme sinus, période 10 s, amplitude 45, décalage 50, sortie `brut`.
2. Ajoutez un bloc **Lissage** : reliez `brut` à son entrée A, réglez la constante de temps sur 1,5 s et nommez la sortie `niveau`. Ce bloc joue le rôle d'un capteur un peu lent.
3. Reliez `niveau` à un **enregistreur**, à une **cuve** et à un **journal d'alarmes**, avec une alerte à 75 et une alarme à 90.
4. Ajoutez un **bouton poussoir** et reliez-le à la seconde entrée du journal : il servira à acquitter les alarmes.

Pendant la présentation, le journal note l'heure de chaque dépassement de seuil, et le bouton le remet à zéro.

## 3. De la physique en direct

![Un pendule dont la longueur vient d'un curseur, et une courbe modifiée par un bouton rotatif](images/tutorial-3.png)

1. Ajoutez un curseur `longueur` réglé de 0,2 à 3 m, puis un bloc **Oscillateur pendulaire**. Reliez `longueur` à son entrée L, fixez l'angle de départ à 40° et nommez la sortie `angle`.
2. Reliez `angle` à un instrument **Pendule**, qui dessine l'oscillation, et à un enregistreur. Allongez le fil du pendule : la période augmente, comme le prévoit la théorie.
3. Ajoutez un **bouton rotatif** `b` et un **traceur de fonction** avec la formule `a * sin(b * x) * exp(-x^2 / 40)`. Reliez le curseur à son entrée a et le bouton rotatif à son entrée b.

Tournez le bouton pendant l'exposé : la courbe se resserre en temps réel. Les blocs **Ressort** et **Formule** fonctionnent sur le même modèle.

## 4. Des appareils réels

![Un capteur Zigbee, une prise Shelly et une carte Arduino](images/tutorial-4.png)

Une liaison fait entrer dans la présentation les valeurs d'un appareil réel. Chaque ligne d'une liaison peut aussi fonctionner dans l'autre sens et envoyer un canal à l'appareil.

1. **Capteur Zigbee** : ajoutez **+ MQTT (domotique)** et indiquez l'adresse de votre broker (Zigbee2MQTT ou Home Assistant). Créez une ligne qui lit le sujet `zigbee2mqtt/salon`, champ `temperature`, dans le canal `temperature`, puis reliez ce canal à un thermomètre.
2. **Prise Shelly** : ajoutez **+ HTTP (Shelly, Tasmota)** avec l'adresse de la prise. Une première ligne lit `apower` dans le canal `puissance`, affiché par un **galvanomètre**. Une seconde ligne, en envoi, appelle `/relay/0?turn={on}` : reliez-y un interrupteur pour allumer et éteindre la prise.
3. **Arduino** : ajoutez **+ Port série** et choisissez le port et la vitesse. Si la carte envoie `t=21.5`, le canal `t` prend la valeur 21,5. Dans l'autre sens, une ligne en envoi peut écrire `led=1` sur la carte quand un interrupteur change.

À l'ouverture de la présentation, Evisto demande votre accord avant d'accéder au réseau : cliquez sur **Autoriser les connexions**. Le voyant de chaque liaison passe au vert dès que l'appareil répond. La liaison **+ Modbus TCP** fonctionne de la même manière avec les registres d'un automate ou d'un compteur.

## 5. Manettes et MIDI

![Une manette, un joystick à la souris et un clavier MIDI](images/tutorial-5.png)

1. Branchez une manette, puis ajoutez **+ Joystick / manette**. Ajoutez une ligne, cliquez sur son bouton **?** et bougez un stick : la ligne reconnaît l'axe toute seule. Faites de même pour un bouton.
2. Reliez les deux axes à un **oscilloscope XY** : le point suit le stick.
3. Ajoutez **+ MIDI**, choisissez l'entrée de votre clavier et utilisez **?** pour lui faire reconnaître la molette de modulation. Reliez-la à un **bargraphe** gradué de 0 à 127.

Pas de manette sous la main ? La commande **Joystick** écrit les mêmes canaux à la souris.

## Pour aller plus loin

- Le [manuel](MANUAL.fr.md) décrit chaque widget, chaque bloc et chaque liaison.
- Le [tutoriel des scripts](SCRIPT-TUTORIAL.fr.md) montre comment lire et écrire ces mêmes canaux en Python, avec `ui.shared`.
