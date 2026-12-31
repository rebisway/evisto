# Bourgade — Un jeu de gestion sur un grand terrain

Ouvrez Bourgade dans les exemples GPU et autorisez le script. Choisissez un terrain de 128, 512 ou 2 048 cases de côté et un objectif de 200, 400 ou 800 habitants. Les valeurs par défaut sont 512 cases et 400 habitants.

Les flèches déplacent la caméra et la molette règle le zoom. Les touches 1 à 5 sélectionnent route, maison, commerce, parc et démolition. Cliquez pour construire ou glissez pour prolonger une route. Entrée construit au centre de la caméra.

Prolongez la route de départ jusqu’à l’autre rive. Une route posée sur l’eau crée une travée de pont. Construisez des maisons le long du réseau sur les deux rives et des commerces pour fournir des emplois. Une maison pleine héberge 40 habitants, un commerce relié et alimenté fournit 80 emplois. La ville croît chaque mois et l’objectif exige des habitants desservis sur chaque rive.

## Organisation du code

| Module sous packages/bourgade | Responsabilité |
| --- | --- |
| terrain.py | Génération déterministe de la rivière et découpage en zones de 16 × 16 |
| city.py | Réseau routier, coûts, budget, emplois et croissance |
| renderer.py | Géométrie, shader, caméra et sélection |
| game.py | Entrées, menus, avancement du temps et sauvegarde |

Le widget instancie Game et appelle sa méthode draw. Terrain calcule chaque case à la demande. Renderer.draw charge au plus quatre maillages par image et libère ceux qui quittent la zone visible.

    if chunk in self.handles:
        ui.mesh_update(self.handles[chunk], vertices)
    else:
        self.handles[chunk] = ui.mesh_upload(vertices)

Le buffer contient huit float32 par sommet : position XYZ, normale XYZ et UV. Le shader utilise UV.x comme indice de matériau. Chaque zone contient donc le sol, les routes et les constructions dans un même maillage. Une construction invalide uniquement les zones touchées.

Camera.look fournit eye et target à scene3d. Avec hover=True, l’API renvoie un point dans le monde et l’état des boutons. Game.draw convertit X et Z en indices de case. Le curseur utilise pick=False pour laisser passer la sélection. La fonction line complète les cases manquées pendant un glissement et garde la route contiguë.

ui.dt donne le temps écoulé en secondes. Une période de trois secondes fait avancer la simulation d’un mois. ui.data sauvegarde les cases construites, la population, le budget et la dernière position enregistrée de la caméra avec la présentation. Le terrain et les maillages sont reconstruits à l’ouverture. Ce jalon applique des règles de grille aux constructions. La section Physics de Python-API montre comment ajouter des corps, par exemple pour de futurs débris de démolition.

## Essai Vulkan reproductible

Depuis PowerShell à la racine d’Evisto :

    $scriptPath = Join-Path $env:TEMP 'bourgade-tutorial.txt'
    @'
    open {project}
    wait 15
    scripts allow
    present
    wait 20
    goto 1
    wait 20
    key enter
    wait 55
    shot {out}/bourgade.png
    '@ | Set-Content -LiteralPath $scriptPath
    & .\application\tools\bridge.ps1 -Script $scriptPath -Presentation .\application\samples\bourgade -Renderer vulkan

Le bridge ouvre une copie jetable. Le chemin affiché contient la capture et le journal.

## Deuxième jalon — Trajets, bouchons et vue trafic

Construisez des logements sur une rive et des commerces sur l’autre. Appuyez sur **T** ou cliquez sur **Vue trafic**. Le vert indique un passage fluide, l’orange une route chargée et le rouge une saturation. Survolez une case de route pour lire sa demande et le nombre de véhicules qui y attendent. Retirer un tronçon coupe les trajets qui l’empruntent. Le calcul choisit à nouveau des commerces accessibles et tient compte de leurs places disponibles.

Traffic.routes dans traffic.py parcourt les routes depuis chaque logement occupé et réserve des places dans les commerces. La demande additionne les navetteurs de tous les trajets qui empruntent un tronçon. Les ponts ont une capacité inférieure. Les voitures visibles représentent des groupes de navetteurs : elles ralentissent avec la charge, gardent leurs distances sur une voie et attendent lorsqu’un carrefour est bloqué.

