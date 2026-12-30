"""Evisto controls and the bridge from frame time to city months."""

import math
from .city import City, COSTS
from .power import LOAD, OUTPUT
from .renderer import Camera, Renderer
from .terrain import GOALS,SIZES
from .traffic import Traffic

SAVE = "bourgade_city_v2"
TOOLS = tuple(COSTS)

TEXT = {
    "Bourgade":"Bourgade", "Map size":"Taille du terrain", "Population goal":"Objectif de population",
    "Found city":"Fonder la ville", "New city":"Nouvelle ville", "Cancel":"Annuler",
    "Start a new city? This replaces the current city after confirmation.":
        "Créer une ville ? La ville actuelle sera remplacée après confirmation.",
    "Road":"Route", "Home":"Maison", "Shop":"Commerce", "Park":"Parc", "Bulldoze":"Raser",
    "Paused":"En pause", "Pause":"Pause", "Resume":"Reprendre", "Tax %":"Impôts %",
    "Arrow keys: pan | Wheel: zoom | Click to build, drag roads | Enter: build at camera focus":
        "Flèches : déplacer | Molette : zoom | Clic : construire, glisser pour tracer | Entrée : construire au centre",
    "Connect both banks. Power homes and shops to grow your city.":
        "Reliez les deux rives. Alimentez les logements et les commerces pour faire grandir la ville.",
    "Objective reached":"Objectif atteint", "Banks linked":"Rives reliées", "Banks separate":"Rives séparées",
    "Residents":"Habitants", "Jobs":"Emplois", "Treasury":"Trésorerie", "Month":"Mois", "Cash flow":"Solde",
    "Bridge":"Pont", "Cost":"Coût", "outside":"Hors du terrain", "protected":"Place de départ protégée",
    "empty":"Cette case est vide", "occupied":"Cette case est occupée", "extend":"Prolongez une route existante",
    "water":"Construisez sur la terre ferme", "access":"Il faut une route reliée sur terre ferme",
    "funds":"Fonds insuffisants", "Out of bounds":"Hors limites",
    "Traffic view (T)":"Vue trafic (T)", "Hide traffic (T)":"Masquer le trafic (T)",
    "Commuters":"Navetteurs", "Queued vehicles":"Véhicules en attente", "Demand":"Demande",
    "Green: free | Amber: busy | Red: congested":"Vert : fluide | Orange : chargé | Rouge : saturé",
    "Power view (P)":"Vue électrique (P)", "Hide power (P)":"Masquer l’électricité (P)",
    "Power Line":"Ligne électrique", "Solar Plant":"Centrale solaire", "Thermal Plant":"Centrale thermique",
    "Electricity":"Électricité", "Supply":"Production", "Served":"Charge alimentée", "Output":"Puissance",
    "No supply":"Hors tension", "Capacity shortage":"Capacité insuffisante", "Powered":"Alimenté",
    "Cyan: powered | Amber: shortage | Red: no supply":
        "Cyan : alimenté | Orange : capacité insuffisante | Rouge : hors tension",
}
EN_ERRORS = {"outside":"Outside the map","protected":"Starting square is protected",
             "empty":"This tile is empty","occupied":"This tile is occupied",
             "extend":"Extend an existing road","water":"Build on dry land",
             "access":"Needs a connected dry road beside it","funds":"Not enough funds"}


def line(a,b):
    # Manhattan rasterization keeps a rapid diagonal drag connected by edges.
    x,z = a
    tx,tz = b
    while (x,z)!=b:
        if abs(tx-x)>=abs(tz-z) and x!=tx:
            x += 1 if tx>x else -1
        else:
            z += 1 if tz>z else -1
        yield x,z


