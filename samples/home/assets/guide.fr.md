# Ma maison : le guide

De vrais capteurs et une vraie lampe sur une diapo, par **MQTT**, les messages qu'échangent les systèmes domotiques : Home Assistant, Zigbee2MQTT, Tasmota, Shelly, ESPHome... Sans code.

## Avant de commencer

Il faut un broker MQTT sur votre réseau, comme **Mosquitto**, souvent installé avec Home Assistant. Sans broker, les instruments affichent leurs valeurs fixes : la diapo reste présentable.

## 1. Se connecter au broker

Appuyez sur **Ctrl+E** pour le mode création et sélectionnez la carte **Home broker** en haut à gauche.

- **Broker** et **Port** : l'adresse de votre broker, `1883` le plus souvent.
- **Utilisateur** et **Mot de passe** : si le broker les demande. Ils restent sur cet ordinateur, jamais dans la présentation : vous pouvez partager le fichier sans eux.
- La première fois, appuyez sur **Autoriser les connexions**. Evisto le redemande à chaque ouverture de la présentation.

Le voyant de la carte passe au vert une fois connecté ; dessous, le dernier message reçu aide à vérifier un sujet.

## 2. Les sujets

Chaque ligne relie un sujet à un canal :

- `zigbee2mqtt/living_room` → `temperature` et `humidity` : le capteur envoie un message JSON comme `{"temperature": 21.5, "humidity": 48}` ; le **Champ JSON** choisit la valeur.
- `zigbee2mqtt/lamp` → `lamp_state` : l'état de la lampe, `ON` ou `OFF`, lu comme 1 ou 0.
- `lamp` → `zigbee2mqtt/lamp/set`, **Envoyer** : l'interrupteur de la diapo envoie `{"state": "ON"}` ou `{"state": "OFF"}`.

Mettez les noms de vos appareils à la place de `living_room` et `lamp`. Un sujet lu peut contenir des jokers : `+` pour un niveau, `#` pour tous ceux qui suivent.

## 3. Pendant l'exposé

Cliquez sur l'interrupteur : la lampe s'allume, et la LED montre sa réponse. Le thermomètre et l'anneau suivent le capteur.

## Idées

- Un bloc **seuil** sur `temperature` et une ligne **Envoyer** : un ventilateur qui démarre au-dessus de 25 °C.
- Un **texte** avec `{{temperature:.1f}} °C` dans une phrase.
- Un script lit les mêmes valeurs dans `ui.shared["temperature"]`.