Renderer.traffic_draws conserve un maillage de voiture avec mesh_upload. Chaque image, il transmet à scene3d un buffer transforms : X, Y, Z, échelle, puis un quaternion XYZW par instance. Les véhicules et les indicateurs de trafic utilisent pick=False pour que la sélection atteigne la chaussée. Les routes et garde-corps restent dans les maillages de zone. Leur géométrie change seulement lorsqu’une construction modifie les raccordements.

Pour éprouver la vue sous Vulkan avec bridge.ps1, préparez une ville avec quelques maisons et commerces alimentés sur des rives opposées, puis faites ouvrir la copie par open {project}. Dans le script de vérification ci-dessus, ajoutez key t après le premier temps d’attente en mode Présentation, puis wait 120 et shot {out}/trafic.png. Le pont unique doit passer au rouge dès que sa demande dépasse sa capacité.

## Troisième jalon — Centrales et desserte

Construisez sur la terre ferme une **Centrale solaire (7)** de 12 unités (140 à la pose, 4 par mois) ou une **Centrale thermique (8)** de 36 unités (280 à la pose, 9 par mois). Les routes et ponts intègrent un conduit. Glissez avec la **Ligne électrique (6)** pour raccorder une centrale ou traverser un terrain sec sans créer de route. Les maisons et commerces se raccordent à une case voisine et ont toujours besoin d’un accès routier.

Appuyez sur **P** pour afficher la desserte. Cyan signifie alimenté, orange capacité insuffisante et rouge absence de source raccordée. Survolez une case pour lire son état, la demande du bâtiment ou la puissance de la centrale. Le bandeau indique la production et la demande couverte. **T** bascule vers le trafic. Les maisons consomment 1 unité et sont prioritaires sur les commerces, qui en consomment 3. Les commerces alimentés fournissent des emplois. Les logements se développent avec du courant, un accès routier et des emplois disponibles. Une coupure fait baisser progressivement la population. Les anciennes sauvegardes conservent leurs bâtiments et habitants au chargement. Raccordez la ville pour relancer la croissance.

PowerGrid.rebuild dans power.py parcourt les conducteurs construits par composante connexe. Chaque circuit répartit sa production et un bâtiment utilise un seul circuit. City.update_utilities recalcule la desserte après une construction ou une démolition et signale les zones affectées. City.advance et Traffic.routes utilisent cet état. ui.data sauvegarde les centrales et les lignes comme les autres cases. Les circuits sont reconstruits au chargement.

Renderer.utility_draws charge un maillage par état avec ui.mesh_upload. Le module envoie à scene3d les instances visibles sous forme de float32 avec XYZ, échelle et quaternion XYZW. pick=False empêche les marqueurs d’intercepter la sélection. Renderer.close libère les maillages avec ui.mesh_release.

Pour vérifier sous Vulkan, ouvrez une copie jetable avec le bridge ci-dessus. Construisez une maison et un commerce au bord d’une route puis utilisez key p pour afficher la desserte. Capturez le rouge avant la pose d’une centrale solaire et le cyan après raccordement. Ajoutez de la demande jusqu’à voir de l’orange. Augmentez la production avec la thermique, puis vérifiez que la demande est couverte et que la ville grandit le mois suivant.

## Quatrième jalon — Desserte en eau

Posez une **Station de pompage (0)** sur une case sèche qui partage un bord avec la rivière. Elle coûte 160 à construire et 5 par mois. Lorsqu’elle reçoit 2 unités d’électricité, elle produit 24 unités d’eau. Les routes et les ponts transportent l’eau. Glissez avec la **Conduite d’eau (9)** sur la terre ferme pour raccorder des tronçons séparés. Une conduite coûte 8 à construire et 1 par mois.

Appuyez sur **W** pour afficher la desserte. Bleu signifie desservi, orange capacité insuffisante et rouge absence de source en service. Survolez une case pour lire son état ou constater qu’une pompe manque de courant. Les maisons consomment 2 unités d’eau et les commerces 3. Les maisons sont prioritaires. La croissance des logements et les emplois des commerces dépendent de la route, de l’électricité et de l’eau. Les villes existantes conservent leurs habitants au chargement. Installez des pompes avant de laisser avancer la simulation pour éviter une baisse de population.

