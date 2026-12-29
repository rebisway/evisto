# Le format des fichiers d'Evisto

*[English version](FORMAT.en.md)*

Une présentation Evisto est un dossier. On la garde soit comme ce dossier, soit rangée dans un seul fichier `.evo`, qui est une archive zip ordinaire (sans chiffrement ni zip64) au même contenu : `presentation.json` est à la racine de l'archive, ou dans l'unique dossier qui contient tout.

```
ma-presentation.evo
├─ presentation.json      la présentation : mise en page, diapos, widgets
├─ assets/                les fichiers utilisés par les widgets : images, vidéos, sons, dessins, données
├─ thumbnail.png          la vue d'ensemble, 480 x 300, écrite à chaque enregistrement
├─ recording.json         l'exposé enregistré, s'il y en a un
└─ narration.m4a          la narration de l'enregistrement, s'il y en a une
```

Tous les fichiers sont en UTF-8. Evisto ignore les membres qu'il ne connaît pas et prend une valeur par défaut pour ceux qui manquent : un fichier écrit à la main peut donc être court. Un chemin dans le JSON est relatif au dossier de la présentation et s'écrit avec `/` ; les fichiers de la présentation sont dans `assets/`.

**Conventions.** Une *couleur* est un texte `"#RRGGBBAA"`. Une *unité de diapo* est l'unité du plan d'une diapo : une diapo est un carré de `slide_diameter` unités (1200 par défaut), son origine est son coin supérieur gauche, `x` va vers la droite et `y` vers le bas. Un *angle* est en degrés, dans le sens des aiguilles d'une montre. Une *durée* est en secondes. Sauf mention contraire, un membre peut être omis.

## presentation.json

| Membre | Sens |
|---|---|
| `format` | `1` |
| `title`, `language` | nom de la présentation ; langue des textes pour l'orthographe et la grammaire (`"fr"`, `"en_US"`) |
| `layout` | `wheel` (par défaut), `snake`, `line`, `grid`, `free`, `star`, `spiral`, `tree`, `nested`, `rectangle` (par défaut d’une nouvelle présentation) |
| `columns`, `spacing` | diapos par rangée (snake, grid ; 0 = automatique) ; distance entre les diapos, en diamètres (1,25 par défaut) |
| `wheel_radius` | rayon de la roue et des étoiles ; 0 = automatique |
| `tree_across` | arbre : pousse vers la droite |
| `slide_shape` | `disc`, `square`, `none` |
| `slide_diameter` | côté du carré d'une diapo, en unités |
| `slide_color`, `slide_border`, `slide_border_color` | fond des diapos ; largeur et couleur de leur bord |
| `title_color`, `title_scale` | le titre au centre de la roue |
| `ring`, `ring_color`, `free_links`, `slide_numbers`, `talk_wires` | le lien entre les diapos (largeur, couleur), les liens de la mise en page libre, les numéros au bas des diapos, les fils dessinés pendant l'exposé (`false` masqués, `true` permanents, `"activity"` activité) |
| `hidden_layers`, `locked_layers` | noms des calques masqués ou verrouillés |
| `highlight_dim`, `highlight_shadow`, `highlight_frame`, `highlight_frame_color`, `highlight_glow`, `highlight_glow_color`, `highlight_zoom`, `highlight_blur` | la mise en valeur d'un widget pendant l'exposé |
| `background_image`, `background_mode`, `background_opacity` | image derrière l'exposé ; `stretch`, `fill`, `tile`, `center` |
| `transition`, `transition_duration`, `transition_curve` | transition par défaut (`fly`, `fade`, `page`, `flip`, `zoom`) ; `[x1, y1, x2, y2]` comme en CSS |
| `opening`, `opening_duration` | `none`, `auto`, `zoom_out`, `grow`, `spin`, `enter`, `appear`, `deal`, `follow`, `unfold`, `drop`, `gather`, `tour` |
| `duration`, `loop`, `after`, `before` | durée prévue en minutes ; l'exposé recommence ; présentations ouvertes après la dernière étape et avant la première (`"autre.evo#3"`) |
| `theme` | nom du dernier thème de couleurs appliqué |
| `meta` | informations facultatives sur le document, en textes : `author`, `organization`, `copyright`, `license`, `version`, `keywords`, `description`, `comment`, `sources`. Evisto ne remplit que `created` et `modified` (`"2026-12-31"`) automatiquement. Les dates absentes d’un ancien projet sont récupérées à partir du fichier `.evo` ou `presentation.json` (la date de modification sert de repli si la création est indisponible). L’ancien champ `dates` est ignoré. Les autres membres sont conservés |
| `initial_values` | objet : valeur de départ de chaque canal, en texte |
| `channel_rules` | objet : arbitrage des sources de chaque canal, `min`, `max`, `sum` ou `priority:auteur,auteur` |
| `channel_limits` | objet : `[changements par seconde, écart minimal]` par canal, 0 sans limite |
| `script_data` | ce que gardent les scripts (`ui.data`), en texte JSON |
| `styles` | styles de texte : `[{ "name", "font", "size", "color", "align" }]` |
| `languages` | langues des traductions : `[{ "code": "fr-fr", "name": "Français" }]` |
| `translations` | textes par langue puis par clé : `{ "fr-fr": { "TEXT_1": "Bonjour" } }` ; un texte `@TEXT_1` les affiche |
| `apps`, `app_mode` | applications en onglets : `[{ "name", "slide", "at_start", "fixed" }]` ; la présentation s’ouvre sur ses seuls onglets |
| `projects` | tâches des Gantt et Kanban ; la `color` (`"#RRGGBB"`) d’un groupe est celle de sa barre |
| `visible_if: "lang:fr-fr,de-de"` | un widget ainsi conditionné n’est montré que dans ces langues ; `@CLÉ` vaut aussi pour les formes, titres, notes et infobulles |
| `slides` | les diapos, dans l'ordre de l'exposé |

