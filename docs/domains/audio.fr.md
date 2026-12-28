# Audio et MIDI

- **Sources** : [Lecteur audio](#lecteur-audio), [Synthétiseur](#synthétiseur), [Buzzer](#buzzer), [Entrée audio](#entrée-audio)
- **Niveau et timbre** : [Amplificateur](#amplificateur), [Égaliseur](#égaliseur), [Filtre](#filtre)
- **Dynamique** : [Compresseur](#compresseur), [Noise gate](#noise-gate)
- **Saturation** : [Pédale disto](#pédale-disto), [Saturation](#saturation), [Réducteur de bits](#réducteur-de-bits), [Baffle](#baffle)
- **Temps et modulation** : [Écho](#écho), [Delay](#delay), [Réverbération](#réverbération), [Chorus](#chorus), [Trémolo](#trémolo), [Flanger](#flanger), [Auto-wah](#auto-wah)
- **Sorties** : [Enregistreur WAV](#enregistreur-wav), [Haut-parleur](#haut-parleur)
- **MIDI** : [Note vers MIDI](#note-vers-midi), [Moniteur MIDI](#moniteur-midi), [Transposition MIDI](#transposition-midi), [Filtre MIDI](#filtre-midi), [Quantification à la gamme](#quantification-à-la-gamme), [Arpégiateur](#arpégiateur), [Boîte à rythmes](#boîte-à-rythmes), [Horloge MIDI](#horloge-midi), [Lecteur MIDI](#lecteur-midi), [Enregistreur MIDI](#enregistreur-midi)

- Le son circule sur des bus son (port OUT vers port IN), les notes sur des bus MIDI nommés.
- Un bus MIDI est lu par un seul bloc : chaîner les blocs avec un bus différent entre chaque (`out=a`, puis `in=a`).
- Exemple complet : `samples/audio`.

## Chaîne audio

<img src="../images/domains/wiring_audio.png" alt="Chaîne audio" width="472">

Clavier (bus MIDI `keys`) → Synthétiseur → Pédale disto → Réverbération → Haut-parleur (source « entrée audio »). Chaque fil va d’un port OUT au port IN suivant.

## Chaîne MIDI

<img src="../images/domains/wiring_midi.png" alt="Chaîne MIDI" width="457">

Les blocs MIDI ne se relient pas par des fils : ils se suivent par le nom des bus. Clavier : bus sortant `notes` ; Arpégiateur : `in=notes out=arp` ; Quantification à la gamme : `in=arp out=mel` ; Synthétiseur : bus entrant `mel`.

## Sources

### Lecteur audio

<img src="../images/domains/audio_0.png" alt="Lecteur audio" width="184">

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

<img src="../images/domains/audio_1.png" alt="Synthétiseur" width="184">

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

<img src="../images/domains/audio_2.png" alt="Buzzer" width="184">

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

<img src="../images/domains/audio_11.png" alt="Entrée audio" width="184">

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

<img src="../images/domains/audio_3.png" alt="Amplificateur" width="184">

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

<img src="../images/domains/audio_9.png" alt="Égaliseur" width="184">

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

<img src="../images/domains/audio_12.png" alt="Filtre" width="184">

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

<img src="../images/domains/audio_13.png" alt="Compresseur" width="184">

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

<img src="../images/domains/audio_14.png" alt="Noise gate" width="184">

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

<img src="../images/domains/audio_4.png" alt="Pédale disto" width="184">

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

<img src="../images/domains/audio_20.png" alt="Saturation" width="184">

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

<img src="../images/domains/audio_18.png" alt="Réducteur de bits" width="184">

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

<img src="../images/domains/audio_19.png" alt="Baffle" width="184">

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

<img src="../images/domains/audio_5.png" alt="Écho" width="184">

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

<img src="../images/domains/audio_6.png" alt="Delay" width="184">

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

<img src="../images/domains/audio_7.png" alt="Réverbération" width="184">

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

<img src="../images/domains/audio_8.png" alt="Chorus" width="184">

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

<img src="../images/domains/audio_15.png" alt="Trémolo" width="184">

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

<img src="../images/domains/audio_16.png" alt="Flanger" width="184">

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

<img src="../images/domains/audio_17.png" alt="Auto-wah" width="184">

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

<img src="../images/domains/audio_10.png" alt="Enregistreur WAV" width="184">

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

<img src="../images/domains/speaker.png" alt="Haut-parleur" width="184">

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

<img src="../images/domains/block_midi_note.png" alt="Note vers MIDI" width="184">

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

<img src="../images/domains/block_midi_monitor.png" alt="Moniteur MIDI" width="184">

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

<img src="../images/domains/block_midi_transpose.png" alt="Transposition MIDI" width="184">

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

<img src="../images/domains/block_midi_filter.png" alt="Filtre MIDI" width="184">

Ne garde qu'une tessiture et un canal MIDI.

| Sortie | Rôle |
|---|---|
| NOTE, VEL, GATE | dernière note retenue |

**Propriétés**

- Paramètres : in=keys out=synth low=48 high=72 channel=0 (0 : tous)

**Exemple** : « high=59 » vers une basse, un second filtre pour la main droite.

### Quantification à la gamme

<img src="../images/domains/block_midi_scale.png" alt="Quantification à la gamme" width="184">

Ramène chaque note à la note de la gamme égale ou juste en dessous.

| Sortie | Rôle |
|---|---|
| NOTE, VEL, GATE | note sortie |

**Propriétés**

- Paramètres : in=keys out=synth scale=major|minor|penta root=0 (0 = do)

**Exemple** : « scale=penta root=9 » : la pentatonique.

### Arpégiateur

<img src="../images/domains/block_arpeggiator.png" alt="Arpégiateur" width="184">

Joue les notes tenues l'une après l'autre.

| Entrée | Rôle |
|---|---|
| RUN | marche (1 par défaut) |
| BEAT | temps de l’Horloge MIDI : joue « division » notes par temps, au lieu de « rate » |

| Sortie | Rôle |
|---|---|
| NOTE | note en cours |
| GATE | 1 pendant le jeu |

**Propriétés**

- Paramètres : in=keys out=synth rate=8 (notes/s) division=4 (notes/temps) pattern=up|down|updown octaves=1 à 4

**Exemple** : Tenir do-mi-sol, « pattern=updown octaves=2 ».

### Boîte à rythmes

<img src="../images/domains/block_drum_machine.png" alt="Boîte à rythmes" width="184">

Séquenceur de percussions en doubles croches (notes 36, 38, 42, canal 10).

| Entrée | Rôle |
|---|---|
| RUN | marche |
| BPM | tempo ; remplace le paramètre |
| BEAT | temps de l’Horloge MIDI : quatre pas par temps |

| Sortie | Rôle |
|---|---|
| STEP | pas 1 à 16 |

**Propriétés**

- Paramètres : out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x. (x frappe, . silence)

**Exemple** : Synthétiseur sur le bus « drums », onde aléatoire, « release=60 ».

### Horloge MIDI

<img src="../images/domains/block_midi_clock.png" alt="Horloge MIDI" width="184">

Tempo partagé : compte les temps tant que RUN = 1 et envoie l’horloge MIDI (start, 24 impulsions par temps, stop) sur un bus.

| Entrée | Rôle |
|---|---|
| RUN | marche ; à 0, BEAT vaut −1 |
| BPM | tempo ; remplace le paramètre |

| Sortie | Rôle |
|---|---|
| BEAT | temps écoulés, à relier aux entrées BEAT |
| BPM | tempo appliqué |

**Propriétés**

- Paramètres : tempo=120 out=clock

**Exemple** : BEAT → Boîte à rythmes et Arpégiateur : les deux restent en phase quand le tempo change.

### Lecteur MIDI

<img src="../images/domains/block_midi_player.png" alt="Lecteur MIDI" width="184">

Joue un fichier MIDI (.mid, format 0 ou 1, changements de tempo suivis). RUN le reprend au début.

| Entrée | Rôle |
|---|---|
| RUN | marche |
| BEAT | temps de l’Horloge MIDI : le morceau suit le tempo ; « bpm » : tempo d’origine du fichier |

| Sortie | Rôle |
|---|---|
| TIME | position (s) |
| ON | 1 tant qu'il reste des notes |

**Propriétés**

- Paramètres : file=assets/song.mid out=synth loop=0 bpm=120 (chemin dans le dossier de la présentation, sans espace)

**Exemple** : « loop=1 » : accompagnement en boucle.

### Enregistreur MIDI

<img src="../images/domains/block_midi_recorder.png" alt="Enregistreur MIDI" width="184">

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