WaterGrid dans water.py transmet les stations de berge alimentées en électricité à UtilityGrid dans utilities.py. Chaque circuit répartit sa production. City.update_utilities recalcule d’abord l’électricité, puis l’eau, quand une case change. La station et les conduites sont sauvegardées comme les autres cases. Les deux vues utilisent le même format d’instances dans scene3d. pick=False évite que les marqueurs interceptent la sélection.

Pour vérifier sous Vulkan, ouvrez une ville électrifiée avec le bridge ci-dessus. Utilisez key w pour afficher le réseau à sec. Centrez la caméra sur une case libre de la berge voisine d’une route puis utilisez key 0 et key enter pour construire la station. Vérifiez le réseau bleu et la reprise de l’emploi et de la croissance. Retirez la station avec key 5 et key enter pour vérifier que la production retombe à zéro. Pour voir l’orange, dépassez 24 unités de demande avant de poser une seconde station.

## Cinquième jalon — Égouts, épuration et pollution

Utilisez **E** pour poser une **Station d’épuration** sur la terre ferme. Elle coûte 210 à construire et 7 par mois, consomme 4 unités d’électricité et traite jusqu’à 32 unités d’eaux usées. Les routes et les ponts intègrent un égout. Glissez avec **S** pour poser des tronçons indépendants sur un terrain sec. Un tronçon coûte 10 à construire et 1 par mois.

Les maisons desservies en eau produisent 2 unités d’eaux usées et les commerces 3. Les circuits d’épuration servent les maisons en priorité. Chaque bâtiment sans traitement rejette sur sa case et jusqu’à deux cases en suivant la grille. Les rejets voisins se cumulent. Une pollution faible, modérée ou forte retranche respectivement 2, 4 ou 8 à la croissance mensuelle des logements. Une forte pollution peut faire baisser la population même avec de l’emploi et des services. La carte reflète les rejets en cours et se nettoie dès que l’épuration les prend en charge.

Appuyez sur **O** pour afficher la pollution. Le bandeau indique les volumes traités et rejetés ainsi que la capacité en service. Le jaune, l’orange et le rouge indiquent une pollution croissante. Un marqueur vert signale une station en service sur une case propre. Survolez un logement pour lire la pénalité de croissance ou une station pour vérifier sa capacité et son alimentation électrique.

SewageGrid dans sewage.py réutilise UtilityGrid en filtrant la demande selon la desserte en eau. City.update_utilities calcule l’électricité, puis l’eau potable, puis les eaux usées. SewageGrid cumule la pollution autour des seuls bâtiments dont les rejets restent à traiter. Les circuits et la carte de pollution sont reconstruits à partir des cases sauvegardées. Renderer.pollution_draws utilise mesh_upload et les instances GPU de scene3d pour afficher les marqueurs visibles. pick=False permet de sélectionner le terrain sous les marqueurs.

Pour vérifier sous Vulkan, ouvrez avec le bridge une ville desservie en eau et en électricité. Utilisez key o et capturez le quartier qui rejette ses eaux usées. Centrez la caméra sur une case sèche et libre au bord d’une route puis utilisez key e et key enter pour poser la station. Vérifiez la baisse des rejets, la disparition de la pollution et la reprise de la croissance au mois suivant.

## Sixième jalon — Collecte des déchets et tri

Appuyez sur **B** pour construire un **Centre de tri** au bord d’une route reliée à la place de départ. Le centre coûte 190 à construire et 6 par mois, consomme 3 unités d’électricité et fait circuler jusqu’à deux camions-bennes. Chaque camion emporte jusqu’à 8 unités par tournée. Chaque mois, un logement occupé produit 1 unité par tranche de 20 habitants, arrondie au supérieur, et un commerce ouvert en produit 2. Les déchets s’accumulent jusqu’au passage d’un camion.

Appuyez sur **G** pour afficher la collecte. Le vert indique un bâtiment desservi ou un centre en service. L’orange indique qu’au moins un chargement de camion attend. Le rouge signale un bâtiment non desservi ou un centre à l’arrêt. Survolez un bâtiment pour lire son stock ou un centre pour voir sa flotte. Le bandeau distingue les déchets en attente, en transit et déjà triés, ainsi que les camions en tournée.

