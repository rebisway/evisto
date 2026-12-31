# Bourgade — Build a city on a large terrain

Open Bourgade from the GPU examples menu and allow scripts. Choose 128, 512 or 2,048 tiles per side and a target of 200, 400 or 800 residents. The defaults are 512 tiles and 400 residents.

Pan with the arrow keys and zoom with the wheel. Keys 1 through 5 choose roads, houses, shops, parks and demolition. Click to build, or drag to extend a road. Enter builds at the camera focus.

Extend the starting road to the other bank. A road tile on water becomes a bridge span. Place houses beside connected roads on both banks and build shops to provide jobs. A full house has 40 residents and a connected and powered shop provides 80 jobs. The city grows each month. The objective requires residents served by the road network on both banks.

## Code layout

| Module under packages/bourgade | Responsibility |
| --- | --- |
| terrain.py | Deterministic river generation and 16 × 16 chunks |
| city.py | Road connectivity, costs, budget, jobs and population growth |
| renderer.py | Geometry, shader, camera and tile picking |
| game.py | Input, menus, simulation time and persistence |

The widget instantiates Game and calls draw. Terrain computes tiles on demand. Renderer.draw loads up to four meshes per frame and releases meshes that leave the visible neighborhood.

    if chunk in self.handles:
        ui.mesh_update(self.handles[chunk], vertices)
    else:
        self.handles[chunk] = ui.mesh_upload(vertices)

The buffer holds eight float32 values per vertex: XYZ position, XYZ normal and UV. The shader uses UV.x as a material index so terrain, roads and buildings can share one mesh per chunk. Construction invalidates only the affected chunks.

Camera.look supplies eye and target to scene3d. With hover=True, Evisto returns a world-space point and the pointer button state. Game.draw converts the X and Z coordinates to a tile. The cursor mesh uses pick=False to avoid intercepting selection. The line function fills in skipped cells during dragging to keep roads connected.

ui.dt gives elapsed seconds. Three active seconds advance the simulation by one month. ui.data saves occupied tiles, residents, the budget and the last saved camera position with the presentation. Terrain and meshes are regenerated when the presentation opens. This milestone uses grid rules for construction. The Physics section of Python-API shows how to add bodies for effects such as demolition debris.

## Reproduce the Vulkan check

From PowerShell at the Evisto workspace root:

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

The bridge opens a disposable copy. The reported folder contains the screenshot and the runtime log.

## Milestone two — Commutes, queues and the traffic view

Build homes on one bank and shops on the other. Press **T** or click **Traffic view**. Green indicates free flow, amber indicates a busy road, and red indicates congestion. Hover over a road tile to read its demand and queued vehicles. Removing a road segment invalidates the routes that use it. The game finds reachable shops again and respects their available jobs.

Traffic.routes in traffic.py searches the road network from each occupied home and reserves jobs in shops. Demand sums the commuters whose routes use each tile. Bridges have lower capacity. The visible cars represent groups of commuters. They slow down under load, follow the car ahead and wait when the next lane is blocked.

Renderer.traffic_draws uploads one car mesh with mesh_upload. Each frame, it gives scene3d a transforms buffer containing X, Y, Z, scale and an XYZW quaternion per instance. Vehicles and traffic indicators use pick=False so the pointer can still pick the road. Roads and bridge railings stay in their chunk meshes, updated only when construction changes the connections.

To try the traffic view in Vulkan with bridge.ps1, prepare a city with powered homes and shops on opposite banks and have the bridge open a copy with open {project}. In the earlier verification script add key t after the first wait in presentation mode, then wait 120 and shot {out}/traffic.png. The only bridge should turn red once its demand exceeds capacity.

## Milestone three — Power and distribution

Build a **Solar Plant (7)** for 12 units (140 to build, 4 per month) or a **Thermal Plant (8)** for 36 units (280 to build, 9 per month). Place plants on dry land. Roads and bridge spans include a conduit. Drag with **Power Line (6)** to connect a plant or cross dry land without building a road. Homes and shops draw power from an adjacent tile and still need road access.

