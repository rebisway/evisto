"""Evisto controls and the bridge from frame time to city months."""

import math
from .city import City, COSTS
from .power import LOAD, OUTPUT
from .renderer import Camera, Renderer
from .terrain import GOALS,SIZES
from .traffic import Traffic
from .water import LOAD as WATER_LOAD, PIPE, PUMP
from .sewage import LOAD as SEWAGE_LOAD, SEWER, TREATMENT
from .waste import CENTER, LOAD as WASTE_LOAD, TRUCKS_PER_CENTER
from .fire import FLAMMABLE, STATION
from .police import POLICE_STATION, SERVICED
from .health import BEDS, HOSPITAL
from .education import SCHOOL, SEATS

SAVE = "bourgade_city_v2"
TOOLS = tuple(COSTS)
TOOL_KEYS = "1234567890sebcihk"
VIEWS = (
    ("traffic","t","Traffic view (T)","Hide traffic (T)"),
    ("power","p","Power view (P)","Hide power (P)"),
    ("water","w","Water view (W)","Hide water (W)"),
    ("pollution","o","Pollution view (O)","Hide pollution (O)"),
    ("waste","g","Collection view (G)","Hide collection (G)"),
    ("fire","f","Fire coverage (F)","Hide fire coverage (F)"),
    ("security","l","Security view (L)","Hide security (L)"),
    ("health","m","Medical coverage (M)","Hide medical coverage (M)"),
    ("education","u","School coverage (U)","Hide school coverage (U)"),
)