class Game:
    def __init__(self):
        self.city = None
        self.renderer = Renderer()
        self.traffic = Traffic()
        self.traffic_view = False
        self.power_view = False
        self.camera = None
        self.aim = None
        self.stroke = None
        self.was_down = False
        self.setup = False
        self.size_index = 1
        self.goal_index = 1
        self.tool = 0
        self.paused = False
        self.elapsed = 0.
        self.notice = None

    def start(self,ui,city,saved=None):
        self.renderer.close(ui)
        self.city = city
        self.traffic = Traffic()
        self.power_view = bool(saved and saved.get("power_view"))
        self.traffic_view = bool(saved and saved.get("traffic_view")) and not self.power_view
        self.camera = Camera(city.terrain.start)
        if saved and saved.get("camera"):
            x,z,distance = saved["camera"]
            self.camera.move(x-self.camera.x,z-self.camera.z,city.terrain.size)
            self.camera.distance = max(15,min(48,distance))
        self.aim = self.stroke = self.notice = None
        self.was_down = self.paused = False
        self.elapsed = 0.
        self.setup = False

    def persist(self,ui):
        # ui.data is stored in the presentation. Keep only JSON values here:
        # occupied tiles, residents, budget, options and camera. GPU handles
        # are session resources and must be rebuilt after opening a save.
        snapshot = self.city.save()
        snapshot["camera"] = [self.camera.x,self.camera.z,self.camera.distance]
        snapshot["traffic_view"] = self.traffic_view
        snapshot["power_view"] = self.power_view
        ui.data[SAVE] = snapshot

    def options(self,ui,t):
        ui.text(t("Bourgade"))
        self.size_index = ui.combo(t("Map size"),self.size_index,[f"{n} × {n}" for n in SIZES])
        self.goal_index = ui.combo(t("Population goal"),self.goal_index,[str(n) for n in GOALS])
        ui.text(t("Connect both banks. Power homes and shops to grow your city."))
        if self.city is not None:
            ui.text(t("Start a new city? This replaces the current city after confirmation."))
        if (ui.button(t("Found city")) or ui.key("enter")) and ui.active():
            self.start(ui,City(SIZES[self.size_index],GOALS[self.goal_index]))
            self.persist(ui)
        elif self.city is not None and ui.button(t("Cancel")):
            self.setup = False

    def draw(self,ui):
        french = str(ui.lang).lower().startswith("fr")
        def t(text):
            return TEXT.get(text,text) if french else EN_ERRORS.get(text,text)
        if self.city is None:
            saved = ui.data.get(SAVE)
            if isinstance(saved,dict):
                self.start(ui,City(saved=saved),saved)
        if self.city is None or self.setup:
            self.options(ui,t)
            return
        city = self.city
        active = ui.active()
        dt = min(.1,max(0.,ui.dt()))
        changed = False
        if active:
            # Frame time keeps camera motion independent of the refresh rate.
            held = ui.key_down
            dx = held("right")-held("left")
            dz = held("up")-held("down")
            self.camera.move(dx*dt*14,dz*dt*14,city.terrain.size)
            zoom = ui.wheel()
            self.camera.distance = min(48,max(15,self.camera.distance-zoom*2))
            if ui.key("v"):
                changed = True
            for index in range(len(TOOLS)):
                if ui.key(str(index+1)):
                    self.tool = index
        ui.text(f"{t('Residents')} {city.population}/{city.goal}    |    {t('Jobs')} {city.jobs}    |    "
                f"{t('Treasury')} {city.cash}    |    {t('Cash flow')} {city.last_income:+d}    |    {t('Month')} {city.month}")
        ui.text(t("Objective reached" if city.won else "Banks linked" if city.crossed else "Banks separate"))
        self.tool = ui.combo(" ",self.tool,[f"{i+1}  {t(kind.title())}" for i,kind in enumerate(TOOLS)])
        prior_tax = city.tax
        city.tax = ui.slider(t("Tax %"),city.tax,0,20)
        changed = changed or prior_tax!=city.tax
        if ui.button(t("Resume" if self.paused else "Pause")) and active:
            self.paused = not self.paused
        ui.same_line()
        if ui.button(t("New city")) and active:
            self.setup = True
        ui.same_line()
        toggle = ui.button(t("Hide traffic (T)" if self.traffic_view else "Traffic view (T)"))
        if active and (toggle or ui.key("t")):
            self.traffic_view = not self.traffic_view
            if self.traffic_view:
                self.power_view = False
            changed = True
        ui.same_line()
        toggle = ui.button(t("Hide power (P)" if self.power_view else "Power view (P)"))
        if active and (toggle or ui.key("p")):
            self.power_view = not self.power_view
            if self.power_view:
                self.traffic_view = False
            changed = True
        self.traffic.sync(city)
        if active and not self.paused:
            self.traffic.advance(city,dt)
        if self.traffic_view:
            ui.text(f"{t('Commuters')}: {self.traffic.commuters}  |  {t('Queued vehicles')}: {sum(self.traffic.waiting.values())}  |  "
                    +t("Green: free | Amber: busy | Red: congested"))
        power = city.power
        if self.power_view:
            ui.text(f"{t('Electricity')}  |  {t('Supply')}: {power.capacity}  |  "
                    f"{t('Served')}: {power.supplied}/{power.demand}  |  "
                    +t("Cyan: powered | Amber: shortage | Red: no supply"))
        ui.text(t("Arrow keys: pan | Wheel: zoom | Click to build, drag roads | Enter: build at camera focus"))
        hit = self.renderer.draw(ui,city,self.camera,self.aim,self.traffic,self.traffic_view,self.power_view)
        self.aim = (math.floor(hit[2]),math.floor(hit[4])) if hit else None
        down = bool(hit and hit[5] and active)
        kind = TOOLS[self.tool]
        focus = (int(self.camera.x),int(self.camera.z))
        if active and ui.key("enter"):
            self.notice = city.build(focus,kind)
            changed = changed or isinstance(self.notice,int)
        if down and (not self.was_down or kind in ("road","power line") and self.aim!=self.stroke):
            path = line(self.stroke,self.aim) if self.was_down and self.stroke else (self.aim,)
            for cell in path:
                self.notice = city.build(cell,kind)
                changed = changed or isinstance(self.notice,int)
                if self.notice not in ("occupied",) and not isinstance(self.notice,int):
                    break
        self.stroke = self.aim if down else None
        self.was_down = down
        if active and not self.paused:
            self.elapsed += dt
            if self.elapsed>=3:
                self.elapsed -= 3
                city.advance()
                changed = True
        if changed:
            self.persist(ui)
        if self.traffic_view and city.tiles.get(self.aim)=="road":
            ui.text(f"{t('Demand')}: {self.traffic.demand[self.aim]}  |  "
                    f"{t('Queued vehicles')}: {self.traffic.waiting[self.aim]}")
        if self.aim is not None:
            if self.power_view and self.aim in power.bands:
                status = t(("No supply","Capacity shortage","Powered")[power.bands[self.aim]])
                tile_kind = city.tiles[self.aim]
                if tile_kind in OUTPUT:
                    status += f"  |  {t('Output')}: {OUTPUT[tile_kind]}"
                elif tile_kind in LOAD:
                    status += f"  |  {t('Demand')}: {LOAD[tile_kind]}"
                ui.text(status)
            cost = city.check(self.aim,kind)
            label = t("Bridge" if kind=="road" and city.terrain.water(self.aim) else kind.title())
            ui.text(f"{label}  [{self.aim[0]}, {self.aim[1]}]  |  " +
                    (f"{t('Cost')} {cost}" if isinstance(cost,int) else t(cost)))
        elif isinstance(self.notice,str):
            ui.text(t(self.notice))
