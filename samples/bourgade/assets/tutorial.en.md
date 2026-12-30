# Bourgade — Build a city on a large terrain

Open Bourgade from the GPU examples menu and allow scripts. Choose 128, 512 or 2,048 tiles per side and a target of 200, 400 or 800 residents. The defaults are 512 tiles and 400 residents.

Pan with the arrow keys and zoom with the wheel. Keys 1 through 5 choose roads, houses, shops, parks and demolition. Click to build, or drag to extend a road. Enter builds at the camera focus.

Extend the starting road to the other bank. A road tile on water becomes a bridge span. Place houses beside connected roads on both banks and build shops to provide jobs. A full house has 40 residents and a connected shop provides 80 jobs. The city grows each month. The objective requires residents served by the road network on both banks.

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