Press **P** to see distribution. Cyan means powered, amber means insufficient capacity, and red means no connected source. Hover for tile status, building demand or plant output. The header shows production and demand served. **T** switches to traffic. Homes draw 1 unit and have priority over shops, which draw 3. Shops need power to provide jobs, and homes grow with power, road access and available jobs. Population falls gradually during outages. Older saves retain their population and buildings on load. Add power to resume growth.

PowerGrid.rebuild in power.py walks built conductors by connected component. Each circuit allocates its own production and each building uses one circuit. City.update_utilities runs after placement or demolition and marks affected chunks. City.advance and Traffic.routes use the resulting service state. ui.data saves lines and plants as ordinary tiles. The game regenerates the grid when opening a save.

Renderer.utility_draws uploads one marker mesh per status with ui.mesh_upload. It submits visible instances to scene3d with packed float32 XYZ, scale and XYZW quaternion. pick=False keeps markers from intercepting construction. Renderer.close releases the handles with ui.mesh_release.

For a Vulkan check, open a disposable copy with the bridge script above. Build a home and shop beside a road and use key p to show distribution. Capture red markers before adding a solar plant and cyan after connection. Add load until a building turns amber. Add thermal capacity and check that all loads are served and the city grows on the next month.

## Milestone four — Water distribution

Build a **Pumping Station (0)** on dry land sharing an edge with the river. It costs 160 to build and 5 per month. A station draws 2 units of electricity and produces 24 units of water. Roads and bridge decks carry water. Drag **Water Pipe (9)** over dry ground to connect separated sections. A pipe costs 8 to build and 1 per month.

Press **W** for distribution. Blue means supplied, amber means insufficient capacity, and red means no working source. Hover to inspect a tile or check whether a pump needs electricity. Homes draw 2 units of water and shops draw 3. Homes have priority. Housing growth and shop jobs require road access, electricity and water. Existing cities keep their residents on load. Add pumps before advancing the simulation to avoid a decline.

WaterGrid in water.py passes powered river intakes to UtilityGrid in utilities.py. Each circuit allocates its own output. City.update_utilities recalculates electricity first, then water, when a tile changes. Stations and pipes are ordinary saved tiles. Both overlays use the same scene3d instance format. pick=False keeps markers from intercepting construction.

For a Vulkan check, open a powered city with the bridge script above. Use key w to inspect the dry network. Focus the camera on a free riverbank tile next to a road, then use key 0 and key enter to build a station. Confirm the blue network and the return of jobs and growth. Remove the station with key 5 and key enter and verify that supply drops to zero. To see amber, increase demand beyond 24 units before adding a second station.

## Milestone five — Sewers, treatment and pollution

Use **E** to place a **Treatment Plant** on dry ground. It costs 210 to build and 7 per month, draws 4 units of electricity, and treats up to 32 units of wastewater. Roads and bridge decks include a sewer. Drag **S** to lay standalone sewer segments over dry land. A segment costs 10 to build and 1 per month.

Homes supplied with water generate 2 units of wastewater, and shops generate 3. Treatment circuits serve homes first. Untreated buildings discharge onto their own tile and within two tiles by street-grid distance. Overlapping discharges add together. Low, moderate and high pollution subtract 2, 4 and 8 from monthly housing growth respectively. High pollution can reduce the population even when jobs and utilities are available. The map reflects current discharges and clears immediately when treatment takes over.

Press **O** for the pollution view. The header shows treated and discharged volumes and installed working capacity. Yellow, amber and red show increasing pollution. A green marker identifies a working plant on a clean tile. Hover over homes to inspect the growth penalty or over a plant to see its output and whether it needs power.

SewageGrid in sewage.py reuses UtilityGrid with water service as the load filter. City.update_utilities resolves electricity, then drinking water, then wastewater. SewageGrid accumulates pollution only around untreated buildings. Both the allocation and pollution map are rebuilt from saved tiles. Renderer.pollution_draws uses mesh_upload and scene3d GPU instances for the visible markers. pick=False keeps markers from intercepting construction.

