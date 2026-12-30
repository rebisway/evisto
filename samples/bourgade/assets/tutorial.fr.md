# Bourgade — Un jeu de gestion sur un grand terrain

Ouvrez Bourgade dans les exemples GPU et autorisez le script. Choisissez un terrain de 128, 512 ou 2 048 cases de côté et un objectif de 200, 400 ou 800 habitants. Les valeurs par défaut sont 512 cases et 400 habitants.

Les flèches déplacent la caméra et la molette règle le zoom. Les touches 1 à 5 sélectionnent route, maison, commerce, parc et démolition. Cliquez pour construire ou glissez pour prolonger une route. Entrée construit au centre de la caméra.

Prolongez la route de départ jusqu’à l’autre rive. Une route posée sur l’eau crée une travée de pont. Construisez des maisons le long du réseau sur les deux rives et des commerces pour fournir des emplois. Une maison pleine héberge 40 habitants, un commerce relié fournit 80 emplois. La ville croît chaque mois et l’objectif exige des habitants desservis sur chaque rive.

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

Pour éprouver la vue sous Vulkan avec bridge.ps1, préparez une ville avec quelques maisons et commerces sur des rives opposées, puis faites ouvrir la copie par open {project}. Dans le script de vérification ci-dessus, ajoutez key t après le premier temps d’attente en mode Présentation, puis wait 120 et shot {out}/trafic.png. Le pont unique doit passer au rouge dès que sa demande dépasse sa capacité.
