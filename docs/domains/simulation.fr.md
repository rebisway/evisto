# Simulation et logique

- **Signaux** : [Générateur](#générateur), [Seuil](#seuil), [Porte logique](#porte-logique), [Opération](#opération), [Minuterie](#minuterie), [Lissage](#lissage), [Intégrateur](#intégrateur), [Compteur](#compteur), [Régulateur PID](#régulateur-pid), [Formule](#formule), [Chronomètre](#chronomètre), [Oscillateur pendulaire](#oscillateur-pendulaire), [Ressort](#ressort), [Relais](#relais), [Saturation](#saturation), [Zone morte](#zone-morte), [Rampe](#rampe), [Dérivée](#dérivée), [Moyenne glissante](#moyenne-glissante), [Valeur extrême](#valeur-extrême), [Détecteur de front](#détecteur-de-front), [Anti-rebond](#anti-rebond), [Retard](#retard), [Valeur efficace](#valeur-efficace), [Échantillonneur-bloqueur](#échantillonneur-bloqueur), [Multiplexeur](#multiplexeur), [Interpolation](#interpolation), [Fenêtre glissante](#fenêtre-glissante), [Bruit](#bruit)
- **Tableaux et canaux** : [Tableau](#tableau), [Lecture de tableau](#lecture-de-tableau), [Conversion](#conversion), [Qualité de canal](#qualité-de-canal)
- **Logique combinatoire et séquentielle** : [Table de vérité](#table-de-vérité), [Bascule](#bascule), [Registre à décalage](#registre-à-décalage), [Compteur binaire](#compteur-binaire), [Additionneur](#additionneur), [Comparateur de mots](#comparateur-de-mots), [Registre](#registre), [RAM](#ram), [ROM](#rom), [UAL](#ual), [Codeur](#codeur), [Décodeur](#décodeur), [Regroupement en bus](#regroupement-en-bus), [Séparation d’un bus](#séparation-dun-bus), [Quartz](#quartz), [Compteur programmable](#compteur-programmable), [Machine à états](#machine-à-états), [Programmateur horaire](#programmateur-horaire), [Tampon trois états](#tampon-trois-états), [Bus partagé](#bus-partagé)
- **Automatismes et physique** : [Fonction de transfert](#fonction-de-transfert), [Enveloppe ADSR](#enveloppe-adsr), [Circuit électrique](#circuit-électrique), [Moteur à courant continu](#moteur-à-courant-continu), [Capteur](#capteur), [Grafcet](#grafcet), [Came](#came), [Crémaillère](#crémaillère), [Courroie](#courroie), [Totalisateur](#totalisateur), [Engrenage](#engrenage)

- Un niveau logique vaut 0 (nul) ou 1 (toute autre valeur).
- Une entrée sans canal prend la valeur saisie dans les propriétés.
- Exemple complet : `samples/logic`.

## Boucle d’asservissement

<img src="../images/domains/wiring_loop.png" alt="Boucle d’asservissement" width="477">

Curseur → SP du PID ; Q du PID → U de la fonction de transfert « 1 / 2 1 » ; sa sortie → Bruit (amplitude 1) → PV du PID. Un chronogramme suit la consigne, la commande et la mesure.

## Signaux

### Générateur

<img src="../images/domains/block_generator.png" alt="Générateur" width="184">

Onde périodique ou valeur aléatoire : sortie = décalage + amplitude × onde(−1 à 1). La valeur aléatoire change une fois par période.

| Entrée | Rôle |
|---|---|
| EN | 0 arrête le générateur ; sans canal : actif |

| Sortie | Rôle |
|---|---|
| Q | signal |

**Propriétés**

- Opération : sinus (défaut), carré, triangle, dent de scie, aléatoire
- Période (s) : 4 · Amplitude : 50 · Décalage : 50

**Exemple** : Sinus, période 2, amplitude 100, décalage 0 → Q oscille de −100 à 100.

### Seuil

<img src="../images/domains/block_compare.png" alt="Seuil" width="184">

Seuil à hystérésis : passe à 1 au-dessus de seuil + hystérésis/2, à 0 en dessous de seuil − hystérésis/2, garde sa valeur entre les deux.

| Entrée | Rôle |
|---|---|
| A | nombre comparé |

| Sortie | Rôle |
|---|---|
| Q | 0 ou 1 |

**Propriétés**

- Seuil : 50 · Hystérésis : 0

**Exemple** : Thermostat : seuil 20, hystérésis 2 → Q = 1 à partir de 21 °C, 0 sous 19 °C.

### Porte logique

<img src="../images/domains/block_logic.png" alt="Porte logique" width="184">

Porte logique ; toute valeur différente de 0 vaut 1.

| Entrée | Rôle |
|---|---|
| A, B | niveaux ; NON et BUF ne lisent que A |

| Sortie | Rôle |
|---|---|
| Q | résultat, 0 ou 1 |

**Propriétés**

- Opération : ET, OU, OU exclusif, NON, NON-ET, NON-OU, NON-OU exclusif, tampon

**Exemple** : ET avec A = porte fermée, B = bouton départ → Q commande le moteur.

### Opération

<img src="../images/domains/block_math.png" alt="Opération" width="184">

Opération entre deux nombres. La division par 0 donne 0.

| Entrée | Rôle |
|---|---|
| A, B | opérandes ; \|A\| ne lit que A |

| Sortie | Rôle |
|---|---|
| Q | résultat |

**Propriétés**

- Opération : A+B, A−B, A×B, A÷B, min, max, |A|

**Exemple** : A = tension, B = courant, A×B → puissance.

### Minuterie

<img src="../images/domains/block_timer.png" alt="Minuterie" width="184">

Temporisation d'un signal tout ou rien.

| Entrée | Rôle |
|---|---|
| A | signal de commande |

| Sortie | Rôle |
|---|---|
| Q | 0 ou 1 |

**Propriétés**

- Opération : retard à l'enclenchement (Q = 1 après A maintenu pendant la durée), impulsion (Q = 1 pendant la durée après un front montant), clignotant (Q alterne tant que A = 1)
- Durée (s) : 4

**Exemple** : Impulsion de 0,5 s sur un bouton → Q déclenche une seule action même si le bouton reste enfoncé.

### Lissage

<img src="../images/domains/block_smooth.png" alt="Lissage" width="184">

Filtre passe-bas du premier ordre.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | signal lissé |

**Propriétés**

- Constante de temps (s) : 4

**Exemple** : Capteur bruité → lissage 0,5 s → afficheur stable.

### Intégrateur

<img src="../images/domains/block_integrator.png" alt="Intégrateur" width="184">

Somme de A × gain au cours du temps, bornée.

| Entrée | Rôle |
|---|---|
| A | débit intégré |
| R | différent de 0 : remise à 0 |

| Sortie | Rôle |
|---|---|
| Q | cumul |

**Propriétés**

- Gain : 1 · Minimum : 0 · Maximum : 100

**Exemple** : A = débit d'une vanne (l/s), Q → niveau d'une cuve.

### Compteur

<img src="../images/domains/block_counter.png" alt="Compteur" width="184">

Compte les fronts montants de A.

| Entrée | Rôle |
|---|---|
| A | impulsions |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| Q | nombre |

**Exemple** : A = bouton poussoir, Q → afficheur 7 segments.

### Régulateur PID

<img src="../images/domains/block_pid.png" alt="Régulateur PID" width="184">

Régulateur PID de la mesure PV vers la consigne SP ; l'intégrale se fige quand la sortie est en butée.

| Entrée | Rôle |
|---|---|
| SP | consigne |
| PV | mesure |

| Sortie | Rôle |
|---|---|
| Q | commande |

**Propriétés**

- Kp : 1 · Ki : 0,2 · Kd : 0 · Minimum : 0 · Maximum : 100

**Exemple** : SP = curseur, PV = sortie d'une fonction de transfert « 1 / 2 1 », Q → entrée U de cette fonction.

### Formule

<img src="../images/domains/block_formula.png" alt="Formule" width="184">

Formule libre ; une formule illisible garde la dernière valeur.

| Entrée | Rôle |
|---|---|
| A, B, C | variables a, b, c |

| Sortie | Rôle |
|---|---|
| Q | résultat |

**Propriétés**

- Formule : a * b + c. Opérateurs + - * / % ^, comparaisons, && || !, cond ? x : y ; fonctions sin cos tan asin acos atan atan2 sqrt abs exp log log10 floor ceil round min max pow clamp sign ; constantes pi, e ; variables t (s), dt, out (sortie précédente)

**Exemple** : « out + (a - out) * dt / 2 » : filtre ; « a > 30 && !b » : condition.

### Chronomètre

<img src="../images/domains/block_stopwatch.png" alt="Chronomètre" width="184">

Chronomètre en secondes.

| Entrée | Rôle |
|---|---|
| A | marche |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| Q | secondes |

**Propriétés**

- Opération : tant que A = 1, ou départ/arrêt à chaque appui sur A

**Exemple** : A = contact moteur → Q = temps de marche.

### Oscillateur pendulaire

<img src="../images/domains/block_pendulum.png" alt="Oscillateur pendulaire" width="184">

Pendule amorti, lâché depuis l'angle de départ.

| Entrée | Rôle |
|---|---|
| L | longueur (m) |
| D | amortissement |
| R | front montant : relâche le pendule |

| Sortie | Rôle |
|---|---|
| Q | angle (degrés) |

**Propriétés**

- Angle de départ (°) : amplitude

**Exemple** : Q → instrument Pendule.

### Ressort

<img src="../images/domains/block_spring.png" alt="Ressort" width="184">

Masse sur un ressort avec amortissement.

| Entrée | Rôle |
|---|---|
| K | raideur (N/m) |
| M | masse (kg) |
| D | amortissement |

| Sortie | Rôle |
|---|---|
| Q | position |

**Propriétés**

- Position de départ : 50

**Exemple** : Q → instrument Ressort et masse ; comparer D = 0,2 et D = 2.

### Relais

<img src="../images/domains/block_relay.png" alt="Relais" width="184">

Laisse passer le signal selon la commande.

| Entrée | Rôle |
|---|---|
| Signal | nombre transmis |
| Commande | 0 ou 1 |

| Sortie | Rôle |
|---|---|
| Q | signal, ou 0 |

**Propriétés**

- Opération : normalement ouvert (passe si commande = 1) ou normalement fermé (passe si commande = 0)

**Exemple** : Signal = vitesse, Commande = arrêt d'urgence, normalement fermé.

### Saturation

<img src="../images/domains/block_saturation.png" alt="Saturation" width="184">

Borne la valeur.

| Entrée | Rôle |
|---|---|
| A | nombre |

| Sortie | Rôle |
|---|---|
| Q | A limité à [minimum, maximum] |

**Propriétés**

- Minimum : 0 · Maximum : 100

**Exemple** : Commande PID → saturation 0–24 → tension moteur.

### Zone morte

<img src="../images/domains/block_dead_zone.png" alt="Zone morte" width="184">

Zone morte autour de 0 : 0 si |A| ≤ largeur, sinon A rapproché de 0 de la largeur.

| Entrée | Rôle |
|---|---|
| A | nombre |

| Sortie | Rôle |
|---|---|
| Q | résultat |

**Propriétés**

- Largeur : 5

**Exemple** : Neutralise le jeu d'un joystick.

### Rampe

<img src="../images/domains/block_ramp.png" alt="Rampe" width="184">

La sortie rejoint A à pente limitée.

| Entrée | Rôle |
|---|---|
| A | cible |

| Sortie | Rôle |
|---|---|
| Q | valeur en rampe |

**Propriétés**

- Pente (par seconde) : 10

**Exemple** : A = bouton 0/100, pente 20 → démarrage en 5 s.

### Dérivée

<img src="../images/domains/block_derivative.png" alt="Dérivée" width="184">

Variation de A par seconde.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | pente |

**Exemple** : A = position → Q = vitesse.

### Moyenne glissante

<img src="../images/domains/block_average.png" alt="Moyenne glissante" width="184">

Moyenne de A sur les dernières secondes.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | moyenne |

**Propriétés**

- Période (s) : 1

**Exemple** : Moyenne sur 10 s d'une température.

### Valeur extrême

<img src="../images/domains/block_extremum.png" alt="Valeur extrême" width="184">

Plus grande ou plus petite valeur depuis le départ.

| Entrée | Rôle |
|---|---|
| A | signal |
| R | repart de la valeur actuelle |

| Sortie | Rôle |
|---|---|
| Q | extrême |

**Propriétés**

- Opération : maximum, minimum

**Exemple** : Pointe de vitesse d'un essai.

### Détecteur de front

<img src="../images/domains/block_edge.png" alt="Détecteur de front" width="184">

Impulsion d'un pas de calcul au changement de A.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | 1 pendant un pas |

**Propriétés**

- Opération : front montant, descendant, les deux

**Exemple** : Front montant d'un capteur → entrée d'un compteur.

### Anti-rebond

<img src="../images/domains/block_debounce.png" alt="Anti-rebond" width="184">

Recopie A quand il est resté inchangé pendant la durée.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | signal stabilisé |

**Propriétés**

- Période (s) : 0,05

**Exemple** : Contact qui rebondit → anti-rebond 0,05 s → compteur.

### Retard

<img src="../images/domains/block_delay.png" alt="Retard" width="184">

A tel qu'il était il y a la durée ; 0 avant.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | signal retardé |

**Propriétés**

- Période (s) : 1

**Exemple** : Retard de transport d'un convoyeur.

### Valeur efficace

<img src="../images/domains/block_rms.png" alt="Valeur efficace" width="184">

Valeur efficace de A sur la période.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | valeur efficace |

**Propriétés**

- Période (s) : 1

**Exemple** : Sinus d'amplitude 100, période 1 s → 70,7.

### Échantillonneur-bloqueur

<img src="../images/domains/block_sample_hold.png" alt="Échantillonneur-bloqueur" width="184">

Mémorise A au front montant de T.

| Entrée | Rôle |
|---|---|
| A | signal |
| T | prise d'échantillon |

| Sortie | Rôle |
|---|---|
| Q | valeur gardée |

**Exemple** : T = quartz 2 Hz → signal échantillonné.

### Multiplexeur

<img src="../images/domains/block_multiplexer.png" alt="Multiplexeur" width="184">

Choisit entre A et B.

| Entrée | Rôle |
|---|---|
| A, B | deux sources |
| S | 0 : A ; sinon B |

| Sortie | Rôle |
|---|---|
| Q | valeur choisie |

**Exemple** : S = commutateur manuel/auto, A = curseur, B = sortie PID.

### Interpolation

<img src="../images/domains/block_interpolation.png" alt="Interpolation" width="184">

Segments de droite entre des points x:y ; constante au-delà des extrémités.

| Entrée | Rôle |
|---|---|
| A | x |

| Sortie | Rôle |
|---|---|
| Q | y |

**Propriétés**

- Points : 0:0, 100:100

**Exemple** : « 0:0, 50:80, 100:100 » : courbe d'étalonnage d'un capteur.

### Fenêtre glissante

<img src="../images/domains/block_window.png" alt="Fenêtre glissante" width="184">

Extrême de A sur la période glissante.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | valeur |

**Propriétés**

- Opération : maximum, minimum, écart · Période (s) : 1

**Exemple** : Écart sur 5 s → amplitude d'une oscillation.

### Bruit

<img src="../images/domains/block_noise.png" alt="Bruit" width="184">

Ajoute un bruit tiré à chaque pas.

| Entrée | Rôle |
|---|---|
| A | signal |

| Sortie | Rôle |
|---|---|
| Q | signal bruité |

**Propriétés**

- Opération : uniforme (± amplitude) ou gaussien (amplitude = écart type) · Amplitude : 5

**Exemple** : Simule un capteur avant de tester un filtre.


## Tableaux et canaux

### Tableau

<img src="../images/domains/block_collect.png" alt="Tableau" width="184">

Construit un tableau : derniers échantillons de A, ou A, B, C côte à côte.

| Entrée | Rôle |
|---|---|
| A (B, C) | valeurs |

| Sortie | Rôle |
|---|---|
| Q | tableau |

**Propriétés**

- Opération : historique, ou regrouper · Période (s) : 0,1 · Longueur : 100 (1 à 1024)

**Exemple** : Historique → instrument Barres d'un tableau.

### Lecture de tableau

<img src="../images/domains/block_array.png" alt="Lecture de tableau" width="184">

Extrait un nombre d'un tableau.

| Entrée | Rôle |
|---|---|
| A | tableau |
| B | rang de l'élément, à partir de 0 |

| Sortie | Rôle |
|---|---|
| Q | nombre |

**Propriétés**

- Opération : élément, taille, somme, moyenne, minimum, maximum

**Exemple** : Moyenne du tableau produit par un bloc Tableau.

### Conversion

<img src="../images/domains/block_convert.png" alt="Conversion" width="184">

Conversion d'unité ou arrondi.

| Entrée | Rôle |
|---|---|
| A | valeur |

| Sortie | Rôle |
|---|---|
| Q | valeur convertie |

**Propriétés**

- Opération : °C↔°F, °C↔K, °↔rad, m/s↔km/h, bar↔psi, rapport↔dB, arrondi au pas · Pas : 1

**Exemple** : °C → °F : 100 donne 212.

### Qualité de canal

<img src="../images/domains/block_quality.png" alt="Qualité de canal" width="184">

Renseigne sur le canal branché en A.

| Entrée | Rôle |
|---|---|
| A | canal surveillé |

| Sortie | Rôle |
|---|---|
| Q | état, âge ou heure |

**Propriétés**

- Opération : état (0 valide, 1 ancien, 2 absent, 3 valeur forcée), âge (s), instant de la dernière écriture · Ancien après (s) : 5

**Exemple** : Q ≠ 0 → voyant « capteur muet ».


## Logique combinatoire et séquentielle

### Table de vérité

<img src="../images/domains/truth_table.png" alt="Table de vérité" width="184">

Table de vérité affichée pendant l'exposé ; la ligne active est surlignée.

| Entrée | Rôle |
|---|---|
| A, B, Cin… | 1 à 6 entrées binaires |

| Sortie | Rôle |
|---|---|
| S, Cout… | 1 à 8 sorties |

**Propriétés**

- Type : ET, OU, OU exclusif, NON, NON-ET, NON-OU, NON-OU exclusif, tampon, demi-additionneur, additionneur complet, multiplexeur, démultiplexeur, décodeur, table libre

**Exemple** : Additionneur complet : A=1, B=1, Cin=0 → S=0, Cout=1.

### Bascule

<img src="../images/domains/block_flip_flop.png" alt="Bascule" width="184">

Bascule RS, D, JK ou T ; D, JK et T changent au front montant de CLK. R est asynchrone et prioritaire.

| Entrée | Rôle |
|---|---|
| S, D, J/K, T | selon le type |
| CLK | horloge (sauf RS) |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| Q | état |
| Q̅ | complément |

**Propriétés**

- Opération : RS, D, JK, T

**Exemple** : T avec T = 1 et CLK = quartz 2 Hz → Q à 1 Hz.

### Registre à décalage

<img src="../images/domains/block_shift_register.png" alt="Registre à décalage" width="184">

Décale les bits vers le poids fort à chaque front de CLK ; D entre par le bit 0.

| Entrée | Rôle |
|---|---|
| D | bit entrant |
| CLK | horloge |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| N | valeur du registre |
| Q0…Qn | un canal par bit |

**Propriétés**

- Nombre de bits : 4 (1 à 16)

**Exemple** : Chenillard : Q0…Q3 → quatre LED.

### Compteur binaire

<img src="../images/domains/block_binary_counter.png" alt="Compteur binaire" width="184">

Compte les fronts de CLK tant que EN = 1, puis repart de 0.

| Entrée | Rôle |
|---|---|
| EN | validation (1 par défaut) |
| CLK | horloge |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| N | valeur |
| Q0…Qn | bits |

**Propriétés**

- Nombre de bits : 4

**Exemple** : CLK = bouton → N sur un afficheur.

### Additionneur

<img src="../images/domains/block_adder.png" alt="Additionneur" width="184">

Addition de deux mots non signés avec retenue.

| Entrée | Rôle |
|---|---|
| A, B | mots |
| CI | retenue entrante |

| Sortie | Rôle |
|---|---|
| S | somme |
| CO | retenue sortante |

**Propriétés**

- Bits des mots : 8 (1 à 32)

**Exemple** : 8 bits, A=200, B=100 → S=44, CO=1.

### Comparateur de mots

<img src="../images/domains/block_comparator.png" alt="Comparateur de mots" width="184">

Compare deux nombres, signe et fraction compris.

| Entrée | Rôle |
|---|---|
| A, B | nombres |

| Sortie | Rôle |
|---|---|
| GT, EQ, LT | A>B, A=B, A<B |

**Exemple** : GT → moteur avant, LT → moteur arrière.

### Registre

<img src="../images/domains/block_register.png" alt="Registre" width="184">

Mémorise D au front montant de CLK.

| Entrée | Rôle |
|---|---|
| D | mot |
| CLK | horloge |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| Q | mot mémorisé |

**Propriétés**

- Bits des mots : 8

**Exemple** : Figer la valeur d'un clavier à l'appui sur « valider ».

### RAM

<img src="../images/domains/block_ram.png" alt="RAM" width="184">

Mémoire de 256 mots ; écrit D à l'adresse ADR au front montant de WE.

| Entrée | Rôle |
|---|---|
| ADR | adresse |
| D | mot écrit |
| WE | écriture |

| Sortie | Rôle |
|---|---|
| Q | mot lu à ADR |

**Propriétés**

- Bits des mots : 8 · Contenu initial : « 1, 2, 0x0C »

**Exemple** : ADR = compteur, Q → LED.

### ROM

<img src="../images/domains/block_rom.png" alt="ROM" width="184">

Mémoire en lecture seule.

| Entrée | Rôle |
|---|---|
| ADR | adresse |

| Sortie | Rôle |
|---|---|
| Q | mot |

**Propriétés**

- Contenu initial · Bits des mots

**Exemple** : Contenu « 63, 6, 91, 79 » : segments des chiffres 0 à 3.

### UAL

<img src="../images/domains/block_alu.png" alt="UAL" width="184">

Unité arithmétique et logique ; OP : 0 A+B, 1 A−B, 2 ET, 3 OU, 4 XOR, 5 NON A, 6 A<<1, 7 A>>1.

| Entrée | Rôle |
|---|---|
| A, B | opérandes |
| OP | code 0 à 7 |

| Sortie | Rôle |
|---|---|
| Q | résultat |
| C | retenue, emprunt ou bit sorti |

**Propriétés**

- Bits des mots : 8

**Exemple** : OP = sélecteur à 8 positions.

### Codeur

<img src="../images/domains/block_encoder.png" alt="Codeur" width="184">

Donne le rang de l'entrée active la plus haute.

| Entrée | Rôle |
|---|---|
| I0…In | lignes |

| Sortie | Rôle |
|---|---|
| Q | rang |
| V | 1 si une entrée est active |

**Propriétés**

- Nombre de bits : nombre d'entrées

**Exemple** : Quatre boutons → numéro du bouton appuyé.

### Décodeur

<img src="../images/domains/block_decoder.png" alt="Décodeur" width="184">

Met à 1 la sortie de rang A.

| Entrée | Rôle |
|---|---|
| A | rang |
| EN | validation (1 par défaut) |

| Sortie | Rôle |
|---|---|
| N | mot des sorties |
| Q0…Qn | une ligne par rang |

**Propriétés**

- Nombre de bits : nombre de sorties

**Exemple** : A = compteur 0–3 → un voyant à la fois.

### Regroupement en bus

<img src="../images/domains/block_bus_merge.png" alt="Regroupement en bus" width="184">

Assemble des bits en un mot, I0 poids faible.

| Entrée | Rôle |
|---|---|
| I0…In | bits |

| Sortie | Rôle |
|---|---|
| Q | mot |

**Propriétés**

- Nombre de bits

**Exemple** : Quatre interrupteurs → nombre 0 à 15.

### Séparation d’un bus

<img src="../images/domains/block_bus_split.png" alt="Séparation d’un bus" width="184">

Découpe un mot en bits.

| Entrée | Rôle |
|---|---|
| A | mot |

| Sortie | Rôle |
|---|---|
| N | mot |
| Q0…Qn | bits |

**Propriétés**

- Nombre de bits

**Exemple** : Mot d'une ROM → sept segments.

### Quartz

<img src="../images/domains/block_quartz.png" alt="Quartz" width="184">

Horloge à fréquence fixe.

| Entrée | Rôle |
|---|---|
| EN | 0 arrête (1 par défaut) |

| Sortie | Rôle |
|---|---|
| Q | créneau 0/1 |

**Propriétés**

- Fréquence : 1 Hz (0 à 1000) · Rapport cyclique : 50 %

**Exemple** : Q → CLK d'un compteur.

### Compteur programmable

<img src="../images/domains/block_preset_counter.png" alt="Compteur programmable" width="184">

Compte de 0 à P, ou décompte de P à 0.

| Entrée | Rôle |
|---|---|
| CLK | horloge |
| LOAD | recharge la valeur de départ |
| P | présélection (10 par défaut) |

| Sortie | Rôle |
|---|---|
| Q | valeur |
| TC | 1 au terme |

**Propriétés**

- Opération : compter, décompter · Affichage : octal, décimal, hexadécimal · Bits des mots

**Exemple** : Décompte de 10, CLK = quartz 1 Hz → TC déclenche une alarme.

### Machine à états

<img src="../images/domains/block_state_machine.png" alt="Machine à états" width="184">

Automate à un seul état actif ; une transition au plus par pas. Une transition s'écrit « depuis>vers:condition », avec A, B, C, !A et une durée « 3s ».

| Entrée | Rôle |
|---|---|
| A, B, C | conditions |
| R | retour à l'état 0 |

| Sortie | Rôle |
|---|---|
| Q | numéro de l'état |

**Propriétés**

- Transitions : « 0>1:A, 1>2:3s, 2>0:!B »

**Exemple** : Feu : « 0>1:5s, 1>2:1s, 2>0:5s » → indicateur à positions.

### Programmateur horaire

<img src="../images/domains/block_schedule.png" alt="Programmateur horaire" width="184">

Sortie à 1 pendant les plages horaires de l'ordinateur.

| Entrée | Rôle |
|---|---|
| EN | validation |

| Sortie | Rôle |
|---|---|
| Q | 0 ou 1 |

**Propriétés**

- Plages horaires : « 08:00-12:00, 22:00-06:00 » (une plage peut passer minuit)

**Exemple** : Éclairage d'une vitrine.

### Tampon trois états

<img src="../images/domains/block_tristate.png" alt="Tampon trois états" width="184">

Porte à trois états : transmet A quand EN = 1, haute impédance (Z) sinon.

| Entrée | Rôle |
|---|---|
| A | niveau |
| EN | validation |

| Sortie | Rôle |
|---|---|
| Y | 0, 1 ou Z |

**Exemple** : Deux portes sur un même Bus partagé, activées à tour de rôle.

### Bus partagé

<img src="../images/domains/block_bus_resolve.png" alt="Bus partagé" width="184">

Résout jusqu'à quatre sorties reliées : un niveau imposé, Z si aucune, X si conflit.

| Entrée | Rôle |
|---|---|
| A, B, C, D | sorties à trois états |

| Sortie | Rôle |
|---|---|
| Y | 0, 1, Z ou X |

**Exemple** : A=1, B=Z → 1 ; A=1, B=0 → X.


## Automatismes et physique

### Fonction de transfert

<img src="../images/domains/block_transfer.png" alt="Fonction de transfert" width="184">

Fonction de transfert N(s)/D(s), ordre 4 au plus.

| Entrée | Rôle |
|---|---|
| U | entrée |

| Sortie | Rôle |
|---|---|
| Q | réponse |

**Propriétés**

- Coefficients : numérateur / dénominateur, puissances de s décroissantes. « 1 / 1 1 » premier ordre ; « 1 / 1 0.4 1 » second ordre peu amorti ; « 1 / 1 0 » intégrateur

**Exemple** : Échelon par un interrupteur → Q sur un Enregistreur.

### Enveloppe ADSR

<img src="../images/domains/block_envelope.png" alt="Enveloppe ADSR" width="184">

Enveloppe attaque, déclin, maintien, relâchement, de 0 à 1.

| Entrée | Rôle |
|---|---|
| GATE | 1 : note tenue |

| Sortie | Rôle |
|---|---|
| Q | niveau 0 à 1 |

**Propriétés**

- Enveloppe : « 0.1 0.2 0.7 0.5 » (s, s, niveau, s)

**Exemple** : Q × 100 → volume d'un buzzer.

### Circuit électrique

<img src="../images/domains/block_circuit.png" alt="Circuit électrique" width="184">

Simule un circuit électrique décrit élément par élément : « nom nœud nœud valeur », séparés par « ; ». Nœud 0 = masse. Lettres : R, C, L, V (source de tension), I (de courant), D (diode), S (interrupteur). Valeurs avec p n u m k M, entrée A/B/C/S, ou « sin fréquence amplitude ».

| Entrée | Rôle |
|---|---|
| A, B, C | valeurs de sources ou de composants |
| S | commande des interrupteurs |

| Sortie | Rôle |
|---|---|
| V1…V4 | tension des nœuds 1 à 4 |

**Propriétés**

- Paramètres : V1 1 0 A; R1 1 2 1k; C1 2 0 1000u

**Exemple** : Charge RC : A = 5 → V2 monte vers 5 avec τ = 1 s. Redresseur : « V1 1 0 sin 1 5; D1 1 2; R1 2 0 1k ».

### Moteur à courant continu

<img src="../images/domains/block_motor.png" alt="Moteur à courant continu" width="184">

Moteur à courant continu.

| Entrée | Rôle |
|---|---|
| U | tension (V) |
| LOAD | couple résistant (N·m) |

| Sortie | Rôle |
|---|---|
| W | vitesse (rad/s) |
| I | courant (A) |
| ANG | angle (°) |

**Propriétés**

- Paramètres : R=1 L=0.01 k=0.05 J=0.001 f=0.0001 (résistance, inductance, constante, inertie, frottement)

**Exemple** : U = 12 → W ≈ 230 rad/s ; augmenter LOAD fait chuter W et monter I.

### Capteur

<img src="../images/domains/block_sensor.png" alt="Capteur" width="184">

Capteur imparfait : retard, bruit, quantification, bornes.

| Entrée | Rôle |
|---|---|
| X | grandeur vraie |

| Sortie | Rôle |
|---|---|
| Y | mesure |

**Propriétés**

- Paramètres : noise=0 step=0 delay=0 min=-1000 max=1000

**Exemple** : « noise=2 step=0.5 delay=0.3 » devant un PID.

### Grafcet

<img src="../images/domains/block_grafcet.png" alt="Grafcet" width="184">

Grafcet à étapes simultanées. Transition « étapes>étapes:réceptivité » ; « + » réunit des étapes, !A nie, « 2s » impose une durée. Étape 0 initiale.

| Entrée | Rôle |
|---|---|
| A, B, C | réceptivités |
| R | retour à l'étape 0 |

| Sortie | Rôle |
|---|---|
| M | code des étapes actives (bit n = étape n) |
| X0…X3 | étapes 0 à 3 |

**Propriétés**

- Paramètres : 0>1:A, 1>2+3:B, 2+3>0:C

**Exemple** : A = départ, X2 → pompe, X3 → agitateur.

### Came

<img src="../images/domains/block_cam.png" alt="Came" width="184">

Came : montée, palier haut, descente, repos, loi sinusoïdale.

| Entrée | Rôle |
|---|---|
| ANG | angle (°) |

| Sortie | Rôle |
|---|---|
| H | levée |

**Propriétés**

- Paramètres : lift=20 rise=120 dwell=60 fall=120

**Exemple** : ANG = sortie ANG d'un moteur, H → Bargraphe.

### Crémaillère

<img src="../images/domains/block_rack.png" alt="Crémaillère" width="184">

Pignon et crémaillère : position = angle cumulé (rad) × rayon, bornée.

| Entrée | Rôle |
|---|---|
| ANG | angle du pignon (°) |

| Sortie | Rôle |
|---|---|
| X | position |

**Propriétés**

- Paramètres : radius=10 min=-1000 max=1000

**Exemple** : Moteur → crémaillère « max=200 » : chariot à fin de course.

### Courroie

<img src="../images/domains/block_belt.png" alt="Courroie" width="184">

Transmission par courroie.

| Entrée | Rôle |
|---|---|
| ANG | angle de la poulie menante (°) |

| Sortie | Rôle |
|---|---|
| ANG2 | angle de la poulie menée |
| RATIO | d1/d2 |

**Propriétés**

- Paramètres : d1=40 d2=80 (diamètres)

**Exemple** : Moteur → courroie → came : deux fois plus lente.

### Totalisateur

<img src="../images/domains/block_totalizer.png" alt="Totalisateur" width="184">

Intègre X et compte la marche.

| Entrée | Rôle |
|---|---|
| X | débit ou puissance ; ≠ 0 = en marche |
| R | remise à 0 |

| Sortie | Rôle |
|---|---|
| SUM | cumul de X (unité de temps : per secondes) |
| HOURS | heures de marche |
| STARTS | démarrages |

**Propriétés**

- Paramètres : per=3600

**Exemple** : X = puissance en kW → SUM en kWh.

### Engrenage

<img src="../images/domains/gear.png" alt="Engrenage" width="184">

Roue dentée qui tourne seule ou engrène avec une autre : sens inverse, rapport des dents.

| Entrée | Rôle |
|---|---|
| Canal vitesse | tours par minute |
| Engrènement | sortie de la roue menante |

| Sortie | Rôle |
|---|---|
| Angle | degrés |

**Propriétés**

- Dents : 20 · Angle de pression : 20° · Vitesse : 10 tr/min · Rayons, moyeu, couleurs

**Exemple** : Roue de 20 dents à 10 tr/min menant une roue de 40 dents → 5 tr/min.