TEXT = {
    "Bourgade":"Bourgade", "Map size":"Taille du terrain", "Population goal":"Objectif de population",
    "Found city":"Fonder la ville", "New city":"Nouvelle ville", "Cancel":"Annuler",
    "Start a new city? This replaces the current city after confirmation.":
        "Créer une ville ? La ville actuelle sera remplacée après confirmation.",
    "Road":"Route", "Home":"Maison", "Shop":"Commerce", "Park":"Parc", "Bulldoze":"Raser",
    "Paused":"En pause", "Pause":"Pause", "Resume":"Reprendre", "Tax %":"Impôts %",
    "Arrow keys: pan | Wheel: zoom | Click to build, drag roads | Enter: build at camera focus":
        "Flèches : déplacer | Molette : zoom | Clic : construire, glisser pour tracer | Entrée : construire au centre",
    "Connect both banks. Supply power and water, and treat wastewater.":
        "Reliez les deux rives. Fournissez l’électricité et l’eau, et traitez les eaux usées.",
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
    "Water view (W)":"Vue de l’eau (W)", "Hide water (W)":"Masquer l’eau (W)",
    "Water Pipe":"Conduite d’eau", "Pumping Station":"Station de pompage", "Water":"Eau",
    "river access":"Construisez sur la berge, contre une case d’eau",
    "Blue: supplied | Amber: shortage | Red: no water":
        "Bleu : desservi | Orange : capacité insuffisante | Rouge : pas d’eau",
    "Water supplied":"Desservi en eau", "No water":"Pas d’eau", "Pump needs power":"La pompe manque de courant",
    "Pollution view (O)":"Vue pollution (O)", "Hide pollution (O)":"Masquer la pollution (O)",
    "Sewer":"Égout", "Treatment Plant":"Station d’épuration", "Wastewater":"Eaux usées",
    "Treated":"Traitées", "Discharged":"Rejetées", "Treatment capacity":"Capacité de traitement",
    "Yellow: low | Amber: moderate | Red: high | Green: working plant":
        "Jaune : faible | Orange : modérée | Rouge : forte | Vert : station en service",
    "Pollution":"Pollution", "Growth penalty":"Pénalité de croissance",
    "Plant needs power":"La station manque de courant", "Wastewater treated":"Eaux usées traitées",
    "Untreated discharge":"Rejet sans traitement",
    "Collection view (G)":"Vue collecte (G)", "Hide collection (G)":"Masquer la collecte (G)",
    "Sorting Center":"Centre de tri", "Waste":"Déchets", "Waiting for pickup":"En attente de collecte",
    "In transit":"En transit", "Sorted total":"Total trié", "Trucks on route":"Camions en tournée",
    "Green: covered | Amber: backlog | Red: out of service":
        "Vert : desservi | Orange : déchets accumulés | Rouge : hors service",
    "Collection available":"Collecte disponible", "No collection route":"Aucune tournée possible",
    "Trucks":"Camions", "Center needs power":"Le centre manque de courant",
    "Fire Station":"Caserne de pompiers", "Fire coverage (F)":"Couverture incendie (F)",
    "Hide fire coverage (F)":"Masquer la couverture incendie (F)",
    "Active fires":"Incendies en cours", "Engines out":"Engins en intervention",
    "Buildings saved":"Bâtiments sauvés", "Buildings lost":"Bâtiments détruits",
    "Green: near | Amber: farther | Red: uncovered":
        "Vert : proche | Orange : plus éloigné | Rouge : non couvert",
    "On fire":"En feu", "Road distance":"Distance routière", "Out of coverage":"Hors couverture",
    "Station ready":"Caserne disponible", "Engine dispatched":"Engin en intervention",
    "Station needs road, power and water":"La caserne a besoin d’une route, de courant et d’eau",
    "Police Station":"Commissariat", "Security view (L)":"Vue sécurité (L)",
    "Hide security (L)":"Masquer la sécurité (L)", "Open calls":"Signalements en cours",
    "Resolved calls":"Interventions réussies", "Missed calls":"Signalements sans intervention",
    "Patrols":"Patrouilles", "Crime risk":"Risque de délinquance",
    "Gray: uncovered | Green: low risk with patrol coverage | Amber: moderate | Red: high or call | Blue: station":
        "Gris : non couvert | Vert : couvert, risque faible | Orange : modéré | Rouge : élevé ou signalé | Bleu : commissariat",
    "Call reported":"Signalement en cours", "Patrol responding":"Patrouille en intervention",
    "Patrol available":"Patrouille disponible", "Police station needs road and power":
        "Le commissariat a besoin d’une route et de courant",
    "Hospital":"Hôpital", "Medical coverage (M)":"Couverture médicale (M)",
    "Hide medical coverage (M)":"Masquer la couverture médicale (M)",
    "Awaiting pickup":"En attente d’ambulance", "Ambulances out":"Ambulances en mission",
    "Patients in care":"Patients hospitalisés", "Treated patients":"Patients soignés",
    "Missed pickups":"Prises en charge manquées", "Health strain":"Fragilité sanitaire",
    "Gray: uncovered | Green: covered | Amber: high strain | Red: open call | Blue: hospital":
        "Gris : non couvert | Vert : couvert | Orange : fragilité élevée | Rouge : appel en cours | Bleu : hôpital",
    "Ambulance on the way":"Ambulance en route", "Patient in transit":"Patient en cours de transport",
    "Patient hospitalized":"Patient hospitalisé", "Beds occupied":"Lits occupés",
    "Hospital needs road, power and water":"L’hôpital a besoin d’une route, de courant et d’eau",
    "School":"École", "School coverage (U)":"Couverture scolaire (U)",
    "Hide school coverage (U)":"Masquer la couverture scolaire (U)",
    "Enrolled":"Élèves inscrits", "School seats":"Places disponibles", "Buses out":"Bus en tournée",
    "Pupil trips":"Trajets d’élèves", "Pupils":"Élèves", "Growth bonus":"Bonus de croissance",
    "Green: all enrolled | Amber: seats missing | Red: uncovered | Blue: school":
        "Vert : tous inscrits | Orange : places manquantes | Rouge : non couvert | Bleu : école",
    "School needs road, power and water":"L’école a besoin d’une route, de courant et d’eau",
}
EN_ERRORS = {"outside":"Outside the map","protected":"Starting square is protected",
             "empty":"This tile is empty","occupied":"This tile is occupied",
             "extend":"Extend an existing road","water":"Build on dry land",
             "access":"Needs a connected dry road beside it","funds":"Not enough funds",
             "river access":"Build on the bank beside a water tile"}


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
        self.view = None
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
        options = saved or {}
        self.view = options.get("view","power" if options.get("power_view") else
                                "traffic" if options.get("traffic_view") else None)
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
        snapshot["view"] = self.view
        ui.data[SAVE] = snapshot

    def options(self,ui,t):
        ui.text(t("Bourgade"))
        self.size_index = ui.combo(t("Map size"),self.size_index,[f"{n} × {n}" for n in SIZES])
        self.goal_index = ui.combo(t("Population goal"),self.goal_index,[str(n) for n in GOALS])
        ui.text(t("Connect both banks. Supply power and water, and treat wastewater."))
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
            for index,key in enumerate(TOOL_KEYS):
                if ui.key(key):
                    self.tool = index
        ui.text(f"{t('Residents')} {city.population}/{city.goal}    |    {t('Jobs')} {city.jobs}    |    "
                f"{t('Treasury')} {city.cash}    |    {t('Cash flow')} {city.last_income:+d}    |    {t('Month')} {city.month}")
        ui.text(t("Objective reached" if city.won else "Banks linked" if city.crossed else "Banks separate"))
        self.tool = ui.combo(" ",self.tool,[f"{key.upper()}  {t(kind.title())}" for key,kind in zip(TOOL_KEYS,TOOLS)])
        prior_tax = city.tax
        city.tax = ui.slider(t("Tax %"),city.tax,0,20)
        changed = changed or prior_tax!=city.tax
        if ui.button(t("Resume" if self.paused else "Pause")) and active:
            self.paused = not self.paused
        ui.same_line()
        if ui.button(t("New city")) and active:
            self.setup = True
        for index,(view,key,show,hide) in enumerate(VIEWS):
            if index!=4:
                ui.same_line()
            toggle = ui.button(t(hide if self.view==view else show))
            if active and (toggle or ui.key(key)):
                self.view = None if self.view==view else view
                changed = True
        self.traffic.sync(city)
        if active and not self.paused:
            self.traffic.advance(city,dt)
            changed = city.waste.advance(city,self.traffic,dt) or changed
            changed = city.fire.advance(city,self.traffic,dt) or changed
            changed = city.police.advance(city,self.traffic,dt) or changed
            changed = city.health.advance(city,self.traffic,dt) or changed
            changed = city.education.advance(city,self.traffic,dt) or changed
        if self.view=="traffic":
            ui.text(f"{t('Commuters')}: {self.traffic.commuters}  |  {t('Queued vehicles')}: {sum(self.traffic.waiting.values())}  |  "
                    +t("Green: free | Amber: busy | Red: congested"))
        water_view = self.view=="water"
        grid = city.water if water_view else city.power
        if self.view in ("water","power"):
            ui.text(f"{t('Water' if water_view else 'Electricity')}  |  {t('Supply')}: {grid.capacity}  |  "
                    f"{t('Served')}: {grid.supplied}/{grid.demand}  |  "+
                    t("Blue: supplied | Amber: shortage | Red: no water" if water_view else
                      "Cyan: powered | Amber: shortage | Red: no supply"))
        sewage = city.sewage
        if self.view=="pollution":
            ui.text(f"{t('Wastewater')}  |  {t('Treated')}: {sewage.supplied}/{sewage.demand}  |  "
                    f"{t('Discharged')}: {sewage.demand-sewage.supplied}  |  "
                    f"{t('Treatment capacity')}: {sewage.capacity}")
            ui.text(t("Yellow: low | Amber: moderate | Red: high | Green: working plant"))
        waste = city.waste
        if self.view=="waste":
            ui.text(f"{t('Waste')}  |  {t('Waiting for pickup')}: {sum(waste.pending.values())}  |  "
                    f"{t('In transit')}: {sum(truck.cargo for truck in waste.trucks)}  |  "
                    f"{t('Sorted total')}: {waste.sorted}  |  {t('Trucks on route')}: {len(waste.trucks)}")
            ui.text(t("Green: covered | Amber: backlog | Red: out of service"))
        fire = city.fire
        if self.view=="fire" or fire.fires:
            ui.text(f"{t('Active fires')}: {len(fire.fires)}  |  {t('Engines out')}: {len(fire.engines)}  |  "
                    f"{t('Buildings saved')}: {fire.saved}  |  {t('Buildings lost')}: {fire.lost}")
            if self.view=="fire":
                ui.text(t("Green: near | Amber: farther | Red: uncovered"))
        police = city.police
        if self.view=="security":
            ui.text(f"{t('Open calls')}: {len(police.calls)}  |  {t('Patrols')}: {len(police.patrols)}  |  "
                    f"{t('Resolved calls')}: {police.closed}  |  {t('Missed calls')}: {police.missed}")
            ui.text(t("Gray: uncovered | Green: low risk with patrol coverage | Amber: moderate | Red: high or call | Blue: station"))
        health = city.health
        if self.view=="health":
            in_transit = sum(ambulance.loaded for ambulance in health.ambulances.values())
            in_care = sum(len(patients) for patients in health.wards.values())
            ui.text(f"{t('Awaiting pickup')}: {len(health.calls)-in_transit}  |  "
                    f"{t('Ambulances out')}: {len(health.ambulances)}  |  "
                    f"{t('Patients in care')}: {in_care}  |  {t('Treated patients')}: {health.treated}  |  "
                    f"{t('Missed pickups')}: {health.missed}")
            ui.text(t("Gray: uncovered | Green: covered | Amber: high strain | Red: open call | Blue: hospital"))
        education = city.education
        if self.view=="education":
            enrolled = sum(education.enrolled.values())
            seats = len(education.schools)*SEATS
            ui.text(f"{t('Enrolled')}: {enrolled}/{sum(education.students.values())}  |  "
                    f"{t('School seats')}: {seats-enrolled}  |  {t('Buses out')}: {len(education.buses)}  |  "
                    f"{t('Pupil trips')}: {education.rides}")
            ui.text(t("Green: all enrolled | Amber: seats missing | Red: uncovered | Blue: school"))
        ui.text(t("Arrow keys: pan | Wheel: zoom | Click to build, drag roads | Enter: build at camera focus"))
        hit = self.renderer.draw(ui,city,self.camera,self.aim,self.traffic,self.view)
        self.aim = (math.floor(hit[2]),math.floor(hit[4])) if hit else None
        down = bool(hit and hit[5] and active)
        kind = TOOLS[self.tool]
        focus = (int(self.camera.x),int(self.camera.z))
        if active and ui.key("enter"):
            self.notice = city.build(focus,kind)
            changed = changed or isinstance(self.notice,int)
        if down and (not self.was_down or kind in ("road","power line",PIPE,SEWER) and self.aim!=self.stroke):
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
        if self.view=="traffic" and city.tiles.get(self.aim)=="road":
            ui.text(f"{t('Demand')}: {self.traffic.demand[self.aim]}  |  "
                    f"{t('Queued vehicles')}: {self.traffic.waiting[self.aim]}")
        if self.aim is not None:
            if self.view=="education":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind=="home":
                    distance = education.coverage.get(self.aim)
                    status = t("Out of coverage") if distance is None else f"{t('Road distance')}: {distance}"
                    pupils = education.students.get(self.aim,0)
                    enrolled = education.enrolled.get(self.aim,0)
                    ui.text(f"{t('Pupils')}: {enrolled}/{pupils}  |  {status}  |  "
                            f"{t('Growth bonus')}: +{education.growth_bonus(self.aim)}")
                elif tile_kind==SCHOOL:
                    if self.aim in education.schools:
                        assigned = sum(education.assignments[self.aim].values())
                        ui.text(f"{t('Enrolled')}: {assigned}/{SEATS}")
                    else:
                        ui.text(t("School needs road, power and water"))
            if self.view=="health":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind=="home":
                    distance = health.coverage.get(self.aim)
                    status = t("Out of coverage") if distance is None else f"{t('Road distance')}: {distance}"
                    ui.text(f"{t('Health strain')}: {health.strain.get(self.aim,0)}/10  |  {status}")
                    if self.aim in health.calls:
                        ambulance = next((unit for unit in health.ambulances.values() if unit.target==self.aim),None)
                        label = "Awaiting pickup" if ambulance is None else (
                            "Patient in transit" if ambulance.loaded else "Ambulance on the way")
                        ui.text(t(label))
                    elif any(self.aim in patients for patients in health.wards.values()):
                        ui.text(t("Patient hospitalized"))
                elif tile_kind==HOSPITAL:
                    if self.aim in health.hospitals:
                        ui.text(f"{t('Beds occupied')}: {len(health.wards.get(self.aim,{}))}/{BEDS}")
                    else:
                        ui.text(t("Hospital needs road, power and water"))
            if self.view=="security":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind in SERVICED:
                    distance = police.coverage.get(self.aim)
                    status = t("Out of coverage") if distance is None else f"{t('Road distance')}: {distance}"
                    ui.text(f"{t('Crime risk')}: {police.risk.get(self.aim,0)}/10  |  {status}")
                    if self.aim in police.calls:
                        ui.text(t("Call reported"))
                elif tile_kind==POLICE_STATION:
                    patrol = police.patrols.get(self.aim)
                    label = "Police station needs road and power"
                    if self.aim in police.stations:
                        label = "Patrol responding" if patrol and patrol.responding and not patrol.returning else "Patrol available"
                    ui.text(t(label))
            if self.view=="fire":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind in FLAMMABLE:
                    distance = fire.coverage.get(self.aim)
                    status = t("Out of coverage") if distance is None else f"{t('Road distance')}: {distance}"
                    if self.aim in fire.fires:
                        status = f"{t('On fire')}  |  {status}"
                    ui.text(status)
                elif tile_kind==STATION:
                    label = "Station needs road, power and water"
                    if self.aim in fire.stations:
                        label = "Engine dispatched" if self.aim in fire.engines else "Station ready"
                    ui.text(t(label))
            if self.view=="waste":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind in WASTE_LOAD:
                    status = t("Collection available" if self.aim in waste.reachable else "No collection route")
                    ui.text(f"{status}  |  {t('Waiting for pickup')}: {waste.pending.get(self.aim,0)}")
                elif tile_kind==CENTER:
                    if self.aim in waste.centers:
                        trucks = sum(truck.center==self.aim for truck in waste.trucks)
                        ui.text(f"{t('Trucks')}: {trucks}/{TRUCKS_PER_CENTER}")
                    else:
                        ui.text(t("No collection route" if city.power.powered(self.aim) else "Center needs power"))
            if self.view=="pollution":
                tile_kind = city.tiles.get(self.aim)
                status = f"{t('Pollution')}: {sewage.pollution.get(self.aim,0)}"
                if tile_kind=="home":
                    status += f"  |  {t('Growth penalty')}: −{sewage.growth_penalty(self.aim)}"
                if tile_kind==TREATMENT:
                    output = sewage.active_plants.get(self.aim,0)
                    status += f"  |  {t('Output')}: {output}" if output else f"  |  {t('Plant needs power')}"
                elif tile_kind in SEWAGE_LOAD and city.water.served(self.aim):
                    label = "Wastewater treated" if sewage.served(self.aim) else "Untreated discharge"
                    status += f"  |  {t(label)}: {SEWAGE_LOAD[tile_kind]}"
                ui.text(status)
            if self.view in ("power","water") and self.aim in grid.bands:
                tile_kind = city.tiles[self.aim]
                labels = ("No water","Capacity shortage","Water supplied") if water_view else (
                    "No supply","Capacity shortage","Powered")
                status = t(labels[grid.bands[self.aim]])
                outputs = city.water.active_pumps if water_view else OUTPUT
                source = self.aim if water_view else tile_kind
                loads = WATER_LOAD if water_view else LOAD
                if source in outputs:
                    status += f"  |  {t('Output')}: {outputs[source]}"
                elif water_view and tile_kind==PUMP and not city.power.powered(self.aim):
                    status += f"  |  {t('Pump needs power')}"
                elif tile_kind in loads:
                    status += f"  |  {t('Demand')}: {loads[tile_kind]}"
                ui.text(status)
            cost = city.check(self.aim,kind)
            label = t("Bridge" if kind=="road" and city.terrain.water(self.aim) else kind.title())
            ui.text(f"{label}  [{self.aim[0]}, {self.aim[1]}]  |  " +
                    (f"{t('Cost')} {cost}" if isinstance(cost,int) else t(cost)))
        elif isinstance(self.notice,str):
            ui.text(t(self.notice))
