# Audio et MIDI

- **Sources** : [Lecteur audio](#lecteur-audio), [Synthétiseur](#synthétiseur), [Buzzer](#buzzer), [Entrée audio](#entrée-audio)
- **Niveau et timbre** : [Amplificateur](#amplificateur), [Égaliseur](#égaliseur), [Filtre](#filtre)
- **Dynamique** : [Compresseur](#compresseur), [Noise gate](#noise-gate)
- **Saturation** : [Pédale disto](#pédale-disto), [Saturation](#saturation), [Réducteur de bits](#réducteur-de-bits), [Baffle](#baffle)
- **Temps et modulation** : [Écho](#écho), [Delay](#delay), [Réverbération](#réverbération), [Chorus](#chorus), [Trémolo](#trémolo), [Flanger](#flanger), [Auto-wah](#auto-wah)
- **Sorties** : [Enregistreur WAV](#enregistreur-wav), [Haut-parleur](#haut-parleur)
- **MIDI** : [Note vers MIDI](#note-vers-midi), [Moniteur MIDI](#moniteur-midi), [Transposition MIDI](#transposition-midi), [Filtre MIDI](#filtre-midi), [Quantification à la gamme](#quantification-à-la-gamme), [Arpégiateur](#arpégiateur), [Boîte à rythmes](#boîte-à-rythmes), [Lecteur MIDI](#lecteur-midi), [Enregistreur MIDI](#enregistreur-midi)

- Le son circule sur des bus son (port OUT vers port IN), les notes sur des bus MIDI nommés.
- Un bus MIDI est lu par un seul bloc : chaîner les blocs avec un bus différent entre chaque (`out=a`, puis `in=a`).
- Exemple complet : `samples/audio`.

## Sources

### Lecteur audio

![Lecteur audio](../images/domains/audio_0.png)

Joue un fichier son de la présentation.

| Entrée | Rôle |
|---|---|
| EN | front montant : lecture depuis le début ; avec la boucle, 0 arrête |
| VOL | volume 0 à 100 |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Fichier · Boucle · Vitesse de lecture 0,25 à 4 (canal possible) · Canal de position (0 à 100 %) · Volume : 35

**Exemple** : EN = bouton « jingle » → OUT vers la table de mixage.

### Synthétiseur

![Synthétiseur](../images/domains/audio_1.png)

Synthétiseur polyphonique (48 voix) joué par MIDI ; molette de hauteur et pédale de maintien prises en compte.

| Entrée | Rôle |
|---|---|
| MIDI | bus MIDI (piano, arpégiateur, fichier, périphérique) |
| EN | 0 : muet (1 par défaut) |
| VOL | volume |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Onde : sinus, carré, triangle, aléatoire, dent de scie
- Réglages du son : attack et release (ms, 5 et 80) ; fm (profondeur) et ratio (modulateur/note, 2) ; cutoff (Hz, 0 = sans filtre) et res (0,7) ; lfo (Hz, 5) ; vibrato (demi-tons) ; tremolo (0 à 1) ; sweep (octaves du filtre)

**Exemple** : Nappe : « attack=600 release=900 cutoff=1200 sweep=1 lfo=0.3 ». Cloche : « fm=4 ratio=3.5 release=1500 ». Basse : onde dent de scie, « cutoff=500 res=3 ».

### Buzzer

![Buzzer](../images/domains/audio_2.png)

Son continu à une fréquence.

| Entrée | Rôle |
|---|---|
| EN | 1 : sonne |
| Hz | fréquence 8 à 20000 (440) |
| VOL | volume |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Onde : sinus, carré, triangle, aléatoire, dent de scie

**Exemple** : EN = seuil d'alarme, Hz = 880.

### Entrée audio

![Entrée audio](../images/domains/audio_11.png)

Entrée d'une carte son (micro, instrument). Connexion demandée dans les propriétés.

| Entrée | Rôle |
|---|---|
| EN | écoute |
| VOL | volume |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Périphérique d'entrée · Voies : stéréo, gauche, droite, mono · Connecter l'entrée

**Exemple** : Guitare → disto → baffle → haut-parleur.


## Niveau et timbre

### Amplificateur

![Amplificateur](../images/domains/audio_3.png)

Gain en décibels.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| dB | −60 à +24 |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Gain : 0 dB

**Exemple** : dB = potentiomètre : volume général.

### Égaliseur

![Égaliseur](../images/domains/audio_9.png)

Égaliseur trois bandes (séparations à 250 Hz et 4 kHz).

| Entrée | Rôle |
|---|---|
| IN | bus son |
| LOW, MID, HIGH | −24 à +24 dB |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : LOW = +6 pour épaissir une voix fine.

### Filtre

![Filtre](../images/domains/audio_12.png)

Filtre résonant.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| Hz | fréquence (1000) |
| Q | résonance 0,1 à 20 (0,7) |
| MIX | part du son traité (100 %) |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Propriétés**

- Opération : passe-bas, passe-haut, passe-bande, coupe-bande, crête (+12 dB)

**Exemple** : Hz = sortie Q d'un générateur 200 à 3000 → balayage.


## Dynamique

### Compresseur

![Compresseur](../images/domains/audio_13.png)

Compresseur : au-delà du seuil, le niveau monte « taux » fois moins vite. Attaque 5 ms.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| THR | seuil −60 à 0 dB (−24) |
| RATIO | 1 à 20 (4) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Voix : seuil −20, taux 3.

### Noise gate

![Noise gate](../images/domains/audio_14.png)

Porte de bruit : coupe tant que le niveau reste sous le seuil.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| THR | seuil (−40 dB) |
| ms | retombée (80 ms) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Devant un micro : supprime le souffle entre les phrases.


## Saturation

### Pédale disto

![Pédale disto](../images/domains/audio_4.png)

Distorsion : écrêtage marqué.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| DRIVE | 0 à 60 dB (12) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Guitare rock : drive 30 puis Baffle.

### Saturation

![Saturation](../images/domains/audio_20.png)

Saturation douce et asymétrique (harmoniques paires), puis passe-bas.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| DRIVE | 1 à 20 (4) |
| TONE | coupure du passe-bas (6000 Hz) |
| MIX | part traitée (100 %) |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Basse chaude : drive 3, tonalité 3000.

### Réducteur de bits

![Réducteur de bits](../images/domains/audio_18.png)

Réduit le nombre de bits et la cadence.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| BITS | 1 à 16 (6) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : BITS = 4 : son de console ancienne.

### Baffle

![Baffle](../images/domains/audio_19.png)

Réponse d'un haut-parleur de guitare : coupe sous 90 Hz et au-dessus de 4,5 kHz, présence à 2,5 kHz.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| MIX | part traitée (100 %) |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Toujours après une distorsion.


## Temps et modulation

### Écho

![Écho](../images/domains/audio_5.png)

Écho à répétitions.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| ms | retard 1 à 2000 (250) |
| FB | réinjection 0 à 95 % (35) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : 375 ms, 45 % : écho rythmé à 120 bpm.

### Delay

![Delay](../images/domains/audio_6.png)

Retard simple, une répétition.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| ms | retard (250) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : 30 ms : doublage d'une voix.

### Réverbération

![Réverbération](../images/domains/audio_7.png)

Réverbération.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| DECAY | 0,1 à 10 s (1,5) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Salle : 1,2 s, mélange 25 %.

### Chorus

![Chorus](../images/domains/audio_8.png)

Chorus : copie retardée et modulée.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| RATE | 0,1 à 5 Hz (0,8) |
| DEPTH | 0 à 10 ms (4) |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : Guitare claire : 0,6 Hz, 5 ms.

### Trémolo

![Trémolo](../images/domains/audio_15.png)

Variation périodique du volume.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| RATE | Hz |
| MIX | profondeur |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : 5 Hz, mélange 60 %.

### Flanger

![Flanger](../images/domains/audio_16.png)

Retard de 1 à 9 ms balayé et réinjecté.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| RATE | vitesse du balayage (Hz) |
| DEPTH | amplitude 0 à 10 |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : 0,3 Hz, profondeur 7.

### Auto-wah

![Auto-wah](../images/domains/audio_17.png)

Passe-bande dont la fréquence (350 à 2850 Hz) suit le niveau joué.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| SENS | sensibilité au niveau (0 à 10) |
| Q | résonance |
| MIX | part traitée |

| Sortie | Rôle |
|---|---|
| OUT | bus son |

**Exemple** : SENS 6, Q 4 sur une basse.


## Sorties

### Enregistreur WAV

![Enregistreur WAV](../images/domains/audio_10.png)

Enregistre le bus dans un fichier WAV tant que REC = 1.

| Entrée | Rôle |
|---|---|
| IN | bus son |
| REC | enregistrement |

| Sortie | Rôle |
|---|---|
| OUT | bus son (passage) |

**Propriétés**

- Fichier WAV

**Exemple** : REC = interrupteur, placé en fin de chaîne.

### Haut-parleur

![Haut-parleur](../images/domains/speaker.png)

Sortie sur une enceinte ; joue aussi un fichier ou une note sans chaîne audio.

| Entrée | Rôle |
|---|---|
| IN, EN, Hz, VOL | selon la source |

| Sortie | Rôle |
|---|---|
| OUT | bus son (mode entrée audio) |

**Propriétés**

- Périphérique · Voies · Source : fichier, tonalité, note MIDI, entrée audio · Volume : 35

**Exemple** : Fin de chaîne : IN = OUT du dernier effet.


## MIDI

### Note vers MIDI

![Note vers MIDI](../images/domains/block_midi_note.png)

Envoie en MIDI la note d'un canal numérique, par exemple celle d'un piano à l'écran. 0 = silence.

| Entrée | Rôle |
|---|---|
| NOTE | numéro MIDI 0 à 127 |
| VEL | vélocité (100 sans canal) |

| Sortie | Rôle |
|---|---|
| N | note jouée |

**Propriétés**

- Paramètres : out=keys

**Exemple** : NOTE = canal du piano → « out=keys » → arpégiateur « in=keys ».

### Moniteur MIDI

![Moniteur MIDI](../images/domains/block_midi_monitor.png)

Lit un bus et affiche la dernière note.

| Sortie | Rôle |
|---|---|
| NOTE | numéro |
| VEL | vélocité |
| GATE | 1 tant qu'une note est tenue |

**Propriétés**

- Paramètres : in=keys

**Exemple** : GATE → LED, NOTE → afficheur.

### Transposition MIDI

![Transposition MIDI](../images/domains/block_midi_transpose.png)

Décale les notes.

| Entrée | Rôle |
|---|---|
| SEMI | demi-tons ajoutés au paramètre |

| Sortie | Rôle |
|---|---|
| NOTE, VEL, GATE | dernière note sortie |

**Propriétés**

- Paramètres : in=keys out=synth semitones=12

**Exemple** : « semitones=12 » : octave supérieure.

### Filtre MIDI

![Filtre MIDI](../images/domains/block_midi_filter.png)

Ne garde qu'une tessiture et un canal MIDI.

| Sortie | Rôle |
|---|---|
| NOTE, VEL, GATE | dernière note retenue |

**Propriétés**

- Paramètres : in=keys out=synth low=48 high=72 channel=0 (0 : tous)

**Exemple** : « high=59 » vers une basse, un second filtre pour la main droite.

### Quantification à la gamme

![Quantification à la gamme](../images/domains/block_midi_scale.png)

Ramène chaque note à la note de la gamme égale ou juste en dessous.

| Sortie | Rôle |
|---|---|
| NOTE, VEL, GATE | note sortie |

**Propriétés**

- Paramètres : in=keys out=synth scale=major|minor|penta root=0 (0 = do)

**Exemple** : « scale=penta root=9 » : la pentatonique.

### Arpégiateur

![Arpégiateur](../images/domains/block_arpeggiator.png)

Joue les notes tenues l'une après l'autre.

| Entrée | Rôle |
|---|---|
| RUN | marche (1 par défaut) |

| Sortie | Rôle |
|---|---|
| NOTE | note en cours |
| GATE | 1 pendant le jeu |

**Propriétés**

- Paramètres : in=keys out=synth rate=8 (notes/s) pattern=up|down|updown octaves=1 à 4

**Exemple** : Tenir do-mi-sol, « pattern=updown octaves=2 ».

### Boîte à rythmes

![Boîte à rythmes](../images/domains/block_drum_machine.png)

Séquenceur de percussions en doubles croches (notes 36, 38, 42, canal 10).

| Entrée | Rôle |
|---|---|
| RUN | marche |
| BPM | tempo ; remplace le paramètre |

| Sortie | Rôle |
|---|---|
| STEP | pas 1 à 16 |

**Propriétés**

- Paramètres : out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x. (x frappe, . silence)

**Exemple** : Synthétiseur sur le bus « drums », onde aléatoire, « release=60 ».

### Lecteur MIDI

![Lecteur MIDI](../images/domains/block_midi_player.png)

Joue un fichier MIDI (.mid, format 0 ou 1, changements de tempo suivis). RUN le reprend au début.

| Entrée | Rôle |
|---|---|
| RUN | marche |

| Sortie | Rôle |
|---|---|
| TIME | position (s) |
| ON | 1 tant qu'il reste des notes |

**Propriétés**

- Paramètres : file=assets/song.mid out=synth loop=0 (chemin dans le dossier de la présentation, sans espace)

**Exemple** : « loop=1 » : accompagnement en boucle.

### Enregistreur MIDI

![Enregistreur MIDI](../images/domains/block_midi_recorder.png)

Enregistre un bus tant que REC = 1 et écrit le fichier quand REC retombe.

| Entrée | Rôle |
|---|---|
| REC | enregistrement |

| Sortie | Rôle |
|---|---|
| COUNT | notes enregistrées |

**Propriétés**

- Paramètres : in=keys out=synth file=assets/take.mid (out : écoute pendant la prise)

**Exemple** : Enregistrer, puis rejouer avec le Lecteur MIDI sur le même fichier.
