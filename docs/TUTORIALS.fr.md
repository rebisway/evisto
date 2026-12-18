# Tutoriels : des diapos qui mesurent, calculent et pilotent

*English version: [TUTORIALS.en.md](TUTORIALS.en.md).*

Ces cinq tutoriels construisent, sans une ligne de code, des diapos vivantes : un tableau de bord, une simulation, une expérience de physique, une maison connectée et une manette. L'exemple `samples/tutorials` contient le résultat de chacun ; ouvrez-le à côté pour comparer.

Trois idées suffisent :

- Une **commande** (curseur, interrupteur, bouton) écrit une valeur dans un **canal**, un simple nom comme `vitesse`.
- Un **instrument** (cadran, voyant, enregistreur) affiche le canal qu'il lit.
- Un **fil** relie les deux : en mode création, tirez depuis le point de droite d'un widget jusqu'à un autre widget.

Tout se passe en mode création (**Ctrl+E**) et dans la bibliothèque, ouverte par **+ Widget**.

## 1. Un tableau de bord

![Un curseur pilote un cadran, un afficheur et un feu](images/tutorial-1.png)

1. Créez une présentation (**Ctrl+N**), puis ajoutez depuis la bibliothèque un **curseur** (*Commandes*), un **cadran à aiguille**, un **7 segments** et un **feu tricolore** (*Instruments*).
2. Sélectionnez le curseur : dans ses propriétés, donnez-lui le canal `vitesse`, un minimum de 0, un maximum de 160 et l'unité `km/h`.
3. Tirez un fil depuis la sortie du curseur jusqu'au cadran, puis jusqu'à l'afficheur et au feu. Chacun prend le canal `vitesse`.
4. Sur le cadran et le feu, réglez **Alerte à partir de** 110 et **Alarme à partir de** 140 : l'arc se colore et le feu passe à l'orange puis au rouge.
5. Ajoutez un **interrupteur** et une **LED**, reliés par un fil : c'est le plus petit tableau de bord possible.

Présentez (**F5**) et bougez le curseur : tout suit. Pour garder les fils visibles devant le public, cochez **Fils pendant l'exposé** dans les propriétés de la présentation.

## 2. Une simulation sans code

![Un procédé simulé, un enregistreur et un journal d'alarmes](images/tutorial-2.png)

Les **blocs** calculent à chaque image et écrivent leur résultat dans un canal, comme une commande.

1. Ajoutez un bloc **Générateur** (*Blocs*) : sinus, période 10 s, amplitude 45, décalage 50, sortie `brut`.
2. Ajoutez un bloc **Lissage** : reliez `brut` à son entrée A, constante de temps 1,5 s, sortie `niveau`. C'est votre capteur.
3. Reliez `niveau` à un **enregistreur**, à une **cuve** et à un **journal d'alarmes**, avec une alerte à 75 et une alarme à 90.
4. Ajoutez un **bouton poussoir** et reliez-le à la deuxième entrée du journal : chaque appui acquitte les alarmes.

En présentation, le journal note chaque franchissement de seuil avec son heure ; le bouton le vide.

## 3. De la physique qu'on touche

![Un pendule dont la longueur vient d'un curseur, et une courbe déformée par un bouton](images/tutorial-3.png)

1. Ajoutez un curseur `longueur` de 0,2 à 3 m, puis un bloc **Pendule** : reliez `longueur` à son entrée L, angle de départ 40°, sortie `angle`.
2. Reliez `angle` à un instrument **Pendule**, qui le dessine, et à un enregistreur. Allongez le fil : la période grandit, comme le prévoit la formule.
3. Ajoutez un **bouton rotatif** `b` et un **Traceur de fonction** avec la formule `a * sin(b * x) * exp(-x^2 / 40)`. Reliez le curseur à son entrée a et le bouton rotatif à son entrée b.

Tournez le bouton : la courbe se resserre en direct. Le bloc **Ressort** et le bloc **Formule** s'utilisent de la même façon.

## 4. Des appareils réels

![Un capteur Zigbee, une prise Shelly et une carte Arduino](images/tutorial-4.png)

Chaque liaison ajoute des canaux qui viennent d'un vrai appareil, et chaque ligne peut aussi renvoyer un canal vers lui.

1. **Capteur Zigbee** : ajoutez **+ MQTT (domotique)** avec l'adresse de votre broker (Zigbee2MQTT ou Home Assistant). Une ligne lit le sujet `zigbee2mqtt/salon`, champ `temperature`, dans le canal `temperature` ; reliez-le à un thermomètre.
2. **Prise Shelly** : ajoutez **+ HTTP (Shelly, Tasmota)** avec l'adresse de la prise. Une ligne lit `apower` dans `puissance`, reliée à un **galvanomètre**. Une seconde ligne, en envoi, demande `/relay/0?turn={on}` : reliez-y un interrupteur et il commute la prise.
3. **Arduino** : ajoutez **+ Port série**, choisissez le port et la vitesse. Une carte qui imprime `t=21.5` remplit le canal `t` ; une ligne en envoi lui écrit `led=1` quand un interrupteur change.

À l'ouverture, Evisto demande l'autorisation avant de joindre le réseau : cliquez sur **Autoriser les connexions**. Le point de chaque carte passe au vert une fois l'appareil joint. **+ Modbus TCP** lit de la même façon les registres d'un automate ou d'un compteur.

## 5. Manettes et MIDI

![Une manette, un joystick à la souris et un clavier MIDI](images/tutorial-5.png)

1. Branchez une manette, puis ajoutez **+ Joystick / manette**. Ajoutez une ligne et cliquez sur son bouton **?**, puis bougez le stick : la ligne prend l'axe tout seul. Faites de même pour un bouton.
2. Reliez les deux axes à un **oscilloscope XY** : le point suit le stick.
3. Ajoutez **+ MIDI**, choisissez l'entrée de votre clavier et faites apprendre la molette de modulation avec **?** : elle pilote un **bargraphe** de 0 à 127.

Pas de manette sous la main ? La commande **Joystick** écrit les mêmes canaux à la souris.

## Pour aller plus loin

- Le [manuel](MANUAL.fr.md) décrit chaque widget, bloc et liaison.
- Le [tutoriel de scripts](SCRIPT-TUTORIAL.fr.md) montre comment lire et écrire les mêmes canaux en Python, avec `ui.shared`.