WasteCollection dans waste.py parcourt les routes connectées en largeur pour chaque centre alimenté. Le départ est attribué au plus gros stock accessible, puis à l’arrêt le plus proche à stock égal. Les camions roulent sur leur itinéraire, ralentissent dans les bouchons, chargent à l’arrêt et comptabilisent le tri au retour. Une coupure annule les tournées invalides et remet la charge en attente si le bâtiment d’origine existe encore. La sauvegarde enregistre les stocks et le total trié. Les chargements en transit y sont réattribués au bâtiment d’origine pour que les camions puissent repartir de leurs centres au chargement.

Renderer.waste_draws charge un seul maillage de camion et transmet à scene3d les positions et orientations animées sous forme d’instances float32. Les marqueurs utilisent le même format. pick=False permet de sélectionner le terrain sous les véhicules et les marqueurs.

Pour vérifier sous Vulkan, ouvrez avec le bridge une ville qui s’étend sur les deux rives. Activez la collecte avec key g, centrez la caméra sur une case libre au bord d’une route alimentée puis utilisez key b et key enter pour construire le centre. Vérifiez que les camions circulent et que le total trié augmente. Rasez l’unique pont et vérifiez que les bâtiments isolés passent au rouge. Reconstruisez la travée pour rétablir leur desserte.

## Septième jalon — Incendies et interventions

Appuyez sur **C** pour construire une **Caserne de pompiers** au bord d’une route reliée à la place de départ. Elle coûte 220 à construire et 7 par mois, et demande 3 unités d’électricité et 2 d’eau. Chaque caserne en service dispose d’un engin. Appuyez sur **F** pour afficher la couverture routière. Le vert indique jusqu’à 9 étapes de route, l’orange 10 à 18, et le rouge une case hors couverture. Survolez un bâtiment pour lire sa distance ou une caserne pour consulter sa disponibilité. La couverture indique l’accès. Un engin déjà mobilisé ou des bouchons peuvent retarder l’intervention.

Un incendie peut se déclarer au changement de mois dans un logement occupé ou un commerce ouvert. Un logement en feu cesse de croître et un commerce en feu ferme temporairement. L’engin rejoint le bâtiment, éteint le feu sur place puis revient à la caserne. Après 9 secondes actives, un incendie peut se propager à un bâtiment voisin. Après 17 secondes actives, il détruit son bâtiment. La pause arrête la progression du feu et des interventions. La vue indique les incidents, les engins en intervention et les bâtiments sauvés ou détruits.

FireService dans fire.py partage la recherche routière de routing.py avec les camions-bennes. service_tree limite la recherche à 18 étapes. Le départ est attribué à une caserne disponible selon la distance routière, avec priorité aux incendies les plus anciens. Renderer.fire_draws utilise mesh_upload et les instances de scene3d pour l’engin, les flammes animées, la fumée et l’eau projetée. Les marqueurs de couverture utilisent pick=False. ui.data conserve l’âge des incendies et les compteurs. Après chargement, le jeu réaffecte les engins.

Pour un test reproductible avec le bridge, préparez une copie d’une ville alimentée en eau et en électricité. Posez une caserne avec key c puis key enter sur une case libre en bord de route et activez key f. Dans le script de vérification de la copie, appelez game.city.fire.ignite(game.city, cell) sur une maison couverte, puis sur une maison à plus de 18 étapes. Vérifiez que l’engin éteint le premier feu, puis laissez brûler le second pendant au moins 17 secondes actives pour vérifier la perte du bâtiment.

## Huitième jalon — Criminalité et patrouilles de police

Appuyez sur **I** pour construire un **Commissariat** au bord d’une route reliée à la place de départ. Il coûte 200 à construire et 7 par mois, et demande 3 unités d’électricité. Un commissariat en service fait circuler une patrouille jusqu’à 16 étapes de route. La voiture alterne les adresses accessibles, donne la priorité aux signalements au départ du commissariat et ralentit dans les bouchons. Elle peut aussi traiter un signalement à un arrêt de tournée ordinaire.

Appuyez sur **L** pour afficher la sécurité. Le gris indique un risque faible hors couverture, le vert un risque faible avec couverture, l’orange un risque modéré, le rouge un risque élevé ou un signalement, et le bleu un commissariat en service. Survolez un bâtiment pour lire son risque de 0 à 10 et sa distance routière. Survolez un commissariat pour vérifier son état.

