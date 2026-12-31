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
from .toolbar import Toolbar
from .hud import dock_tab, metrics, overview, toolbar_rows, welcome
from .freight import FACTORY, FACTORY_STORAGE, SHOP_STORAGE
from .transit import CAPACITY as LINE_CAPACITY, LINE_COST, STOP
from .rail import LINE_COST as RAIL_COST, PASSENGERS, STATION as RAIL_STATION, TRACK
from .finance import PRINCIPAL
from .quality import COMMUNITY
from .scenario import SCENARIOS, missions
from .automatic import manage

SAVE = "bourgade_city_v2"
ARCHIVE = "bourgade"
TOOLS = (*COSTS,"line","rail line")
TOOL_KEYS = (*"1234567890sebcihkdaqy","f3","n","z")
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
    ("transit","j","Bus network (J)","Hide bus network (J)"),
    ("freight","r","Freight view (R)","Hide freight (R)"),
    ("rail","x","Rail network (X)","Hide rail network (X)"),
    ("budget","f4","Budget (F4)","Hide budget (F4)"),
    ("quality","f2","Quality of life (F2)","Hide quality of life"),
)

TEXT = {
    "TOOLS":"OUTILS",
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
    "Bus Stop":"Arrêt de bus", "Line":"Ligne de bus",
    "Bus network (J)":"Réseau de bus (J)", "Hide bus network (J)":"Masquer le réseau de bus (J)",
    "Line selector":"Ligne sélectionnée", "Remove selected bus line":"Supprimer la ligne de bus sélectionnée",
    "Choose the first terminus":"Choisissez le premier terminus", "Choose the other terminus":"Choisissez l’autre terminus",
    "different terminus":"Choisissez deux arrêts différents", "needs stops":"Choisissez un arrêt de bus",
    "line exists":"Cette ligne existe déjà", "no bus road":"Les arrêts doivent être reliés par une route",
    "Bus riders":"Navetteurs en bus", "Car commuters":"Navetteurs en voiture", "Active lines":"Lignes actives",
    "Stops served":"Arrêts desservis", "Passengers":"Voyageurs", "Suspended":"Suspendue",
    "Transit":"Transports en commun", "No bus line":"Aucune ligne de bus",
    "Construction":"Construction", "Map and controls":"Vues et commandes",
    "Factory":"Usine", "Freight view (R)":"Vue fret (R)", "Hide freight (R)":"Masquer le fret (R)",
    "Produced (month)":"Produites (mois)", "Freight trucks":"Camions de fret",
    "Delivered (total)":"Livrées (cumul)", "Sold (month)":"Vendues (mois)",
    "Freight in transit":"Fret en transit", "Inventory":"Stock", "Factory ready":"Usine en service",
    "Factory needs road, power and water":"L’usine a besoin d’une route, de courant et d’eau",
    "Reachable by freight":"Accessible au fret", "No factory route":"Aucune usine accessible",
    "Truck route":"Trajet de fret", "Factory in service":"Usine en service",
    "Shop stocked":"Commerce approvisionné", "Empty or offline":"Vide ou hors service",
    "Rail Track":"Voie ferrée", "Rail Station":"Gare", "Rail Line":"Ligne ferroviaire",
    "Rail network (X)":"Réseau ferroviaire (X)", "Hide rail network (X)":"Masquer le rail (X)",
    "Rail passengers":"Voyageurs en train", "Goods by rail":"Marchandises livrées par rail",
    "No rail line":"Aucune ligne ferroviaire", "Remove selected rail line":"Supprimer la ligne ferroviaire sélectionnée",
    "needs stations":"Choisissez une gare", "no rail route":"Il faut deux gares alimentées et reliées par des rails",
    "Green: active tracks | Blue: served station | Red: unserved station":
        "Vert : voie active | Bleu : gare desservie | Rouge : gare non desservie",
    "Community Center":"Centre de loisirs", "Quality of life (F2)":"Qualité de vie (F2)",
    "Hide quality of life":"Masquer la qualité de vie", "Quality of life":"Qualité de vie",
    "Green: good | Amber: average | Red: low | Blue: community center":
        "Vert : bonne | Orange : moyenne | Rouge : faible | Bleu : centre de loisirs",
    "Park nearby":"Parc à proximité", "Recreation within reach":"Loisirs accessibles",
    "Budget (F4)":"Budget (F4)", "Hide budget (F4)":"Masquer le budget", "Borrow":"Emprunter",
    "Debt remaining":"Dette restante", "Tax revenue":"Recettes fiscales",
    "Retail revenue":"Recettes des commerces", "Services and buildings":"Services et bâtiments",
    "Transport costs":"Coûts des transports", "Loan repayment":"Remboursement du prêt",
    "Recent balances":"Derniers soldes", "Scenario":"Scénario", "Objectives":"Objectifs",
    "Classic city":"Ville classique", "Balanced budget":"Budget équilibré", "Livable city":"Ville agréable",
    "Rail corridor":"Corridor ferroviaire", "Populated banks":"Rives habitées",
    "Balanced months in a row":"Mois équilibrés consécutifs",
    "Build a town across the river":"Fondez une ville de part et d’autre du fleuve",
    "New game":"Nouvelle partie", "Saved cities":"Villes sauvegardées",
    "Choose a version to load or save your current city.":"Choisissez une version à charger ou sauvegardez votre ville.",
    "Save version (F9)":"Sauvegarder une version (F9)", "Load selected version":"Charger la version sélectionnée",
    "Saved games (F7)":"Sauvegardes (F7)", "No saved versions":"Aucune version sauvegardée",
    "Version":"Version", "Version saved":"Version sauvegardée",
    "Automatic management":"Gestion automatique", "Automatic management (F8)":"Gestion automatique (F8)",
    "Manual management":"Gestion manuelle", "Last automatic build":"Dernière construction automatique",
    "Green: bus route | Blue: served stop | Red: unserved stop":
        "Vert : ligne de bus | Bleu : arrêt desservi | Rouge : arrêt non desservi",
}
EN_ERRORS = {"outside":"Outside the map","protected":"Starting square is protected",
             "empty":"This tile is empty","occupied":"This tile is occupied",
             "extend":"Extend an existing road","water":"Build on dry land",
             "access":"Needs a connected dry road beside it","funds":"Not enough funds",
             "river access":"Build on the bank beside a water tile",
             "different terminus":"Choose two different stops","needs stops":"Choose a bus stop",
             "line exists":"This line already exists","no bus road":"The stops need a connecting road",
             "needs stations":"Choose a rail station","no rail route":"Two powered stations need a connecting track"}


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
        self.toolbar = Toolbar()
        self.dock_open = self.dock_pinned = False
        self.traffic = Traffic()
        self.view = None
        self.camera = None
        self.aim = None
        self.stroke = None
        self.was_down = False
        self.setup = False
        self.archive = False
        self.versions = []
        self.version_index = 0
        self.archive_notice = False
        self.saved_banner = 0.
        self.size_index = 1
        self.goal_index = 1
        self.scenario_index = 0
        self.auto_start = False
        self.auto_build = None
        self.tool = 0
        self.paused = False
        self.elapsed = 0.
        self.notice = None
        self.line_start = None
        self.line_choice = 0
        self.rail_choice = 0

    def start(self,ui,city,saved=None):
        self.renderer.close(ui)
        self.dock_open = self.dock_pinned = False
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
        self.line_start = None
        self.line_choice = 0
        self.rail_choice = 0
        self.was_down = self.paused = False
        self.elapsed = 0.
        self.setup = False
        self.archive = False
        self.auto_build = None

    def snapshot(self):
        snapshot = self.city.save()
        snapshot["camera"] = [self.camera.x,self.camera.z,self.camera.distance]
        snapshot["view"] = self.view
        return snapshot

    def persist(self,ui):
        # ui.data holds the current city. ui.save keeps independent versions.
        ui.data[SAVE] = self.snapshot()

    def open_archive(self,ui):
        self.versions = sorted(ui.saves(ARCHIVE),key=lambda entry:entry["version"])
        self.version_index = len(self.versions)-1 if self.versions else 0
        self.archive_notice = False
        self.archive = True

    def save_version(self,ui,t):
        city = self.city
        label = f"{t(SCENARIOS[city.scenario][0])} · {t('Month')} {city.month} · {t('Residents')} {city.population}"
        ui.save(ARCHIVE,self.snapshot(),label=label)
        self.saved_banner = 2.

    def archives(self,ui,t):
        welcome(ui,t,"Saved cities","Choose a version to load or save your current city.")
        if self.versions:
            choices = [f"{t('Version')} {item['version']}  ·  {item['label']}" for item in self.versions]
            self.version_index = ui.combo(t("Version"),self.version_index,choices)
        else:
            ui.text(t("No saved versions"))
        actions = [("cancel","cancel",t("Cancel"),False)]
        if self.city is not None:
            actions.append(("save","save",t("Save version (F9)"),False))
        if self.versions:
            actions.append(("load","load",t("Load selected version"),False))
        click = self.toolbar.draw(ui,[(None,[actions])],t("Version saved") if self.archive_notice else
                                  t("Saved cities"),ui.active(),columns=22)
        if click=="cancel" or ui.key("escape"):
            self.archive = False
        elif click=="save" or self.city is not None and ui.key("f9"):
            self.save_version(ui,t)
            self.open_archive(ui)
            self.archive_notice = True
        elif self.versions and (click=="load" or ui.key("enter")):
            saved = ui.load(ARCHIVE,self.versions[self.version_index]["version"])
            if isinstance(saved,dict):
                self.start(ui,City(saved=saved),saved)
                self.persist(ui)

    def options(self,ui,t):
        welcome(ui,t,"Bourgade","Build a town across the river")
        ui.begin_columns((1,1))
        ui.text(t("New game"),color="#A0C2DF")
        names = [t(name) for name,_ in SCENARIOS.values()]
        self.scenario_index = ui.combo(t("Scenario"),self.scenario_index,names)
        self.size_index = ui.combo(t("Map size"),self.size_index,[f"{n} × {n}" for n in SIZES])
        self.goal_index = ui.combo(t("Population goal"),self.goal_index,[str(n) for n in GOALS])
        ui.next_column()
        ui.text(t("Connect both banks. Supply power and water, and treat wastewater."))
        ui.text(t("Automatic management" if self.auto_start else "Manual management"),color="#A0C2DF")
        if self.city is not None:
            ui.text(t("Start a new city? This replaces the current city after confirmation."))
        ui.end_columns()
        actions = [("found","found",t("Found city"),False),("archive","archive",t("Saved games (F7)"),False),
                   ("auto","auto",t("Automatic management"),self.auto_start)]
        if self.city is not None:
            actions.append(("cancel","cancel",t("Cancel"),False))
        click = self.toolbar.draw(ui,[(None,[actions])],t("Found city"),ui.active(),columns=22)
        if (click=="found" or ui.key("enter")) and ui.active():
            scenario = tuple(SCENARIOS)[self.scenario_index]
            city = City(SIZES[self.size_index],GOALS[self.goal_index],scenario=scenario)
            city.automatic = self.auto_start
            self.start(ui,city)
            self.persist(ui)
        elif click=="archive" or ui.key("f7"):
            self.open_archive(ui)
        elif click=="auto":
            self.auto_start = not self.auto_start
        elif click=="cancel":
            self.setup = False

    def select_tool(self,index):
        if self.tool!=index:
            self.line_start = None
            self.notice = None
            self.tool = index
            if TOOLS[index]=="line":
                self.view = "transit"
            elif TOOLS[index]=="rail line":
                self.view = "rail"

    def build(self,cell,kind):
        if kind not in ("line","rail line"):
            return self.city.build(cell,kind)
        station = RAIL_STATION if kind=="rail line" else STOP
        if self.city.tiles.get(cell)!=station:
            return "needs stations" if kind=="rail line" else "needs stops"
        if self.city.tiles.get(self.line_start)!=station:
            self.line_start = cell
            return None
        network = self.city.rail if kind=="rail line" else self.city.transit
        result = network.connect(self.city,self.line_start,cell)
        if isinstance(result,int):
            self.line_start = None
            if kind=="rail line":
                self.rail_choice = len(network.lines)-1
            else:
                self.line_choice = len(network.lines)-1
        return result

    def draw_dock(self,ui,city,t,active):
        tools = [(i,"rail" if kind=="rail line" else kind,f"{t(kind.title())} [{key.upper()}]",self.tool==i)
                 for i,(key,kind) in enumerate(zip(TOOL_KEYS,TOOLS))]
        controls = [("pause","resume" if self.paused else "pause",t("Resume" if self.paused else "Pause"),self.paused),
                    ("new","new",t("New city"),False),
                    ("archive","archive",t("Saved games (F7)"),False),
                    ("auto","auto",t("Automatic management (F8)"),city.automatic)]
        controls.extend((view,view,t(hide if self.view==view else show),self.view==view)
                        for view,key,show,hide in VIEWS)
        if self.view=="transit" and city.transit.lines:
            controls.append(("remove","remove",t("Remove selected bus line"),False))
        if self.view=="rail" and city.rail.lines:
            controls.append(("remove rail","remove",t("Remove selected rail line"),False))
        if self.view=="budget" and not city.finance.debt:
            controls.append(("borrow","loan",f"{t('Borrow')} · {PRINCIPAL}",False))
        panels = [(t("Construction"),toolbar_rows(tools,8)),(t("Map and controls"),toolbar_rows(controls,8))]
        click = self.toolbar.draw(ui,panels,tools[self.tool][2],active,columns=8)
        changed = False
        if isinstance(click,int):
            self.select_tool(click)
        if click=="pause":
            self.paused = not self.paused
        elif click=="new":
            self.setup = True
        elif click=="borrow":
            changed = city.finance.borrow(city) or changed
        elif click=="remove":
            self.line_choice = min(self.line_choice,len(city.transit.lines)-1)
            city.transit.remove(city,city.transit.lines[self.line_choice])
            changed = True
        elif click=="remove rail":
            self.rail_choice = min(self.rail_choice,len(city.rail.lines)-1)
            city.rail.remove(city,city.rail.lines[self.rail_choice])
            changed = True
        ui.spacing()
        if self.saved_banner>0.:
            ui.text(t("Version saved"),color="#94DBB3")
        prior_tax = city.tax
        city.tax = ui.slider(t("Tax %"),city.tax,0,20)
        changed = changed or prior_tax!=city.tax
        if self.view:
            ui.separator()
            ui.text(next(t(show) for view,_,show,_ in VIEWS if view==self.view),color="#A0C2DF")
        if click=="archive":
            self.open_archive(ui)
        if click=="auto":
            city.automatic = not city.automatic
            changed = True
        for view,_,_,_ in VIEWS:
            if click==view:
                self.view = None if self.view==view else view
                changed = True
        freight = city.freight
        if self.view=="freight":
            metrics(ui,[(t("Produced (month)"),freight.produced),(t("Sold (month)"),freight.sold),
                        (t("Delivered (total)"),freight.delivered),(t("Freight trucks"),len(freight.trucks)),
                        (t("Freight in transit"),sum(truck.cargo for truck in freight.trucks.values()))])
            ui.text("■ "+t("Truck route"),color="#FFC878")
            ui.same_line()
            ui.text("■ "+t("Factory in service"),color="#92CEFF")
            ui.text("■ "+t("Shop stocked"),color="#94DBB3")
            ui.same_line()
            ui.text("■ "+t("Empty or offline"),color="#FF9D96")
        if self.view=="traffic":
            ui.text(f"{t('Commuters')}: {self.traffic.commuters}  |  {t('Bus riders')}: {self.traffic.bus_commuters}  |  "
                    f"{t('Rail passengers')}: {self.traffic.rail_commuters}  |  "
                    f"{t('Queued vehicles')}: {sum(self.traffic.waiting.values())}  |  "
                    +t("Green: free | Amber: busy | Red: congested"))
        transit = city.transit
        if self.view=="transit":
            ui.text(f"{t('Active lines')}: {len(transit.corridors)}/{len(transit.lines)}  |  "
                    f"{t('Stops served')}: {len(transit.stop_options)}  |  "
                    f"{t('Bus riders')}: {self.traffic.bus_commuters}  |  "
                    f"{t('Car commuters')}: {self.traffic.commuters-self.traffic.bus_commuters-self.traffic.rail_commuters}")
            if transit.lines:
                options = [f"{i+1}   ·   "
                           +(f"{transit.riders[key]}/{LINE_CAPACITY}" if key in transit.corridors else t("Suspended"))
                           for i,key in enumerate(transit.lines)]
                self.line_choice = ui.combo(t("Line selector"),min(self.line_choice,len(options)-1),options)
                a,b = transit.lines[self.line_choice]
                ui.text(f"{a} ↔ {b}",color="#A0C2DF")
            else:
                ui.text(t("No bus line"))
            ui.text(t("Green: bus route | Blue: served stop | Red: unserved stop"))
        rail = city.rail
        if self.view=="rail":
            metrics(ui,[(t("Active lines"),f"{len(rail.routes)}/{len(rail.lines)}"),
                        (t("Rail passengers"),self.traffic.rail_commuters),
                        (t("Goods by rail"),freight.rail_delivered)])
            if rail.lines:
                options = [f"{i+1}   ·   "+
                           (f"{rail.riders[key]}/{PASSENGERS}" if key in rail.routes else t("Suspended"))
                           for i,key in enumerate(rail.lines)]
                self.rail_choice = ui.combo(t("Line selector"),min(self.rail_choice,len(options)-1),options)
                a,b = rail.lines[self.rail_choice]
                ui.text(f"{a} ↔ {b}",color="#A0C2DF")
            else:
                ui.text(t("No rail line"))
            ui.text(t("Green: active tracks | Blue: served station | Red: unserved station"))
        if self.view=="budget":
            finance = city.finance
            ledger = finance.ledger[-1] if finance.ledger else {}
            metrics(ui,[(t("Tax revenue"),ledger.get("tax",0)),(t("Retail revenue"),ledger.get("sales",0)),
                        (t("Services and buildings"),ledger.get("services",0)),
                        (t("Transport costs"),ledger.get("transport",0)),
                        (t("Loan repayment"),ledger.get("repayment",0)),(t("Debt remaining"),finance.debt)])
            if finance.ledger:
                ui.text(t("Recent balances")+"  "+ "  ·  ".join(f"{row['balance']:+d}" for row in finance.ledger[-4:]))
        if self.view=="quality":
            metrics(ui,[(t("Quality of life"),f"{city.quality.average(city)}/100")])
            ui.text(t("Green: good | Amber: average | Red: low | Blue: community center"))
        if self.view is None:
            ui.text(t(SCENARIOS[city.scenario][0])+" · "+t("Objectives"),color="#A0C2DF")
            for label,value,target in missions(city):
                ui.text(f"{t(label)}  {value}/{target}")
        if city.automatic and self.auto_build:
            ui.text(f"{t('Last automatic build')} · {t(self.auto_build.title())}",color="#A0C2DF")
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
        kind = TOOLS[self.tool]
        if self.aim is not None or kind in ("line","rail line") or isinstance(self.notice,str):
            ui.separator()
        if self.view=="traffic" and city.tiles.get(self.aim)=="road":
            ui.text(f"{t('Demand')}: {self.traffic.road_demand(city,self.aim)}  |  "
                    f"{t('Queued vehicles')}: {self.traffic.waiting[self.aim]}")
        if self.aim is not None:
            if self.view=="quality" and city.tiles.get(self.aim)=="home":
                ui.text(f"{t('Quality of life')}: {city.quality.score(city,self.aim)}/100")
                if self.aim in city.quality.parks:
                    ui.text(t("Park nearby"))
                if self.aim in city.quality.recreation:
                    ui.text(t("Recreation within reach"))
            if self.view=="freight":
                tile_kind = city.tiles.get(self.aim)
                if tile_kind in (FACTORY,"shop"):
                    stock = freight.inventory.get(self.aim,0)
                    capacity = FACTORY_STORAGE if tile_kind==FACTORY else SHOP_STORAGE
                    if tile_kind==FACTORY:
                        label = "Factory ready" if self.aim in freight.factories else "Factory needs road, power and water"
                    else:
                        label = "Reachable by freight" if self.aim in freight.covered else "No factory route"
                    ui.text(f"{t(label)}  |  {t('Inventory')}: {stock}/{capacity}")
            if self.view=="transit" and city.tiles.get(self.aim)==STOP:
                lines = transit.stop_options.get(self.aim,())
                ui.text(f"{t('Bus Stop')}  |  {t('Active lines')}: {len(lines)}")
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
            if kind not in ("line","rail line"):
                cost = city.check(self.aim,kind)
                label = t("Bridge" if kind=="road" and city.terrain.water(self.aim) else kind.title())
                ui.text(f"{label}  [{self.aim[0]}, {self.aim[1]}]  |  " +
                        (f"{t('Cost')} {cost}" if isinstance(cost,int) else t(cost)))
        elif isinstance(self.notice,str):
            ui.text(t(self.notice))
        if kind in ("line","rail line"):
            step = "Choose the first terminus" if self.line_start is None else "Choose the other terminus"
            status = t(self.notice) if isinstance(self.notice,str) else t(step)
            name,price = ("Rail Line",RAIL_COST) if kind=="rail line" else ("Line",LINE_COST)
            ui.text(f"{t(name)}  |  {status}  |  {t('Cost')} {price}")
        return changed

    def draw(self,ui):
        if ui.active():
            keys = ["tab","f2","f3","f4","f7","f8","f9"]
            if self.archive:
                keys.append("escape")
            ui.capture_keys(keys=keys)
        french = str(ui.lang).lower().startswith("fr")
        def t(text):
            return TEXT.get(text,text) if french else EN_ERRORS.get(text,text)
        if self.city is None:
            saved = ui.data.get(SAVE)
            if isinstance(saved,dict):
                self.start(ui,City(saved=saved),saved)
        if self.archive:
            self.archives(ui,t)
            return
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
            if ui.key("v"):
                changed = True
            for index,key in enumerate(TOOL_KEYS):
                if ui.key(key):
                    self.select_tool(index)
        if active and ui.key("f7"):
            self.open_archive(ui)
        if active and ui.key("f9"):
            self.save_version(ui,t)
        if active and ui.key("f8"):
            city.automatic = not city.automatic
            changed = True
        for view,key,_,_ in VIEWS:
            if active and ui.key(key):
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
            city.transit.advance(city,self.traffic,dt)
            city.rail.advance(dt)
            changed = city.freight.advance(city,self.traffic,dt) or changed
        if active and ui.key("tab"):
            self.dock_pinned = not self.dock_pinned
            self.dock_open = self.dock_pinned
        expanded = self.dock_open or self.dock_pinned
        overlay = getattr(ui,"begin_overlay",None)
        overview(ui,city,t)
        if overlay is None:
            ui.begin_columns((2.8,1) if expanded else (1,.035))
        hit = self.renderer.draw(ui,city,self.camera,self.aim,self.traffic,self.view)
        if overlay is not None:
            visible,expanded,covered = overlay("bourgade_tools",width=.28,edge=2.65,
                                               opened=self.dock_open,pinned=self.dock_pinned)
            self.dock_open = expanded
            if covered:
                # The scene may have picked before the overlaid child was opened.
                hit = None
        self.aim = (math.floor(hit[2]),math.floor(hit[4])) if hit else None
        if overlay is not None:
            if visible and expanded:
                changed = self.draw_dock(ui,city,t,active) or changed
            elif visible:
                pointer = dock_tab(ui,t("TOOLS"),fill=True)
                self.toolbar.held = bool(pointer and pointer[2])
            ui.end_overlay()
        kind = TOOLS[self.tool]
        if not expanded and self.saved_banner>0.:
            ui.text(t("Version saved"),color="#94DBB3")
        elif not expanded and isinstance(self.notice,str):
            ui.text(t(self.notice),color="#FFD098")
        elif not expanded and kind in ("line","rail line"):
            ui.text(t("Choose the first terminus" if self.line_start is None else "Choose the other terminus"))
        else:
            ui.text(t("Arrow keys: pan | Wheel: zoom | Click to build, drag roads | Enter: build at camera focus"))
        if overlay is None:
            ui.next_column()
            if expanded:
                changed = self.draw_dock(ui,city,t,active) or changed
                if hit and not self.dock_pinned:
                    self.dock_open = False
            else:
                pointer = dock_tab(ui,t("TOOLS"))
                self.toolbar.held = bool(pointer and pointer[2])
                self.dock_open = bool(active and pointer)
            ui.end_columns()
        if active:
            zoom = ui.wheel()
            if overlay is None or not covered:
                self.camera.distance = min(48,max(15,self.camera.distance-zoom*2))
        self.saved_banner = max(0.,self.saved_banner-dt)
        down = bool(hit and hit[5] and active)
        focus = (int(self.camera.x),int(self.camera.z))
        if active and ui.key("enter"):
            self.notice = self.build(focus,kind)
            changed = changed or isinstance(self.notice,int)
        if down and (not self.was_down or kind in ("road","power line",PIPE,SEWER,FACTORY,TRACK)
                     and self.aim!=self.stroke):
            path = line(self.stroke,self.aim) if self.was_down and self.stroke else (self.aim,)
            for cell in path:
                self.notice = self.build(cell,kind)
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
                if city.automatic:
                    self.auto_build = manage(city)
                changed = True
        if changed:
            self.persist(ui)