For a Vulkan check, open a powered and watered city in the bridge. Use key o and capture the untreated district. Focus the camera on a free dry tile next to a road, then use key e and key enter to build a plant. Verify that discharges fall, pollution clears, and housing growth recovers on the next month.

## Milestone six — Waste collection and sorting

Press **B** to build a **Sorting Center** beside a road connected to the starting square. It costs 190 to build and 6 per month, needs 3 units of electricity, and operates up to two trucks. Each truck can collect up to 8 units per trip. Every month, occupied homes produce 1 unit per 20 residents, rounded up, and open shops produce 2. Waste accumulates until a truck collects it.

Press **G** for the collection view. Green shows buildings on a collection route or an operating center. Amber shows a building with at least one truckload waiting. Red marks buildings without service or centers that cannot dispatch trucks. Hover over a building to read its stock and over a center to inspect its fleet. The header separates waiting waste, cargo in transit, cumulative sorted waste and trucks on route.

WasteCollection in waste.py builds a breadth-first tree over connected roads for each powered center. Dispatch gives priority to the largest accessible stock and uses distance to break ties. Trucks move on routes, slow on congested roads, pick up at the stop and add their load to the sorted total on return. Road cuts and outages cancel invalid trips and return their loads to the waiting stock when the original building still stands. The save records waiting waste and sorting totals. Cargo in transit is returned to the origin in the snapshot so trucks can start fresh from their centers on reload.

Renderer.waste_draws uploads one truck mesh and uses float32 instance transforms with scene3d for animated positions and headings. Waste markers use the same instance format. Both use pick=False to keep construction targets selectable.

For a Vulkan check, open a city that spans the river using the bridge script above. Enable the collection view with key g, focus an empty tile beside a powered road, then use key b and key enter to build a center. Check that trucks travel and the sorted counter increases. Demolish the only bridge with the bulldozer and verify that disconnected buildings turn red. Rebuild the span to restore their service.

## Milestone seven — Fires and emergency response

Press **C** to build a **Fire Station** beside a road connected to the starting square. It costs 220 to build and 7 per month, and requires 3 units of electricity and 2 units of water. Each operational station has one engine. Press **F** to see road coverage. Green is within 9 road steps, amber is 10–18 steps, and red is outside coverage. Hover over a building to see its distance or over a station to check its readiness. Coverage shows reachability. A busy engine or traffic congestion can delay an intervention.

Incidents can start when a month advances in an occupied home or an open shop. A burning home stops growing and a burning shop temporarily closes. An engine drives to the incident, fights the fire on arrival and returns to its station. A fire still burning after 9 active seconds can spread to one neighboring building. After 17 active seconds it destroys its building. Pausing stops the response and fire timers. The view tracks active fires, engines out, buildings saved and buildings lost.

FireService in fire.py shares the road search in routing.py with waste collection. service_tree limits the search to 18 road steps. Dispatch chooses an available station by road distance, prioritizing older incidents. Renderer.fire_draws uses mesh_upload and scene3d with instance transforms for the engine, animated flames, smoke and spray. The coverage markers use pick=False. ui.data preserves incident ages and totals, and the game dispatches engines again on reload.

For a reproducible bridge check, prepare a copy of a powered and watered city and build a station with key c, then key enter at an empty roadside tile. Enable key f. In the harness for that copy, call game.city.fire.ignite(game.city, cell) on an existing covered home, then on one outside the 18-step range. Wait for the first engine to arrive and extinguish the fire. Leave the uncovered fire burning for at least 17 active seconds and verify that the building is lost.

## Milestone eight — Crime and police patrols

Press **I** to build a **Police Station** beside a road connected to the starting square. It costs 200 to build and 7 per month, and requires 3 units of electricity. An operational station runs one patrol car with a range of 16 road steps. The car rotates through reachable addresses, prioritizes open calls when leaving the station and slows down on congested roads. It can also resolve a call encountered at a routine stop.

Press **L** for the security view. Gray indicates low risk outside patrol coverage, green low risk with coverage, amber moderate risk, red high risk or an open call, and blue an operational station. Hover over a building to see its risk from 0 to 10 and road distance. Hover over a station for its status.