Chaque mois, les logements occupés et commerces ouverts hors couverture gagnent 2 points de risque. Les bâtiments couverts ou inactifs en perdent 2. Le contrôle mensuel peut ouvrir un signalement dans un bâtiment qui atteint 5 points. Une intervention réussie retire 4 points. Un signalement encore en cours après 14 secondes actives compte comme manqué et ajoute 2 points. Une visite ordinaire retire 1 point. Chaque tranche de 3 points de risque retranche 1 à la croissance mensuelle d’un logement. La pause arrête les patrouilles et les compteurs de temps.

PoliceService dans police.py partage service_tree et road_pose de routing.py avec les autres véhicules municipaux. City.change_tile recalcule la couverture après construction ou démolition. La sauvegarde conserve le niveau de risque, les signalements avec leur âge, ainsi que les deux totaux. Au chargement, les patrouilles repartent du commissariat. Renderer.police_draws charge un maillage de voiture avec mesh_upload puis transmet ses transformations et les marqueurs à scene3d. pick=False évite que les marqueurs interceptent la sélection.

Pour un test reproductible avec le bridge, préparez une copie d’une ville sur deux rives, sans commissariat et avec un risque de 4 à une adresse occupée. Ouvrez la sécurité avec key l, attendez un mois et vérifiez l’apparition d’un signalement. Utilisez key i puis key enter sur une case alimentée au bord d’une route à 16 étapes ou moins. Vérifiez le déplacement de la patrouille, la résolution du signalement et la baisse du risque. Coupez l’unique pont pour confirmer que l’adresse isolée perd sa couverture.

## Neuvième jalon — Hôpitaux et ambulances

Appuyez sur **H** pour construire un **Hôpital** au bord d’une route reliée à la place de départ. Il coûte 260 à construire et 9 par mois, et demande 4 unités d’électricité et 3 d’eau. Chaque hôpital en service dispose de deux lits et d’une ambulance. Sa couverture s’étend jusqu’à 18 étapes de route. Appuyez sur **M** pour la vue médicale. Le gris indique l’absence de couverture routière, le vert une adresse couverte, l’orange une fragilité sanitaire élevée, le rouge un appel en cours et le bleu un hôpital en service. Survolez un logement pour lire son état et sa distance ou un hôpital pour connaître l’occupation de ses lits.

La fragilité augmente quand un logement occupé manque d’eau potable ou de couverture médicale, ou subit une pollution modérée à forte. La couverture réduit la fragilité chaque mois. À partir de 4 points, le logement peut générer un appel au changement de mois. Une forte fragilité ralentit aussi la croissance. L’ambulance donne la priorité aux appels les plus anciens, prend le patient à domicile puis revient à l’hôpital. Après quatre secondes actives de soins, le patient est compté comme soigné. Après 15 secondes actives sans prise en charge, l’appel est compté comme manqué. La pause arrête ces compteurs et les véhicules.

HealthService dans health.py partage service_tree et road_pose de routing.py. Un hôpital ne dépêche son ambulance que s’il peut admettre le patient. Une coupure de route ou de service annule les trajets devenus impossibles et remet le patient en attente. La sauvegarde conserve la fragilité, les appels et les patients hospitalisés avec leur durée de traitement restante. Les ambulances reprennent leurs missions au chargement depuis l’hôpital. Renderer.health_draws envoie le maillage de l’ambulance et les marqueurs à scene3d avec des transformations d’instances compactes. pick=False évite que les marqueurs interceptent la sélection.

Pour un test reproductible avec le bridge, utilisez une copie d’une ville sur deux rives avec des réserves d’eau et d’électricité et un logement à 4 points de fragilité. Utilisez key m et attendez un appel au changement de mois. Construisez avec key h puis key enter sur une case au bord d’une route à 18 étapes ou moins. Observez la prise en charge à domicile, le trajet retour, l’admission et la fin des soins. Rasez l’unique pont pour vérifier que les logements isolés perdent leur couverture.

## Dixième jalon — Écoles et bus scolaires