## Les diapos

| Membre | Sens |
|---|---|
| `title`, `notes` | nom de la diapo ; notes de l'orateur |
| `widgets` | les widgets, dans l'ordre de navigation et de l'arrière vers l'avant |
| `x`, `y` | centre de la diapo dans la mise en page libre |
| `level` | arbre et imbriquée : 1 sous la première diapo, 2 sous la dernière diapo de niveau 1 qui la précède... |
| `center` | étoiles : la diapo est le centre d'une nouvelle étoile |
| `angle`, `scale` | la diapo est tournée, ou agrandie, avec ce qu'elle contient |
| `visible`, `locked` | `false` : sautée par l'exposé ; `true` : ni elle ni ses widgets ne peuvent être modifiés |
| `routes` | noms des parcours qui montrent la diapo, séparés par des virgules |
| `step` (widget) | rang du widget dans l'exposé de sa diapo ; absent : après les widgets numérotés, dans l'ordre de la liste |
| `appear_delay` (widget) | secondes entre l'étape et le début de l'apparition (0 à 30) |
| `transition` | transition pour arriver sur la diapo |
| `wire_style`, `wire_labels` | fils arrivant à ses widgets : forme (0 courbes, 1 droits, 2 angles droits) et nom du canal (0, 1) ; absents : les préférences |
| `guides_x`, `guides_y` | guides posés à la main : positions verticales et horizontales, en unités de diapo |
| `id`, `links` | un numéro donné quand un lien arrive sur la diapo ; les traits qui en partent : `{ "to": id, "bend", "color", "width", "dash", "head_start", "head_end" }` |
| `still` | `true` : les étapes de la diapo font venir ses widgets sans zoomer sur eux |
| `opens` | une autre présentation à laquelle la diapo mène |
| `comments` | notes de relecture : `{ "x", "y", "done", "messages": [{ "author", "date", "text" }] }` |
| `rehearsed` | secondes passées sur la diapo à la dernière répétition |

## Les widgets

Tout widget a `type` et `frame` (`{ "x", "y", "w", "h" }`, en unités de diapo), et peut avoir :