Each month, occupied homes and open shops outside patrol coverage gain 2 risk points. Covered or inactive buildings lose 2. A monthly check can open a call at a building with at least 5 risk points. A resolved call removes 4 points. If a call is still open after 14 active seconds, it counts as missed and adds 2 points. Routine visits reduce risk by 1. Housing loses one point of monthly growth for every 3 risk points. Pause stops the clocks and the patrols.

PoliceService in police.py shares service_tree and road_pose in routing.py with other city fleets. City.change_tile recalculates coverage after construction or demolition. The save keeps risk, open calls with their ages, and both totals. On reload, patrols start from the station. Renderer.police_draws uploads one car mesh with mesh_upload, then sends its transforms and coverage markers to scene3d. pick=False keeps markers from intercepting construction.

For a reproducible bridge check, prepare a copy of a city on both banks with risk 4 at an occupied address and no station. Open security with key l, let a month pass, and verify that a call appears. Use key i and key enter on a powered roadside tile within 16 steps. Verify that a patrol travels, closes the call, and lowers risk. Remove the only bridge and confirm the isolated address loses coverage.

## Milestone nine — Hospitals and ambulance transport

Press **H** to build a **Hospital** beside a road connected to the starting square. It costs 260 to build and 9 per month, and requires 4 units of electricity and 3 of water. Each operational hospital has two beds and one ambulance, with coverage up to 18 road steps. Press **M** for the medical view. Gray indicates no road coverage, green indicates coverage, amber indicates elevated health strain, red indicates an open call, and blue indicates an operational hospital. Hover over a home to check its condition and road distance, or over a hospital to see bed occupancy.

Occupied homes gain health strain when they lack medical coverage or drinking water, or have moderate to severe pollution. Coverage reduces strain each month. Starting at 4 points, a home can generate a call in the monthly update. High strain also slows housing growth. Ambulances prioritize older calls, travel to the home, pick up the patient and return to the hospital. After four active seconds of inpatient care, the patient is counted as treated. A patient who waits 15 active seconds for pickup is counted as missed. Pausing stops these timers and the vehicles.

HealthService in health.py shares service_tree and road_pose in routing.py. A hospital dispatches only if it can admit the patient. A route or utility outage cancels invalid trips and reopens the case. The save keeps strain, calls and admitted patients with their remaining treatment time. Trips restart after loading. Renderer.health_draws sends an ambulance mesh and map markers to scene3d with packed instance transforms. pick=False keeps markers from intercepting construction.

For a reproducible bridge check, start with a copy of a city on both banks, with spare power and water and a home at 4 strain. Use key m and wait for a monthly call, then use key h and key enter at a roadside tile within 18 steps of the home. Observe the trip to the patient, the return, admission and treatment. Remove the only bridge with the bulldozer and verify that the isolated homes lose coverage.

## Milestone ten — Schools and school buses

Press **K** to build a **School** beside a road connected to the starting square. It costs 175 to build and 6 per month, and requires 2 units of electricity and 2 of water. Each operational school has 32 seats and one bus. It can enroll pupils from homes within 20 road steps. Each occupied home generates one pupil per five residents, rounded up. Nearby homes enroll first and a second reachable school can take pupils when the first is full.

Press **U** for school coverage. Green indicates full enrollment or a covered home with no pupils, amber indicates missing seats, red indicates no operational school within range, and blue indicates an operational school. Hover over a home to see how many pupils are enrolled, its distance to the nearest school and the growth bonus. Full enrollment adds 2 to monthly housing growth, partial enrollment adds 1. Jobs, utilities and other city conditions still apply.

The bus takes turns visiting homes with enrolled pupils. It stops for boarding, then returns to school. It slows under road congestion. The trip counter counts pupils delivered to school, including repeat journeys. A road cut or service outage removes affected assignments and bus trips. The save keeps the trip counter, and enrollment is rebuilt from the population and school network on reload.