Appuyez sur **K** pour construire une **École** au bord d’une route reliée à la place de départ. Elle coûte 175 à construire et 6 par mois, et demande 2 unités d’électricité et 2 d’eau. Chaque école en service dispose de 32 places et d’un bus. Elle peut inscrire les élèves des logements situés à 20 étapes de route ou moins. Un logement occupé compte un élève par tranche de cinq habitants, arrondie au supérieur. Les logements les plus proches sont prioritaires. Si une école est pleine, une autre école accessible peut accueillir les élèves restants.

Appuyez sur **U** pour afficher la couverture scolaire. Le vert indique que tous les élèves sont inscrits ou qu’un logement couvert n’a pas d’élèves. L’orange signale des places manquantes, le rouge une adresse hors couverture et le bleu une école en service. Survolez un logement pour lire le nombre d’inscrits, la distance à l’école la plus proche et le bonus de croissance. Une inscription complète ajoute 2 à la croissance mensuelle, une inscription partielle ajoute 1. L’emploi, les réseaux et les autres conditions de la ville continuent de s’appliquer.

Le bus dessert à tour de rôle les logements ayant des élèves inscrits. Il s’arrête pour les faire monter, puis retourne à l’école. Il ralentit dans les bouchons. Le compteur comptabilise chaque élève déposé à l’école, y compris les trajets répétés. Une coupure de route ou de service supprime les inscriptions et tournées affectées. La sauvegarde conserve le compteur de trajets. Les inscriptions sont recalculées au chargement à partir des habitants et du réseau scolaire.

Education dans education.py partage service_tree et road_pose de routing.py. City.advance applique growth_bonus puis actualise les inscriptions après l’évolution de la population. Renderer.education_draws transmet les bus et les marqueurs de couverture à scene3d sous forme de transformations d’instances compactes. pick=False permet de sélectionner le terrain sous les marqueurs.

Pour un test reproductible avec le bridge, utilisez une ville avec des logements occupés sur les deux rives, de la réserve en eau et en électricité et une marge de croissance. Utilisez key u pour afficher la couverture. Construisez avec key k puis key enter sur une case en bord de route à 20 étapes ou moins des logements. Vérifiez les inscriptions, attendez un trajet complet du bus et comparez la croissance du mois suivant avec celle de la même sauvegarde sans école. Rasez l’unique pont pour vérifier que les logements isolés perdent leur couverture.

## Onzième jalon — Transports en commun et barre bitmap

Survolez le bandeau Outils à droite pour ouvrir le panneau. Le panneau se superpose à la carte avec un cadrage fixe et se replie quand le pointeur le quitte. Tab permet de l’épingler ou de le libérer. La barre latérale sépare les outils de construction des vues, de la pause et de la création d’une ville. Survolez une icône pour lire son libellé et son raccourci. L’outil ou la vue active est mis en évidence. Les raccourcis clavier et la construction au centre avec Entrée restent disponibles.

Posez des arrêts au bord d’une route connectée avec **D**. Sélectionnez **N** puis choisissez deux arrêts différents comme terminus. La ligne suit le plus court trajet routier et dessert les arrêts intermédiaires qu’elle longe. Un arrêt coûte 22 à construire et 1 par mois. Une ligne coûte 65 à ouvrir et 6 par mois, fait circuler deux bus et peut transporter 120 navetteurs. Les bus s’arrêtent aux arrêts et ralentissent dans les bouchons. Une coupure suspend la ligne jusqu’au rétablissement d’un itinéraire. La suppression d’un terminus retire ses lignes.

Appuyez sur **J** pour voir les itinéraires en vert, les arrêts desservis en bleu et les arrêts non desservis en rouge. Le sélecteur indique les terminus et le nombre de voyageurs. L’icône de corbeille dans cette vue retire la ligne sélectionnée. Appuyez sur **T** pour comparer la circulation et les files d’attente. Un navetteur peut prendre le bus si son logement et son commerce se trouvent à trois étapes de route ou moins de deux arrêts différents de la même ligne, dans la limite des places disponibles. Les bus eux-mêmes comptent dans la charge des routes.

