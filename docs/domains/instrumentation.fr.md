# Instrumentation et données

- **Instruments** : [Cadran à aiguille](#cadran-à-aiguille), [Afficheur numérique](#afficheur-numérique), [Thermomètre](#thermomètre), [Bargraphe](#bargraphe), [Jauge circulaire](#jauge-circulaire), [LED](#led), [Multimètre](#multimètre), [Galvanomètre](#galvanomètre), [Cuve](#cuve), [Enregistreur](#enregistreur), [Boussole](#boussole), [Vumètre](#vumètre), [7 segments](#7-segments), [Oscilloscope XY](#oscilloscope-xy), [Feu tricolore](#feu-tricolore), [Tuyau](#tuyau), [Pompe](#pompe), [Vanne](#vanne), [Journal d'alarmes](#journal-dalarmes), [Traceur de fonction](#traceur-de-fonction), [Pendule](#pendule), [Ressort et masse](#ressort-et-masse), [Afficheur formaté](#afficheur-formaté), [Indicateur à positions](#indicateur-à-positions), [Table temps réel](#table-temps-réel), [Analyseur audio](#analyseur-audio), [Barres d'un tableau](#barres-dun-tableau), [Oscilloscope audio](#oscilloscope-audio), [Spectrogramme](#spectrogramme), [Fichier](#fichier), [Chronogramme](#chronogramme), [Indicateur clé](#indicateur-clé), [Carte d’alarmes](#carte-dalarmes), [Horizon artificiel](#horizon-artificiel), [Équation](#équation), [Calendrier](#calendrier)
- **Commandes** : [Interrupteur](#interrupteur), [Bouton poussoir](#bouton-poussoir), [Curseur](#curseur), [Bouton rotatif](#bouton-rotatif), [Sélecteur](#sélecteur), [Pas à pas (− +)](#pas-à-pas--), [Rangée de boutons](#rangée-de-boutons), [Arrêt d'urgence](#arrêt-durgence), [Interrupteur à levier](#interrupteur-à-levier), [Joystick](#joystick), [Pavé numérique](#pavé-numérique), [Clavier de piano](#clavier-de-piano), [Table de mixage](#table-de-mixage), [Plage](#plage)

- Propriétés communes aux instruments : libellé, unité, minimum, maximum, « Multiplier par » puis « Puis ajouter », décimales, valeur fixe, alerte, alarme, couleurs.
- Exemples : `samples/instruments`, `samples/data`.

## Instruments

### Cadran à aiguille

<img src="../images/domains/instrument_dial.png" alt="Cadran à aiguille" width="184">

Aiguille sur une échelle minimum–maximum.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Zones orange et rouge : alerte, alarme

**Exemple** : 0–220, alerte 130, alarme 180 : compte-tours.

### Afficheur numérique

<img src="../images/domains/instrument_digital.png" alt="Afficheur numérique" width="184">

Valeur en chiffres.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Décimales · Unité

**Exemple** : Unité « °C », 1 décimale.

### Thermomètre

<img src="../images/domains/instrument_thermometer.png" alt="Thermomètre" width="184">

Colonne verticale graduée.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum · Alerte · Alarme

**Exemple** : −20 à 50 °C.

### Bargraphe

<img src="../images/domains/instrument_bar.png" alt="Bargraphe" width="184">

Barre horizontale.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum · Zones

**Exemple** : Charge d’une batterie 0–100 %.

### Jauge circulaire

<img src="../images/domains/instrument_ring.png" alt="Jauge circulaire" width="184">

Arc qui se remplit, valeur au centre.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum · Unité

**Exemple** : Avancement d’une tâche.

### LED

<img src="../images/domains/instrument_led.png" alt="LED" width="184">

Voyant allumé au-dessus du seuil.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Allumée au-dessus de : 0,5 · Couleur allumée

**Exemple** : Sortie d’une porte logique.

### Multimètre

<img src="../images/domains/instrument_meter.png" alt="Multimètre" width="184">

Afficheur de multimètre avec barregraphe.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum · Unité · Décimales

**Exemple** : Tension V2 d’un bloc Circuit.

### Galvanomètre

<img src="../images/domains/instrument_panel.png" alt="Galvanomètre" width="184">

Galvanomètre à aiguille.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Courant I d’un moteur.

### Cuve

<img src="../images/domains/instrument_tank.png" alt="Cuve" width="184">

Cuve au niveau animé.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum · Alerte · Alarme (une alarme sous l’alerte surveille le niveau bas)

**Exemple** : Alerte 30, alarme 10.

### Enregistreur

<img src="../images/domains/instrument_trend.png" alt="Enregistreur" width="184">

Courbe des 30 dernières secondes.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Réponse d’une fonction de transfert.

### Boussole

<img src="../images/domains/instrument_compass.png" alt="Boussole" width="184">

Aiguille de boussole ; minimum à maximum = un tour.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum : 0 · Maximum : 360

**Exemple** : Cap d’un mobile.

### Vumètre

<img src="../images/domains/instrument_vu.png" alt="Vumètre" width="184">

Segments allumés en proportion.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Sortie d’un bloc Valeur efficace.

### 7 segments

<img src="../images/domains/instrument_segments.png" alt="7 segments" width="184">

Chiffres à sept segments.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Décimales

**Exemple** : Sortie d’un Compteur programmable.

### Oscilloscope XY

<img src="../images/domains/instrument_xy.png" alt="Oscilloscope XY" width="184">

Point ou trace d’un canal en fonction d’un autre.

| Entrée | Rôle |
|---|---|
| Canal X, Canal Y | abscisse, ordonnée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Deux générateurs sinus → figure de Lissajous.

### Feu tricolore

<img src="../images/domains/instrument_light.png" alt="Feu tricolore" width="184">

Feu tricolore : selon les zones d’alerte et d’alarme, sinon 0 vert, 1 orange, 2 rouge.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Alerte · Alarme

**Exemple** : Canal d’une Machine à états.

### Tuyau

<img src="../images/domains/instrument_pipe.png" alt="Tuyau" width="184">

Écoulement animé ; sens inverse sous 0.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Maximum : débit le plus rapide

**Exemple** : Débit d’une vanne.

### Pompe

<img src="../images/domains/instrument_pump.png" alt="Pompe" width="184">

Roue qui tourne selon la valeur.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Maximum

**Exemple** : Sortie d’un relais.

### Vanne

<img src="../images/domains/instrument_valve.png" alt="Vanne" width="184">

Vanne ouverte de minimum à maximum.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Commande d’un PID.

### Journal d'alarmes

<img src="../images/domains/instrument_alarms.png" alt="Journal d'alarmes" width="184">

Journal des entrées en zone d’alerte et d’alarme.

| Entrée | Rôle |
|---|---|
| Canal, Acquittement | valeur surveillée ; > 0,5 acquitte |

**Propriétés**

- Alerte · Alarme · Libellé

**Exemple** : Acquittement = bouton poussoir.

### Traceur de fonction

<img src="../images/domains/instrument_plot.png" alt="Traceur de fonction" width="184">

Courbe d’une formule y(x).

| Entrée | Rôle |
|---|---|
| Canal a, Canal b | paramètres de la formule |

**Propriétés**

- y = formule de x, a, b, t · x de / à · Minimum · Maximum

**Exemple** : « a * sin(b * x) » avec a et b sur des curseurs.

### Pendule

<img src="../images/domains/instrument_pendulum.png" alt="Pendule" width="184">

Dessin d’un pendule à l’angle reçu.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Couleurs · Libellé

**Exemple** : Sortie de l’Oscillateur pendulaire.

### Ressort et masse

<img src="../images/domains/instrument_spring.png" alt="Ressort et masse" width="184">

Masse au bout d’un ressort à la position reçue.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Minimum · Maximum

**Exemple** : Sortie du bloc Ressort.

### Afficheur formaté

<img src="../images/domains/instrument_formatted.png" alt="Afficheur formaté" width="184">

Texte formaté autour de la valeur.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Format : {} valeur, {x} hexadécimal, {b} binaire, {t} secondes en heure

**Exemple** : « 0x{x} » pour une UAL ; « {t} » pour un chronomètre.

### Indicateur à positions

<img src="../images/domains/instrument_positions.png" alt="Indicateur à positions" width="184">

Cases nommées ; celle du rang reçu est allumée.

| Entrée | Rôle |
|---|---|
| Canal | valeur affichée |

**Propriétés**

- Positions : un nom par ligne

**Exemple** : Arrêt / Marche / Défaut sur une Machine à états.

### Table temps réel

<img src="../images/domains/instrument_table.png" alt="Table temps réel" width="184">

Liste de canaux et de leurs valeurs en direct.

| Entrée | Rôle |
|---|---|
| Canaux | un par ligne |

**Propriétés**

- Canaux

**Exemple** : Toutes les sorties d’un moteur.

### Analyseur audio

<img src="../images/domains/instrument_analyzer.png" alt="Analyseur audio" width="184">

Niveaux crête et efficace d’un bus son, témoin de saturation.

| Entrée | Rôle |
|---|---|
| Bus son | OUT d’une brique audio |

**Propriétés**

- Bus son

**Exemple** : Après un compresseur.

### Barres d'un tableau

<img src="../images/domains/instrument_vector.png" alt="Barres d'un tableau" width="184">

Un tableau en barres.

| Entrée | Rôle |
|---|---|
| Canal | tableau |

**Propriétés**

- Minimum · Maximum

**Exemple** : Sortie d’un bloc Tableau.

### Oscilloscope audio

<img src="../images/domains/instrument_scope.png" alt="Oscilloscope audio" width="184">

Forme d’onde d’un bus son.

| Entrée | Rôle |
|---|---|
| Bus son | OUT d’une brique audio |

**Propriétés**

- Bus son

**Exemple** : Comparer avant et après une saturation.

### Spectrogramme

<img src="../images/domains/instrument_spectrogram.png" alt="Spectrogramme" width="184">

Spectre d’un bus son au cours du temps.

| Entrée | Rôle |
|---|---|
| Bus son | OUT d’une brique audio |

**Propriétés**

- Bus son

**Exemple** : Voir un filtre balayer.

### Fichier

<img src="../images/domains/instrument_file.png" alt="Fichier" width="184">

Lit ou écrit un fichier du dossier de la présentation (.txt, .log, .csv, .json).

| Entrée | Rôle |
|---|---|
| Canal, Ajouter une ligne quand | texte lu ou écrit ; déclencheur du journal |

**Propriétés**

- Usage : texte, journal, JSON lu, JSON écrit · Fichier · clé=canal · Autoriser l’écriture

**Exemple** : Journal : une ligne à chaque front d’un capteur.

### Chronogramme

<img src="../images/domains/instrument_chronogram.png" alt="Chronogramme" width="184">

Traces superposées de plusieurs canaux au cours du temps.

| Entrée | Rôle |
|---|---|
| Canaux | un par ligne |

**Propriétés**

- Canaux

**Exemple** : CLK, Q0, Q1 d’un compteur.

### Indicateur clé

<img src="../images/domains/instrument_kpi.png" alt="Indicateur clé" width="184">

Chiffre clé, écart à l’objectif, courbe récente.

| Entrée | Rôle |
|---|---|
| Canal, Canal objectif | valeur ; cible |

**Propriétés**

- Objectif (sans canal) · Unité · Décimales

**Exemple** : Ventes du jour contre objectif.

### Carte d’alarmes

<img src="../images/domains/instrument_alarm_map.png" alt="Carte d’alarmes" width="184">

Une tuile par canal : verte, orange ou rouge selon les seuils ; sans seuil, rouge si ≠ 0 ; « ? » sans valeur.

| Entrée | Rôle |
|---|---|
| Canaux | un par ligne |

**Propriétés**

- Canaux · Alerte · Alarme · Libellé

**Exemple** : pompe1, pompe2, cuve, alarme 90.

### Horizon artificiel

<img src="../images/domains/instrument_horizon.png" alt="Horizon artificiel" width="184">

Horizon artificiel.

| Entrée | Rôle |
|---|---|
| Canal, Canal du roulis | assiette et roulis en degrés (±30° d’assiette au bord) |

**Propriétés**

- Libellé

**Exemple** : Deux curseurs −30…30 et −60…60.

### Équation

<img src="../images/domains/instrument_equation.png" alt="Équation" width="184">

Formule écrite comme en LaTeX.

**Propriétés**

- Formule : \frac{a}{b}, \sqrt{x}, x^2, a_n, lettres grecques (\alpha \pi \Omega), \sum \int \infty \le \ge \pm \to \cdot \times

**Exemple** : x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}

### Calendrier

<img src="../images/domains/instrument_calendar.png" alt="Calendrier" width="184">

Mois en cours, aujourd’hui entouré, jours marqués et leur texte.

**Propriétés**

- Jours marqués : « 2026-12-31 Texte », un par ligne · Libellé

**Exemple** : 2026-12-31 Nouvel an


## Commandes

### Interrupteur

<img src="../images/domains/control_switch.png" alt="Interrupteur" width="184">

Interrupteur.

| Sortie | Rôle |
|---|---|
| Canal | 0 ou 1 |

**Propriétés**

- Valeur au départ

**Exemple** : EN d’un générateur.

### Bouton poussoir

<img src="../images/domains/control_button.png" alt="Bouton poussoir" width="184">

Bouton poussoir.

| Sortie | Rôle |
|---|---|
| Canal | 1 tant qu’il est enfoncé |

**Propriétés**

- Reste enfoncé

**Exemple** : Horloge manuelle d’un compteur.

### Curseur

<img src="../images/domains/control_slider.png" alt="Curseur" width="184">

Curseur.

| Sortie | Rôle |
|---|---|
| Canal | nombre entre minimum et maximum |

**Propriétés**

- Minimum · Maximum · Pas · Logarithmique · Décimales · Unité

**Exemple** : Consigne d’un PID.

### Bouton rotatif

<img src="../images/domains/control_knob.png" alt="Bouton rotatif" width="184">

Bouton rotatif.

| Sortie | Rôle |
|---|---|
| Canal | nombre |

**Propriétés**

- Comme le curseur

**Exemple** : Fréquence d’un filtre, logarithmique.

### Sélecteur

<img src="../images/domains/control_selector.png" alt="Sélecteur" width="184">

Sélecteur rotatif à positions.

| Sortie | Rôle |
|---|---|
| Canal | rang de la position, depuis 0 |

**Propriétés**

- Positions : un nom par ligne

**Exemple** : OP d’une UAL.

### Pas à pas (− +)

<img src="../images/domains/control_stepper.png" alt="Pas à pas (− +)" width="184">

Boutons − et +.

| Sortie | Rôle |
|---|---|
| Canal | nombre |

**Propriétés**

- Minimum · Maximum · Pas

**Exemple** : Préselection d’un compteur.

### Rangée de boutons

<img src="../images/domains/control_radio.png" alt="Rangée de boutons" width="184">

Rangée de boutons exclusifs.

| Sortie | Rôle |
|---|---|
| Canal | rang, depuis 0 |

**Propriétés**

- Positions

**Exemple** : Choix d’un mode.

### Arrêt d'urgence

<img src="../images/domains/control_stop.png" alt="Arrêt d'urgence" width="184">

Arrêt d’urgence à verrouillage.

| Sortie | Rôle |
|---|---|
| Canal | 1 une fois enfoncé |

**Propriétés**

- Valeur au départ

**Exemple** : Commande d’un relais normalement fermé.

### Interrupteur à levier

<img src="../images/domains/control_lever.png" alt="Interrupteur à levier" width="184">

Interrupteur à levier.

| Sortie | Rôle |
|---|---|
| Canal | 0 ou 1 |

**Propriétés**

- Valeur au départ

**Exemple** : Marche / arrêt d’une machine.

### Joystick

<img src="../images/domains/control_joystick.png" alt="Joystick" width="184">

Deux axes.

| Sortie | Rôle |
|---|---|
| Canal X, Canal Y | position sur chaque axe |

**Propriétés**

- Minimum · Maximum

**Exemple** : Pilotage d’un oscilloscope XY.

### Pavé numérique

<img src="../images/domains/control_keypad.png" alt="Pavé numérique" width="184">

Pavé numérique.

| Sortie | Rôle |
|---|---|
| Canal | nombre validé par OK |

**Propriétés**

- Minimum · Maximum · Décimales

**Exemple** : Saisie d’un code.

### Clavier de piano

<img src="../images/domains/control_piano.png" alt="Clavier de piano" width="184">

Clavier de piano.

| Sortie | Rôle |
|---|---|
| Canal, bus MIDI sortant | numéro de la note (0 au repos) ; notes MIDI |

**Propriétés**

- Note la plus grave · la plus aiguë · bus MIDI entrant (allume les touches)

**Exemple** : Bus sortant « keys » → Synthétiseur.

### Table de mixage

<img src="../images/domains/control_mixer.png" alt="Table de mixage" width="184">

Table de mixage : un fader, un panoramique, muet et solo par tranche, plus un général.

| Sortie | Rôle |
|---|---|
| Canal, Sortie audio | valeur du général ; bus son mélangé |

**Propriétés**

- Tranches : un canal par ligne · Entrée audio par tranche

**Exemple** : Entrées : batterie et synthétiseur → haut-parleur.

### Plage

<img src="../images/domains/control_range.png" alt="Plage" width="184">

Curseur à deux poignées.

| Sortie | Rôle |
|---|---|
| Canal bas, Canal haut | les deux bornes |

**Propriétés**

- Minimum · Maximum · Pas

**Exemple** : Bornes d’un bloc Saturation.


## Données

### Widget Données

<img src="../images/domains/data.png" alt="Données" width="560">

Lit un CSV (fichier ou texte saisi) et le montre en tableau ou en graphique. Ordre des traitements : lecture, jointure, colonnes calculées, filtre, résumé.

**Propriétés**

- Fichier ou texte CSV ; séparateur, décimale, ligne de titres, ligne d’unités, types de colonnes (détectés par défaut) ; « suivre » relit le fichier modifié.
- Jointure : `fichier.csv on colonne`, ou `on colonne = autre` : ajoute les colonnes de ce fichier, une ligne par correspondance, cellules vides sans correspondance.
- Colonnes calculées : une `nom = formule` par ligne ; les colonnes s’appellent c1, c2… ou par leur titre.
- Filtre : une formule (`price * quantity > 100`), `colonne ~ texte` (contient) ou `colonne !~ texte`.
- Résumé : voir ci-dessous.
- Vue, colonne des abscisses, séries et couleurs, titres des axes, plage, grille, légende, valeurs, empilé, marqueurs.

| Vue | Colonnes attendues |
|---|---|
| Tableau | toutes, ou les séries choisies |
| Courbes, aires, barres, barres horizontales, nuage | abscisses + une ou plusieurs séries |
| Mixte | la dernière série en courbe, les autres en barres |
| Secteurs, anneau, histogramme, cascade, entonnoir, pavés | la première série |
| Bulles | hauteur puis taille |
| Boîtes, radar, carte de chaleur | plusieurs séries numériques |

**Résumé**

| Entrée | Résultat |
|---|---|
| `by region: sum sales, mean sales, count` | une ligne par région ; opérations `sum`, `mean`, `min`, `max`, `count` |
| `pivot region, year: sum sales` | une ligne par région, une colonne par année |

**Exemple** : texte `region;year;sales` puis les lignes, résumé `pivot year, region: sum sales`, vue barres : une barre par région et par année.
