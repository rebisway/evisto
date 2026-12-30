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
