# Audio et MIDI

Des briques à câbler : une source, des effets, une sortie pour le son ; des blocs MIDI pour les notes.

## Chaîne audio

Reliez la sortie son d'une source (lecteur, synthétiseur, entrée) à l'entrée d'un effet, puis d'effet en effet jusqu'à la sortie générale. Le réglage **Mélange** dose le son traité et le son d'origine. La dernière diapo de l'exemple « audio » enchaîne les huit effets ci-dessous.

| Effet | Rôle | Réglages |
|---|---|---|
| Filtre | passe-bas, passe-haut, passe-bande, coupe-bande, crête | type, fréquence, résonance |
| Compresseur | réduit ce qui dépasse le seuil | seuil, taux |
| Noise gate | coupe sous le seuil | seuil, retombée |
| Trémolo | fait varier le volume | vitesse |
| Flanger | retard très court et mobile | vitesse, profondeur |
| Auto-wah | filtre qui suit le niveau joué | sensibilité, résonance |
| Réducteur de bits | son numérique rugueux | bits |
| Baffle | réponse d'un haut-parleur de guitare | mélange |

## Bus MIDI

Les notes circulent sur des bus nommés. Le paramètre `in` désigne le bus écouté, `out` le bus alimenté. Un bus est lu par un seul bloc : pour combiner des traitements, chaînez-les en nommant un bus entre chaque.

```
in=keys out=clean low=48 high=72
in=clean out=synth semitones=12
```

Un synthétiseur joue le bus indiqué dans son entrée MIDI.

## Blocs MIDI

| Bloc | Rôle | Paramètres |
|---|---|---|
| Note vers MIDI | envoie la note d'un canal, par exemple celle d'un piano à l'écran | `out` |
| Moniteur | donne la note, la vélocité et la présence d'une note | `in` |
| Transposition | décale les notes ; l'entrée `SEMI` ajoute un décalage | `semitones` |
| Filtre | garde une tessiture et un canal (0 : tous) | `low`, `high`, `channel` |
| Gamme | ramène chaque note dans la gamme | `scale` (`major`, `minor`, `penta`), `root` (0 = do) |
| Arpégiateur | joue les notes tenues l'une après l'autre | `rate` (notes par seconde), `pattern` (`up`, `down`, `updown`), `octaves` |
| Boîte à rythmes | 16 pas sur les percussions | `tempo`, `kick`, `snare`, `hat` |

Dans un motif de la boîte à rythmes, `x` frappe et `.` laisse un silence :

```
out=drums tempo=120 kick=x...x...x...x... snare=....x.......x... hat=x.x.x.x.x.x.x.x.
```

L'entrée `RUN` démarre et arrête ; l'entrée `BPM` remplace le tempo.