Education in education.py shares service_tree and road_pose in routing.py. City.advance uses growth_bonus and recalculates enrollment after the population changes. Renderer.education_draws submits the school buses and coverage markers to scene3d with packed instance transforms. pick=False keeps markers from intercepting construction.

For a reproducible bridge check, start on a city with occupied homes on both banks, spare water and power, and room to grow. Use key u to inspect school coverage. Use key k and key enter focused on a powered roadside tile within 20 steps of the homes. Confirm enrollment, wait for a completed bus trip, and compare the next month’s growth against the same snapshot with the school removed. Remove the only bridge to verify that the isolated homes lose coverage.

## Milestone eleven — Public transit and bitmap toolbar

Hover over the narrow Tools strip on the right to open the sidebar. The panel opens over the map at a fixed camera framing and folds away when the pointer leaves it. Press Tab to pin or unpin it. The bitmap sidebar groups construction tools separately from map views, pause and new city. Hover to reveal the localized label and shortcut. The highlighted tile shows the current tool or view. The keyboard shortcuts and Enter to build at the camera focus still work.

Build bus stops beside connected roads with **D**. Select **N** and choose two different stops as termini. The line follows the shortest connected road and serves the intermediate stops it passes. A stop costs 22 to build and 1 per month. A line costs 65 to open and 6 per month, runs two buses and can carry 120 commuters. Buses pause at stops and slow down with traffic. A road cut suspends the line until a route is available again. Removing a terminus removes its lines.

Press **J** to see green corridors, blue served stops and red unserved stops. The line selector shows termini and ridership. Use the trash icon in this view to remove the selected line. Press **T** to compare traffic and queue counts. A commuter can switch to a bus when the home and shop are within three road steps of different stops on the same line, provided seats remain. Each corridor adds a small road load for the buses themselves.

Transit in transit.py uses the shared road search to find the corridor and walking catchments. Traffic.sync assigns bus seats before generating private traffic and adds the bus load to the road demand. ui.data stores only line endpoints. Bus schedules and ridership are rebuilt from the road graph on load. Renderer.transit_draws instances one bus mesh with scene3d. Toolbar.draw uses ui.sprite with part to select a tile in the PNG atlas, and uses ui.mouse on the canvas to detect clicks. It looks up almost all labels through the same language table as the rest of the interface.

To verify in Vulkan with the bridge, open a city that has homes and shops on opposite banks and one congested bridge. Capture the traffic view, build stops near both sets of buildings and connect them, then compare the bridge in the traffic view. Cut and repair the bridge to verify suspension and automatic recovery.

## Milestone twelve — Industry and freight

Select **A** to build a factory beside a road connected to the starting square. Drag along suitable roadside tiles to create an industrial district. Each factory costs 110 to build and 4 per month, and requires 3 units of electricity and 2 of water. An operational factory makes up to 10 units per month and holds up to 30. Each factory runs one truck carrying up to 6 units per trip.

Trucks use the road network to supply shops. They favor the lowest projected inventory and use road distance to break ties. A shop stores up to 12 units and sells up to 4 per month while open, adding 2 to the city budget per unit sold. Trucks return to their factories after unloading. Congestion slows deliveries, and trucks themselves contribute to road load. If a road cut interrupts a trip, its cargo goes back into the factory stock if that factory still exists.

Press **R** to inspect freight. Orange marks truck routes, blue operational factories, green stocked shops, and red empty shops or factories out of service. The sidebar shows production and sales for the last month, cumulative delivered goods and current cargo in transit. Hover on a factory or shop to check inventory. The header holds the city-wide metrics. Construction and view controls have their own labeled groups in the sidebar, leaving the full map height for the scene.

Freight in freight.py uses service_tree and road_pose in routing.py. It reserves space at the shop before dispatch, so two trucks cannot overfill it. The snapshot keeps inventories and cumulative deliveries, crediting any cargo in transit back to its factory for redispatch on reload. Renderer.freight_draws instances a shared truck mesh in scene3d. The interface anchors begin_overlay to the scene and uses sprite for the bitmap atlas.

