# Connecteurs

Le widget **Connexion** (catégorie *Entrées / sorties*) relie les canaux de la présentation à des appareils, des services ou des fichiers, sans code. Les canaux alimentent instruments, textes `{{canal}}` et scripts ; les commandes et formulaires les écrivent.

*English: [CONNECTORS.en.md](CONNECTORS.en.md).*

## Ce qui vaut pour toutes les liaisons

Chaque ligne relie un **sujet** (`topic`) à un **canal** : `direction` vaut `receive` (le sujet écrit le canal) ou `send` (le canal est envoyé).

| Membre d’une ligne | Rôle |
|---|---|
| `field` | chemin de la valeur dans un message JSON |
| `words` | envoie ON / OFF au lieu de 1 / 0 |
| `retain` | MQTT : le broker garde la dernière valeur |
| `unit` | unité affichée |
| `range` | `[appareil min, appareil max, canal min, canal max]` : mise à l’échelle |
| `safe` | valeur de sécurité |

Sur la connexion : `read_only` n’envoie rien, `silence` (secondes) signale un appareil muet et applique les valeurs de sécurité.

**Autorisation** : rien ne démarre sans votre accord, redemandé à chaque ouverture. Utilisateurs et mots de passe restent sur l’ordinateur, jamais dans la présentation. La manette n’en demande pas.

**Vérifier** : **Affichage > Connexions** montre l’état, les erreurs et les derniers messages ; **Enregistrer** puis **Arrêter et rejouer** remplace l’appareil par les valeurs reçues.

Les exemples ci-dessous sont des widgets tels qu’écrits dans `presentation.json` (sans `frame`).

## MQTT

`host`, `port` (1883, 8883 avec `tls`), `qos`, `client_id`. Sujet en réception : jokers `+` et `#`. `ON`, `true`, `open` valent 1.

```json
{"type": "connection", "protocol": "mqtt", "host": "localhost", "port": 1883, "rows": [
  {"topic": "zigbee2mqtt/living_room", "field": "temperature", "channel": "temperature", "direction": "receive"},
  {"topic": "zigbee2mqtt/lamp/set", "field": "state", "channel": "lamp", "direction": "send", "words": true}]}
```

## HTTP

`host`, `port`, `path`, `period`, `tls`. Réception : le sujet est un chemin JSON de la réponse. Envoi : une adresse avec `{value}` ou `{on}`, précédée de `POST` ou `PUT` et suivie du corps si besoin.

```json
{"type": "connection", "protocol": "http", "host": "192.168.1.40", "port": 80, "path": "/rpc/Switch.GetStatus?id=0", "period": 2, "rows": [
  {"topic": "apower", "channel": "power", "direction": "receive"},
  {"topic": "/relay/0?turn={on}", "channel": "relay", "direction": "send"}]}
```

## WebSocket

`host`, `port`, `path`. Réception : nom ou chemin JSON (vide : le message entier). Envoi : un nom (`{"speed": 3}`) ou un message complet avec `{value}` / `{on}`.

```json
{"type": "connection", "protocol": "websocket", "host": "localhost", "port": 8080, "path": "/ws", "rows": [
  {"topic": "data.temp", "channel": "temperature", "direction": "receive"},
  {"topic": "speed", "channel": "speed", "direction": "send"}]}
```

## UDP et OSC

`host`, `port` (destinataire), `listen` (port d’écoute). UDP : lignes `nom=valeur`, JSON ou CSV. OSC : le sujet est une adresse, `:2` pour le deuxième argument.

```json
{"type": "connection", "protocol": "osc", "host": "192.168.1.20", "port": 9000, "listen": 8000, "rows": [
  {"topic": "/1/fader1", "channel": "level", "direction": "receive"}]}
```

## Modbus TCP et RTU

`protocol` `modbus` (`host`, `port`) ou `modbus_rtu` (`serial_port`, `baud`, `even_parity`), avec `unit` et `period`. Sujet : un point (`hr100`, `ir5`, `co3`, `di2`), suivi de `s` (signé) ou `f` (réel).

```json
{"type": "connection", "protocol": "modbus", "host": "192.168.1.50", "port": 502, "unit": 1, "period": 1, "rows": [
  {"topic": "hr100", "channel": "speed", "direction": "receive", "range": [0, 1000, 0, 100]},
  {"topic": "co3", "channel": "pump", "direction": "send", "safe": 0}]}
```

## Série (texte)

`serial_port`, `baud`. Sujet : un nom des lignes reçues (`t` dans `t=21.5`) ou la position d’un nombre (`0`, `1`). Envoi : `nom=valeur`.

```json
{"type": "connection", "protocol": "serial", "serial_port": "COM3", "baud": 115200, "rows": [
  {"topic": "t", "channel": "temperature", "direction": "receive"},
  {"topic": "led", "channel": "led", "direction": "send"}]}
```

## Série (binaire)

`frame_header`, `frame_length`, `frame_check` (0 aucun, 1 somme, 2 XOR, 3 CRC-16). Réception : `position:type` (`2:u16`, `4:i16be`, `6:f32`). Envoi : un message avec `{u8}`.

```json
{"type": "connection", "protocol": "serial_binary", "serial_port": "COM4", "baud": 115200,
 "frame_header": "AA 55", "frame_length": 8, "frame_check": 1, "rows": [
  {"topic": "2:u16", "channel": "rpm", "direction": "receive"},
  {"topic": "AA 55 01 {u8}", "channel": "command", "direction": "send"}]}
```

## MIDI

`midi_in`, `midi_out` (noms des ports), `midi_in_bus`, `midi_out_bus`. Sujet : `cc7`, `note60`, `bend`, `program`, `pressure`, `keys` ; `/2` pour le seul canal 2.