`angle` ; `transition` ; `highlight` (les membres `highlight_*` sans le préfixe) ; `link` (`url`, `file`, `command`, `presentation`, `action`) avec sa `target` ; `tooltip` ; `wire_modes` (visibilité des fils par entrée : `true`, `false` ou `"activity"`) ; `focus` (`false` : n'est pas une étape de l'exposé) ; `visible_if` (canal ou condition de visibilité, `on` par défaut), `enabled_if` (canal ou condition d’activation, `on` par défaut ; l’ancien booléen `visible` est converti en canal) ; `appear` (`fade`, `rise`, `left`, `right`, `zoom`, `pop`) avec `appear_duration` ; `locked` ; `layer` (nom de son calque) ; `mirror_ports` (entrées à droite, sorties à gauche) ; `wire_points` (points de passage des fils qui arrivent à chaque entrée : `{"0": [x, y, …]}`, depuis le centre de la diapo, en diamètres de diapo) ; `id` (nom du widget pour les connecteurs) ; `group` (widgets qui se déplacent ensemble) ; `plugin` (le `manifest.json` du fichier de widget d'où il vient, qui garde son mode d'emploi à portée de main).

| `type` | Membres |
|---|---|
| `text` | `markdown` (formules entre `$$`, ou entre `$` dans la phrase), `font`, `size`, `color`, `align` (`left`, `center`, `right`), `style` (nom d'un style : ses valeurs sont recopiées dans le widget) |
| `image` | `mask` (0 aucun, 1 ellipse, 2 coins arrondis, 3 hexagone, 4 étoile, 5 bord fondu), `opacity` (0 à 1), `file`, `pdf` et `page` (quand l'image est une page d'un PDF des assets), `crop` (`x`, `y`, `w`, `h` en fractions de l'image), `rotation`, `corners` (quatre décalages `x`, `y` : perspective), `background` |
| `code` | `code`, `language`, `size` |
| `shape` | `shape` (`rectangle`, `ellipse`, `line`, `arrow`, `double_arrow`, `triangle`, `diamond`, `parallelogram`, `trapezoid`, `regular_polygon`, `star`, `cross`, `block_arrow`, `block_double_arrow`, `chevron`, `bubble`, `cloud`, `heart`, `cylinder`, `brace`, `resistor`, `capacitor`, `inductor`, `diode`, `ground`, `source`, `switch`, `valve`, `pump`, `tank`, `freehand`, `connector`), `fill`, `stroke`, `stroke_width`, `dash` (`solid`, `dashed`, `dotted`), `radius`, `sides`, `ratio`, `text`, `text_size`, `text_color` ; formes libres : `points` (fractions du cadre), `closed`, `smooth`, `breaks` ; traits : `head_start`, `head_end` (`none`, `triangle`, `stealth`, `open`, `circle`, `diamond`, `bar`), `head_size` ; connecteurs : `route` (`straight`, `elbow`, `curve`), `from` et `to` (`{ "id", "side", "x", "y" }`) |
| `script` | `code` (Python), `size` |
| `media` | `file`, `autoplay`, `loop`, `volume` |
| `drawing` | `file` (SVG ou DXF), `background`, `tint`, `line_width` |
| `data` | `file` ou `data` (le texte CSV), `separator`, `decimal`, `header`, `units_row`, `day_first`, `types` (un caractère par colonne : `n` nombre, `d` date, `t` texte, `.` détecté), `follow` (relu quand le fichier change), `computed` (colonnes calculées, une `nom = formule` par ligne), `join` (`fichier.csv on colonne` ou `on colonne = autre` : ajoute les colonnes de ce fichier de la présentation), `filter` (formule, ou `colonne ~ texte`, `colonne !~ texte`), `columns` (`name`, `unit`), `view` (`table`, `line`, `area`, `bars`, `scatter`, `pie`, `hbars`, `donut`, `combo`, `histogram`, `box`, `radar`, `heatmap`, `bubble`, `waterfall`, `funnel`, `treemap`), `x_column`, `series` (`column`, `color`), `title`, `x_title`, `y_title`, `size`, `color`, `background`, `grid`, `legend`, `markers`, `values`, `stacked`, `range`; `summary` (`by col: sum col, count` ou `pivot ligne, colonne: sum col`) |
| `form` | `size`, `fields` : `{ "kind" (`text`, `number`, `choice`, `check`, `slider`, `button`, `copy`), "name", "label", "options", "min", "max", "step", "value", "text" }` |
| `qr` | `text`, `level` (`low`, `medium`, `quartile`, `high`), `color`, `background` |
| `camera` | `device`, `mirror`, `circle`, `radius`, `zoom`, `border`, `border_color` |
| `clock` | `kind` (`analog`, `digital`, `countdown`, `stopwatch`), `seconds`, `show_seconds`, `color`, `accent`, `background` |
| `poll` | `question`, `options`, `results`, `show_qr`, `hide_results`, `color`, `accent`, `id` |
| `connection` | `protocol` (`mqtt` ; `modbus` avec `host`, `port`, `unit`, `period` et dans chaque ligne `topic` un point : `hr100`, `ir5`, `co3`, `di2`, avec `s` pour signé ou `f` pour un réel ; `http` avec `host`, `port`, `path`, `period`, `topic` un chemin JSON en réception, un chemin avec `{value}` ou `{on}` en envoi ; `serial` avec `serial_port` et `baud`, et dans chaque ligne `topic` un nom des lignes (`t` dans `t=21.5`) ou la place d'un nombre (`0`, `1`...) ; `midi` avec `midi_in` et `midi_out`, les noms des ports, `midi_in_bus` et `midi_out_bus` pour le routage MIDI, et dans chaque ligne `topic` un message : `cc7`, `note60`, `bend`, `program`, `pressure`, `keys` pour la note tenue, `/2` pour le seul canal MIDI 2 ; ou `gamepad` avec `device` : 0 pour le premier joystick ou la première manette branchés, et dans chaque ligne `topic` le nom d'une entrée : `left_x`, `a`, `axis2`...), `host`, `port`, `client_id` (vide : inventé), `rows` : liste de `topic`, `channel`, `direction` (`receive`, `send`), `field` (chemin JSON), `words` (envoi ON/OFF), `retain` ; `shown`, `label`. L'utilisateur et le mot de passe ne sont jamais dans le fichier ; `file` : `file`, `file_mode` (0 texte, 1 journal, 2 JSON), `trigger` ; `topic` est alors la clé JSON ; `database` (`driver`, `file`, `period`) |
| `gear` | `teeth`, `pressure` (degrés), `dedendum` (modules), `shift` et `tip` (modifieurs des diamètres primitif et extérieur), `spokes` (0 = disque plein), `hub` (alésage, part du rayon), `speed` (tours par minute) ou `channel` (vitesse lue là), `mesh` (sortie de la roue avec laquelle elle engrène), `output` (canal de son angle en degrés), `color`, `edge`, `hole` ; le cadre est le cercle de tête |
| `physics` | `world` (nom), `gravity` (x, y, z), `plane`, `precision` (1 à 8), `reset` (canal), `bodies` (liste de `name`, `shape` (`box`, `sphere`, `capsule`, `cylinder`), `motion` (`static`, `dynamic`, `kinematic`, `sensor`), `size` (pavé : largeur, hauteur, profondeur ; sinon rayon, hauteur), `at`, `turn` (degrés), `mass`, `friction`, `bounce`, `fast`, `color`, `count` (copies selon x, y, z), `gap`), `joints` (liste de `name`, `kind` (`fixed`, `point`, `hinge`, `slider`, `distance`), `a`, `b` (absent : le monde), `at`, `to` (distance), `axis`, `limits` (basse, haute), `spring`, `damping`, `motor` (`off`, `speed`, `place`), `target`, `limit`), `inputs` et `outputs` (listes de `what`, `of` (un corps, ou une liaison pour `motor` et `joint`), `with` (autre corps d’un contact ; absent : n’importe lequel), `axis` (`x`, `y`, `z`), `channel`) ; `what` d’une entrée : `force`, `torque`, `velocity`, `place`, `motor` ; d’une sortie : `position`, `speed`, `angle`, `spin`, `joint`, `contact`, `touch` ; `camera` (`orbit`, `iso`, `fps`), `turn`, `tilt`, `distance`, `target`, `background`, `shader` |
| `block` | `kind` (`generator`, `compare`, `logic`, `math`, `timer`, `smooth`, `integrator`, `counter`, `pid`, `formula`, `stopwatch`, `pendulum` (entrées L, D, R ; `amplitude` : angle de départ), `spring` (entrées K, M, D ; `amplitude` : position de départ), `relay` (Signal, Commande ; `op` 0 normalement ouvert, 1 normalement fermé), `flip_flop` (`op` 0 RS (S,R), 1 D (D,CLK,R), 2 JK (J,K,CLK,R), 3 T (T,CLK,R) ; `output` Q, `output_not` sortie complémentaire, `initial_q` booléen, faux par défaut ; R asynchrone et prioritaire), `shift_register` (entrées D,CLK,R), `binary_counter` (entrées EN,CLK,R), tous deux avec `bits` (1–16, 4 par défaut), `bit_outputs` (canaux Q0 à Qn, bit de poids faible en premier), `output` (valeur numérique non signée)), `rms` (`period`), `sample_hold` (entrées A, T), `multiplexer` (A, B, S), `interpolation` (`points` : texte de paires `x:y`), `window` (`op` : 0 maximum, 1 minimum, 2 écart ; `period`), `noise` (`op` : 0 uniforme, 1 gaussien ; `amplitude`), `saturation` (`min`, `max`), `dead_zone` (`threshold` : largeur), `ramp` (`gain` : unités par seconde), `derivative`, `average`, `debounce`, `delay` (`period`, secondes), `extremum` (entrées A, R ; `op` 0 maximum, 1 minimum), `edge` (`op` 0 montant, 1 descendant, 2 les deux), `formula` (bloc formule : une expression de `a`, `b`, `c`, `t`, `dt` et `out` ; chronomètre : `op` 0 tant que A est actif, 1 départ/arrêt à chaque appui), `op` (générateur : 0 sinus, 1 carré, 2 triangle, 3 dent de scie, 4 hasard ; logique : 0 ET, 1 OU, 2 OU exclusif, 3 NON, 4 NAND, 5 NOR, 6 XNOR, 7 BUF ; opération : 0 +, 1 −, 2 ×, 3 ÷, 4 min, 5 max, 6 valeur absolue ; minuterie : 0 retard, 1 impulsion, 2 clignotant), `inputs` (un élément par entrée : un nom de canal, ou un nombre fixe ; le port EN du générateur correspond directement à `enabled_if`), `output` (canal écrit), `period` (générateur, durée de la minuterie, constante du lissage, en secondes), `amplitude`, `offset`, `threshold`, `hysteresis`, `gain`, `kp`, `ki`, `kd`, `min`, `max`, `label`, `accent` (l’ancien `shown` est migré vers `visible_if`) ; blocs à `params`, `output` et `bit_outputs` : `circuit`, `motor`, `sensor`, `grafcet`, `cam`, `rack`, `belt`, `tristate`, `bus_resolve`, `totalizer`, `midi_monitor`, `midi_transpose`, `midi_filter`, `midi_scale`, `arpeggiator`, `drum_machine`, `midi_note`, `midi_player`, `midi_recorder`, `midi_clock` (voir [Simulation](domains/simulation.fr.md) et [Audio](domains/audio.fr.md)) |
| `truth_table` | `op` (0 AND, 1 OR, 2 XOR, 3 NOT, 4 NAND, 5 NOR, 6 XNOR, 7 BUF, 8 demi-additionneur, 9 additionneur complet, 10 multiplexeur, 11 démultiplexeur, 12 décodeur, 13 personnalisé), `inputs`, `outputs` (listes de canaux, 1–6 entrées et 1–8 sorties en mode personnalisé), `rows` (mode personnalisé, masque de bits de sortie pour chaque combinaison binaire, première entrée de poids fort, première sortie de poids faible) |
| `algorithm` | `kind` (0 début, 1 fin, 2 affectation, 3 condition, 4 boucle, 5 fin de boucle, 6 commande, 19 entrée, 20 sortie, 21 étape (`operation` 1 : initiale), 22 transition (`left` réceptivité, `right` délai), 23 action (`operation` 0 continue, 1 mise à 1, 2 mise à 0)), `program`, `name`, `next`, `otherwise`, `variable`, `left`, `right`, `operation`, `left_channel`, `right_channel`, `output`, `flowchart` (formes de logigramme) |
| `speaker` | `source` (`file`, `tone`, `midi`, `bus`), `audio_in`, `audio_out` (bus), `device` (nom du périphérique de sortie, vide pour celui du système), `file` (ressource du projet), `gate` (canal de déclenchement 0/1), `pitch` (canal de fréquence en Hz ou note MIDI), `pitch_value` (valeur fixe), `volume_channel`, `volume` (0–100 %), `wave` (0 sinus, 1 carré, 2 triangle, 3 bruit), `loop` (lecture du fichier tant que gate est actif) |
| `audio` | `kind` (0 lecteur, 1 synthétiseur, 2 buzzer, 3 amplificateur, 4 distorsion, 5 écho, 6 delay, 7 réverbération, 8 chorus, 9 égaliseur, 10 enregistreur WAV, 11 entrée audio), `device` (nom du périphérique d’entrée, vide pour celui du système), `audio_in`, `audio_out`, `midi_in`, `file`, `gate`, `frequency_channel`, `frequency`, `gain_channel`, `gain` (% pour les sources, dB pour l’amplificateur), `drive_channel`, `drive` (dB), `time_channel`, `delay_ms`, `feedback_channel`, `feedback` (%), `mix_channel`, `mix` (%), `wave`, `loop`, `decay_channel`, `decay` (s), `rate_channel`, `rate` (Hz), `depth_channel`, `depth` (ms), `low_channel`, `mid_channel`, `high_channel`, `low`, `mid`, `high` (dB) ; lecteur : `speed` (0,25 à 4), `speed_channel`, `position_channel` (position en %) ; entrée : `channels` (0 stéréo, 1 gauche, 2 droite, 3 mono), comme pour `speaker` ; `kind` 12 filtre (`wave` : type), 13 compresseur, 14 noise gate, 15 trémolo, 16 flanger, 17 auto-wah, 18 réducteur de bits, 19 baffle, 20 saturation, avec `threshold`, `ratio`, `q` ; `wave` du synthétiseur (4 dent de scie) et `patch` (mots `cutoff=800 fm=2`, voir [Audio](domains/audio.fr.md)) |
| `control` | `kind` (`switch`, `button`, `slider`, `knob`, `selector`, `stepper`, `radio`, `stop`, `lever`, `joystick`, `keypad`, `piano`, `mixer`, `range` (`channel` : bas, `channel_y` : haut ; `high` : haut au départ) ; `log` : course logarithmique ; `channel_y` : la valeur verticale de `joystick` ; `piano` : `min` et `max` sont ses notes MIDI la plus grave et la plus aiguë, `midi_in_bus` et `midi_out_bus` sont les bus MIDI ; `mixer` : `options` liste les canaux de ses tranches, `channel` est le général, `audio_inputs` liste les bus audio des tranches et `audio_out` est le bus de sortie), `channel` (nom sous lequel la valeur est écrite dans `ui.data`), `value` (au départ), `label` ; `min`, `max`, `step`, `decimals`, `unit` (curseur, bouton rotatif) ; `latch` (bouton qui reste enfoncé) ; `options` (noms des positions d'un sélecteur, dont la valeur est le numéro) ; `color`, `accent`, `background` |
| `instrument` | `kind` (`dial`, `digital`, `thermometer`, `bar`, `ring`, `led`, `meter`, `panel`, `tank`, `trend`, `compass`, `vu`, `segments`, `xy`, `light`, `pipe`, `pump`, `valve`, `alarms`, `plot` (avec `formula` de x, a, b, t et `x_min`, `x_max` ; a vient de `channel`, b de `channel_y`), `pendulum`, `spring`, `formatted` (avec `format` : `{}`, `{x}`, `{b}`, `{t}`), `positions` (avec `options`, allumé par son rang), `table` (`options` : les canaux listés), `analyzer`, `scope`, `spectrogram` (`bus` : le bus son écouté), , `vector` (canal tableau en barres), blocs `collect` (`op` 0 historique avec `period` et `max` valeurs, 1 A, B, C) et `array` (`op` : 0 élément B, 1 taille, 2 somme, 3 moyenne, 4 minimum, 5 maximum), `convert` (`op` : 0 °C→°F, 1 °F→°C, 2 °C→K, 3 K→°C, 4 °→rad, 5 rad→°, 6 m/s→km/h, 7 km/h→m/s, 8 bar→psi, 9 psi→bar, 10 rapport→dB, 11 dB→rapport, 12 arrondi au pas `gain`) et `quality` (`op` : 0 qualité, ancien après `period` s ; 1 âge ; 2 horodatage) ; `channel_y` : la valeur verticale de `xy`, le canal d'acquittement de `alarms`), `channel` (nom d'une valeur de `ui.shared`, `ui.data` ou d'un formulaire), `value` (affichée sans canal), `min`, `max`, `scale` et `offset` (appliqués à la valeur du canal), `unit`, `label`, `decimals`, `warn` et `alarm` (début des zones orange et rouge ; absents = aucune), `threshold` (LED), `color`, `accent`, `background`; `alarm_map` (`options` : canaux), `horizon` (`channel` assiette, `channel_y` roulis), `equation` (`format` comme en LaTeX), `calendar` (`options` : « 2026-12-31 texte ») |

## recording.json

```json
{ "format": 1, "duration": 62.5, "date": "2026-12-31 18:30", "voice": 0, "data": "{}",
  "slides": ["Titre de la diapo 1", "..."],
  "events": [ [0.000, "overview"], [3.2, "step", 0, -1], [3.4, "view", 600, 600, 1200, 0] ] }
```

`slides` donne les titres au moment de l'enregistrement : une diapo déplacée depuis est retrouvée par son titre. Chaque événement est un tableau : son moment en secondes, son genre, puis ses valeurs.

| Genre | Valeurs |
|---|---|
| `overview` | éventuellement la position dans la narration |
| `step` | diapo, widget (`-1` : toute la diapo), éventuellement la position dans la narration (`-1` : aucune), puis `1` si le widget est venu sans zoom |
| `view` | centre `x`, `y`, taille en unités le long du petit côté de la vue, angle en radians |
| `media` | diapo, widget : une vidéo ou un son a été lancé ou mis en pause |
| `mouse`, `wheel` | `x`, `y` |
| `button`, `key`, `text` | bouton et état ; nom de la touche et état ; point de code |
| `ink` | opération (outil, début, point, fin, gomme, annuler, effacer), puis ses valeurs |

`narration.m4a` est en AAC, mono, 96 kbit/s.

## Un fichier de widget (.evw)

Une archive zip qui contient :

- `widgets.json` : `{ "format": 1, "widgets": [ ...widgets comme ci-dessus... ] }` ;
- `manifest.json` (facultatif) : `name`, `description` et `guide` (Markdown), chacun un objet de textes par code de langue (`{ "en-us": "...", "fr-fr": "..." }`), puis `author` et `version`. Le fichier emporte ses propres traductions : Evisto montre la langue de l'interface, sinon une autre variante de cette langue, sinon l'anglais, sinon la première ;
- `thumbnail.png` (facultatif) : l'image de la bibliothèque ;
- `assets/` : les fichiers qu'utilisent les widgets.

**Édition > Exporter la sélection en fichier de widget...** le fabrique, **Édition > Importer un fichier de widget...** le relit.