Transit dans transit.py utilise la recherche routière commune pour trouver l’itinéraire et les zones accessibles à pied. Traffic.sync attribue les places avant de générer les voitures particulières et ajoute la charge des bus. ui.data conserve les terminus et le jeu reconstruit les itinéraires et la fréquentation au chargement. Renderer.transit_draws affiche les bus par instanciation dans scene3d. Toolbar.draw utilise ui.sprite avec part pour sélectionner une case de l’atlas PNG, puis ui.mouse sur le canevas pour détecter les clics. Les libellés passent par la même table de langue que le reste de l’interface.

Pour vérifier sous Vulkan avec le bridge, ouvrez une ville où logements et commerces occupent des rives opposées, avec un seul pont saturé. Capturez le trafic, posez des arrêts près des deux quartiers et reliez-les, puis comparez le trafic sur le pont. Coupez et réparez le pont pour vérifier la suspension et la reprise automatique.

## Douzième jalon — Industrie et fret

Sélectionnez **A** pour construire une usine le long d’une route reliée à la place de départ. Glissez sur les emplacements constructibles le long de la route pour créer une zone industrielle. Chaque usine coûte 110 à construire et 4 par mois, et demande 3 unités d’électricité et 2 d’eau. Une usine en service fabrique jusqu’à 10 unités par mois et en stocke jusqu’à 30. Elle dispose d’un camion qui transporte jusqu’à 6 unités par trajet.

Les camions approvisionnent les commerces par la route. Ils privilégient le stock prévisionnel le plus bas et départagent les commerces à égalité selon la distance routière. Un commerce stocke jusqu’à 12 unités et en vend jusqu’à 4 par mois lorsqu’il est ouvert. Chaque unité vendue rapporte 2 à la ville. Les camions reviennent à l’usine après déchargement. Les bouchons ralentissent les livraisons, et les camions contribuent eux-mêmes à la charge routière. Si une coupure interrompt un trajet, le chargement retourne au stock de l’usine si celle-ci existe encore.

Appuyez sur **R** pour suivre le fret. L’orange indique les trajets des camions, le bleu les usines en service, le vert les commerces approvisionnés, et le rouge les commerces vides ou les usines à l’arrêt. Le panneau latéral indique la production et les ventes du dernier mois, le cumul des livraisons et le fret en transit. Survolez une usine ou un commerce pour lire son stock. Le bandeau supérieur regroupe les chiffres de la ville. La construction et les vues ont chacune leur groupe dans le panneau latéral, ce qui dégage la hauteur de la carte.

Freight dans freight.py utilise service_tree et road_pose de routing.py. Le module réserve les places dans le stock du commerce avant le départ, pour éviter les livraisons au-delà de sa capacité. La sauvegarde enregistre les stocks et les livraisons, en recréditant le fret en transit à son usine pour permettre un nouveau départ au chargement. Renderer.freight_draws instancie un maillage de camion partagé dans scene3d. L’interface ancre begin_overlay à la scène et utilise sprite pour afficher l’atlas bitmap.

Pour un test reproductible avec le bridge, partez d’une ville alimentée en eau et en électricité, avec des commerces sur une rive. Construisez une usine sur l’autre rive avec key a puis key enter, et activez key r. Attendez la première production mensuelle, puis suivez un camion sur le pont. Vérifiez que le stock du commerce augmente à la livraison et que les ventes apparaissent au mois suivant. Coupez puis réparez l’unique pont pour vérifier l’arrêt et la reprise des trajets, et inspectez le panneau latéral et la carte en mode Présentation.

## Treizième jalon — Trains de voyageurs et de fret

Glissez avec **Q** pour poser des voies, y compris sur les routes et au-dessus de l’eau. Une case de voie coûte 14 à terre, 36 sur l’eau et 1 par mois. Sur un passage à niveau, le bulldozer retire d’abord la voie. Construisez les gares avec **Y** au bord d’une route et sur une case voisine des rails. Une gare coûte 145, consomme 2 unités d’électricité et coûte 5 par mois. Avec **Z**, choisissez deux gares différentes pour ouvrir une ligne à 95, puis 8 par mois. Utilisez **X** pour voir le réseau et la corbeille pour retirer la ligne sélectionnée.