For a reproducible bridge check, start in a powered, watered city with shops on one bank and build a factory on the other with key a and key enter. Select key r. Wait for one monthly production cycle, then watch a truck cross the bridge. Verify that delivered goods enter the shop and that sales appear on a following month. Cut and repair the only bridge to check that dispatch stops and resumes, and inspect the sidebar and map at presentation size.

## Milestone thirteen — Passenger rail and freight rail

Drag **Q** to lay track, including on road tiles and over water. A track tile costs 14 on land, 36 over water and 1 per month. At a road crossing the bulldozer removes the track first. Build stations with **Y** beside a road and one edge from the track. A station costs 145, uses 2 units of electricity and costs 5 per month. Select **Z** and choose two different stations to open a line for 95, with 8 per month in upkeep. Use **X** for the rail network and the trash icon to remove the selected line.

Each active line assigns up to 220 commuters whose homes and workplaces are within five road steps of opposite stations. Rail riders are assigned before bus riders and car commuters. Factories and shops in the same catchments can send up to 12 items per freight trip. Only one freight train can reserve each line at a time. Road trucks take eligible loads when the rail corridor is busy. Freight cargo uses the same inventories and dispatch reservations as road freight. Cutting the track suspends both services. Repair restores the line. In the network view, green means active track, blue a served station and red an unserved station.

Rail in rail.py searches the sparse track graph separately from the road graph. It uses shared road routing to build station catchments. City.rail stores the tracks and termini, and rebuilds routes on reload. Freight saves outstanding cargo back at its factory so it can be sent again. Renderer.rail_draws sends train cars and overlays to scene3d with packed instance transforms.

For a reproducible bridge check, prepare two powered stations, a rail crossing and a factory across the river from shops. Use key z to select both stations and key x to show the network. Check that commuters switch to rail and a train delivers freight. Remove one rail span while leaving the road bridge intact. Verify that only the rail line suspends and that rebuilding the span restores it.

## Milestones fourteen to sixteen — Budget, quality of life and scenarios

Press **F4** for the municipal accounts. The last monthly statement breaks down taxes, retail revenue, operating costs and repayment. The history shows recent operating balances. In this view the loan icon provides 500 immediately and schedules ten monthly payments of 55. You can have one loan outstanding. Construction and line-opening costs are paid immediately from the treasury.

Build a **Community Center (F3)** for 135 and open **Quality of life (F2)**. A center needs a connected road, 2 units of power and 1 of water. Its upkeep is 6 per month. It serves homes within eight road steps. Parks count within three grid steps. The household score also reflects utilities, education, medical and safety coverage, crime and pollution. A score of at least 78 adds one point to housing growth, and the city average is weighted by residents.

Choose a scenario on the illustrated welcome screen. Every scenario requires the chosen population and inhabited banks. **Classic city** has the original objective. **Balanced budget** also asks for three nonnegative months and a treasury of 500. **Livable city** asks for a quality score of 72 and a school enrollment target. **Rail corridor** asks for passenger demand and 24 goods delivered by rail. Each has a starting budget. With no service view active, the sidebar shows the scenario checklist.

## Save versions and automatic management

The illustrated menu and the sidebar archive button open saved cities. **F9** makes a named version, and **F7** opens the version list. Select the version and choose the load icon or press Enter. The script uses ui.save, ui.saves and ui.load for versioned saves in Evisto’s data folder, keyed to the presentation path. ui.data keeps the current city separately with the presentation. Keep the presentation at the same path to retain access to its version list.

Use the robot icon or **F8** to toggle automatic management. The mode adjusts taxes and makes at most one construction decision per simulated month: it can build a road connection, water and power utilities, essential services, shops, homes and some amenities. It keeps a cash reserve for construction and leaves demolition, loans and transit alignment to the player. You may build manually while it runs, and the pause button stops the simulation. The saved version includes this setting.

For a bridge check from the welcome screen, found a city, toggle F8, and wait for the first automatic build. Save with F9, change the management mode, then use F7 and Enter to load the version. Verify that the earlier month, city budget and management mode are restored.