```json
{"type": "connection", "protocol": "midi", "midi_in": "nanoKONTROL2", "midi_out": "", "rows": [
  {"topic": "cc7", "channel": "volume", "direction": "receive"}]}
```

## Manette

Lecture seule. `device` : 0 pour la première. Sujet : `left_x`, `a`, `axis2`, `button5`…

```json
{"type": "connection", "protocol": "gamepad", "device": 0, "rows": [
  {"topic": "left_x", "channel": "steer", "direction": "receive"}]}
```

## HID

Windows et Linux. `hid_device` (`vendeur:produit`). Champs et messages comme en série binaire, sur les rapports.

```json
{"type": "connection", "protocol": "hid", "hid_device": "046d:c216", "rows": [
  {"topic": "1:u8", "channel": "knob", "direction": "receive"}]}
```

## Bluetooth LE

Windows, appareil associé. `ble_device`, `period`. Réception : UUID de caractéristique, avec `/position:type` pour un champ. Envoi : UUID puis octets (`ff01 01 {u8}`).

```json
{"type": "connection", "protocol": "ble", "ble_device": "AA:BB:CC:DD:EE:FF", "period": 5, "rows": [
  {"topic": "2a19", "channel": "battery", "direction": "receive"}]}
```

## Fichier

`file` (`.txt`, `.log`, `.csv`, `.json` du dossier de la présentation), `file_mode` : 0 texte, 1 journal (une ligne datée à chaque changement, ou à chaque montée du canal `trigger`), 2 JSON (le sujet est une clé). Écrire demande **Autoriser l’écriture sur cet ordinateur**.

```json
{"type": "connection", "protocol": "file", "file": "machine.json", "file_mode": 2, "rows": [
  {"topic": "limits.max", "channel": "machine_max", "direction": "receive"}]}
```

## Bases de données

Protocole **Base de données** du widget Connexion. Evisto ne contient aucune base : un **module**, programme séparé du dossier `connectors/`, parle à un système de gestion. Evisto n’en livre aucun : les modules se téléchargent depuis le dépôt [evisto-modules](https://github.com/rebisway/evisto-modules), à la demande, par les boutons **Modules disponibles** et **Installer le module** du panneau. Le paquet est signé ; il est installé dans le dossier des données de l’utilisateur, avec un exemple ajouté au menu des exemples. Le premier module est **SQLite** (Windows).

- **Base** : un fichier du dossier de la présentation (chemin relatif) ou de n’importe quel dossier local ou réseau (`\\serveur\partage\base.db`).
- **Écriture** : une ligne en **envoi** porte un `UPDATE`, un `DELETE`, un `CREATE TABLE` ou un `DROP TABLE` (un `DROP TABLE` efface la table sans retour). Avec `{value}` ou `{on}`, il part à chaque changement du canal ; sans, à chaque front montant (bouton). Rien n’est écrit à l’ouverture. Une présentation dont les connexions sont autorisées peut modifier toute base accessible à votre compte. Sur un partage réseau, évitez que plusieurs postes écrivent en même temps.
- **Période** : les requêtes sont rejouées à ce rythme.
- Une ligne : une **requête** `SELECT`, une **colonne** (vide : la première) et un canal. La première ligne du résultat est lue.
- Les connexions doivent être autorisées.

Un module s'appelle `evisto-db-<nom>` et échange un objet JSON par ligne : `hello`, `open` (`source`), `execute` (`sql`, `value`), `query` (`sql`, réponse `columns` et `rows`), `close`. Une erreur est répondue par `{"id", "error": {"message"}}`.

**Aide ▸ Modules** liste les modules : installer, mettre à jour, désinstaller. **Installer depuis un fichier** accepte le zip d’un module écrit par quelqu’un d’autre, après confirmation s’il n’est pas signé.

Écrire un module : un zip contenant `module.json` (`name` en minuscules, `version`, `protocol` : 1, `example` facultatif) et le programme `evisto-db-<name>.exe`, qui suit le protocole ci-dessus.

**PostgreSQL** (module `postgresql`) : hôte, port, base, utilisateur et mot de passe, enregistrés uniquement chiffrés (AES-256-GCM) avec la phrase secrète de la présentation, demandée à l’ouverture et jamais enregistrée. Une phrase oubliée oblige à ressaisir les données. Chiffrement sous Windows seulement. `open` reçoit `host`, `port`, `base`, `user`, `password`, `write`.

**Tout le résultat** : une ligne en réception dont la colonne vaut `*` fait du résultat (1000 lignes au plus) un tableau nommé comme son canal, qui donne le nombre de lignes. Un widget **Données** le choisit dans **Base de données** et l’affiche en tableau ou en graphique.

**Insérer** : une ligne en envoi `INSERT INTO mesures VALUES ({vitesse}, {temperature})` ; `{nom}` prend la valeur de ce canal au moment de l’envoi. Sans `{value}` ni `{on}`, l’ordre part à chaque front montant du canal de la ligne (un bouton).

Le panneau liste les **tables** et leurs colonnes une fois connecté : un clic ajoute la ligne qui les lit. Le module PostgreSQL apporte un exemple, qui crée la table `evisto_example`, y ajoute des mesures et les trace.

**SQL Server** (module `sqlserver`) : serveur, port (ignoré pour `serveur\instance` ou `(localdb)\nom`), base, utilisateur et mot de passe ; sans utilisateur, le compte Windows. Il utilise le pilote ODBC installé sur le poste (18, 17, sinon celui de Windows ; LocalDB demande le 17 ou le 18). En lecture, chaque requête est annulée après coup, faute de session en lecture seule.