Chaque ligne active peut accueillir jusqu’à 220 navetteurs dont le logement et le commerce sont à cinq étapes de route ou moins des gares opposées. Le train est attribué avant le bus puis la voiture. Les usines et commerces dans ces zones peuvent expédier jusqu’à 12 marchandises par trajet ferroviaire. Un seul train de fret peut réserver une ligne à la fois. Les camions prennent en charge les livraisons éligibles lorsque la ligne est occupée. Le train utilise les mêmes stocks et réservations que le fret routier. Une coupure de voie suspend les deux services et une réparation les rétablit. Le vert indique une voie active, le bleu une gare desservie et le rouge une gare non desservie.

Rail dans rail.py parcourt les voies construites séparément du graphe routier. La recherche routière commune calcule les zones autour des gares. City.rail enregistre les voies et les terminus, puis reconstruit les itinéraires au chargement. Le fret sauvegarde les marchandises en transit dans le stock de leur usine pour pouvoir les réexpédier. Renderer.rail_draws affiche les trains et les marqueurs avec les instances compactes de scene3d.

Pour vérifier sous Vulkan avec le bridge, préparez deux gares alimentées, un pont ferroviaire et une usine sur la rive opposée aux commerces. Utilisez key z pour sélectionner les gares et key x pour afficher le réseau. Vérifiez le transfert des navetteurs vers le train et la livraison de fret. Retirez une travée ferroviaire en gardant le pont routier intact, puis reconstruisez-la pour vérifier la reprise.

## Jalons quatorze à seize — Budget, qualité de vie et scénarios

Appuyez sur **F4** pour ouvrir les comptes municipaux. Le dernier relevé distingue les impôts, les recettes des commerces, les dépenses de fonctionnement et le remboursement. L’historique affiche les derniers soldes. Dans cette vue, l’icône d’emprunt verse 500 à la trésorerie puis programme dix mensualités de 55. Un seul prêt peut être en cours. Les constructions et les nouvelles lignes sont payées immédiatement.

Construisez un **Centre de loisirs (F3)** pour 135 et affichez la **Qualité de vie (F2)**. Le centre demande une route reliée, 2 unités d’électricité et 1 d’eau, avec un entretien de 6 par mois. Il dessert les logements à huit étapes de route ou moins. Les parcs comptent jusqu’à trois cases de distance. Le score résidentiel tient aussi compte des réseaux, de l’école, de la couverture médicale et de sécurité, de la criminalité et de la pollution. À partir de 78, le logement gagne un point de croissance. La moyenne de la ville est pondérée par les habitants.

Choisissez un scénario sur l’écran d’accueil illustré. Tous demandent la population choisie et deux rives habitées. **Ville classique** reprend cet objectif. **Budget équilibré** demande aussi trois mois sans déficit et une trésorerie de 500. **Ville agréable** demande une qualité de vie de 72 et un objectif d’inscriptions scolaires. **Corridor ferroviaire** demande des navetteurs en train et 24 marchandises livrées par rail. Chaque scénario a son budget de départ. Désactivez la vue d’un service pour voir le suivi détaillé des objectifs dans le panneau latéral.

## Sauvegardes et gestion automatique

L’écran d’accueil illustré et l’icône d’archives du panneau latéral donnent accès aux villes sauvegardées. **F9** enregistre une version et **F7** ouvre la liste. Sélectionnez une version puis cliquez sur Charger ou appuyez sur Entrée. Le script utilise ui.save, ui.saves et ui.load pour stocker les versions dans les données d’Evisto, associées au chemin de la présentation. ui.data conserve séparément la ville courante avec la présentation. Conservez le même chemin pour retrouver la liste des versions.

L’icône de robot ou **F8** active la gestion automatique. Ce mode ajuste les impôts et prend au plus une décision de construction par mois simulé. Il peut relier les rives, construire les réseaux d’eau et d’électricité, les services essentiels, des commerces, des logements et certains équipements. Il garde une réserve pour les constructions. Le joueur conserve les démolitions, les emprunts et le tracé des lignes. Vous pouvez construire à la main pendant que le mode tourne. La pause arrête la simulation. La sauvegarde enregistre ce réglage.

Pour vérifier avec le bridge depuis l’accueil, fondez une ville, activez F8 et attendez la première construction automatique. Sauvegardez avec F9, changez le mode de gestion, puis utilisez F7 et Entrée pour charger la version. Vérifiez que le mois précédent, le budget et le mode de gestion sont restaurés.
