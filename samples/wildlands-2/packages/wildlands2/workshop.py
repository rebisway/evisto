"""Inventory and recipe browser for the existing campaign inventories."""

import math

from .i18n import translate, tr
from .awakening import Awakening
from .forge import AncientForge
from .item_models import PREVIEW_SHADER, draw_icon, preview_vertices
from .parchment import PARCHMENT, carried
from .recipes import AWAKENING_RECIPES, FORGE_RECIPES


def inventory(world):
    items = dict(getattr(world,"inventory",{}))
    data = world.data
    if isinstance(world,Awakening) and world.parchment:
        items[PARCHMENT] = 1
    if "village" in data:
        items.update(bucket=int(world.bucket),flax=len(world.flax) if world.stage<=3 else 0,
                     rope=int(4<=world.stage<9),salvage=world.stones,
                     **{"plan":int(world.stage==10),"map fragment":len(world.fragments)})
    elif "temple" in data:
        items.update(bucket=int(world.stage>=2),**{"blue crystal":int(world.stage>=10)})
    elif "observatory" in data:
        items.update(spyglass=int(world.stage>=2),lens=len(world.lenses))
    elif "depths" in data:
        items.update(headlamp=int(world.stage>=1),
                     **{"metal pick":int(world.stage>=1),"conducting crystal":world.charge,
                        "city seal":int(world.stage>=9)})
    elif "grid" in data:
        items.update(conductor=world.wire)
    elif "sky" in data:
        items.update(lightstone=3*len(world.stone)-world.cores-int(world.stage>=2)-2*int(world.stage>=7),
                     **{"grappling hook":int(world.stage>=2),"navigation module":len(world.modules),
                        "archive module":int(world.stage>=10)})
    elif "archive" in data:
        items.update(**{"memory capsule":len(world.capsules),"portal plan":len(world.plans),
                        "central key":int(world.stage>=10)})
    elif "sanctuary" in data and world.stage==10:
        items.update(salvage=world.reconstruction.salvage,**{"building plan":len(world.reconstruction.plans)})
    return {name:quantity for name,quantity in items.items() if quantity>0}


NAMES = {"reinforced pickaxe":"Reinforced Pick", "twelve-tooth gear":"12-Tooth Gear",
         "conducting crystal":"Conductor Crystal","torches":"Torch Bundle",
         "kiln repaired":"Kiln Restoration","axe":"Stone Axe"}
DETAILS = {"axe":"Sawed planks come from the remaining logs.",
           "campfire":"Crafted and lit at the campfire site.",
           "torches":"Makes four torches. Keep one for the cave.",
           "alloy":"Set the copper and iron ratio at the kiln.",
           "twelve-tooth gear":"Match the tooth count on the neighboring gear.",
           "forge seal":"Fit the gear and use the temple key to start the forge."}


def item_name(item):
    return translate(NAMES.get(item,item.title()))


class Workshop:
    def __init__(self):
        self.mode = None
        self.catalog = 0
        self.district = None
        self.selected = None
        self.mouse_held = False
        self.meshes = {}
        self.notice = ""

    def toggle(self,mode,session):
        if self.mode==mode:
            self.mode = None
            return
        self.mode = mode
        self.catalog = int(isinstance(session.world,AncientForge))
        self.district = None
        current = getattr(session.world,"current_recipe",lambda:None)()
        self.selected = current.item if mode=="recipes" and current else None
        self.notice = ""

    def release(self,ui):
        for handle in self.meshes.values():
            ui.mesh_release(handle)
        self.meshes.clear()

    def draw_grid(self,ui,entries):
        columns = 5
        rows = (len(entries)+columns-1)//columns
        ui.begin_canvas((0,1000),(0,rows*108),height=min(.46,rows*.15),
                        equal=False,background="#12202a",mouse=True)
        pointer = ui.mouse()
        pressed = pointer is not None and pointer[2]
        clicked = pressed and not self.mouse_held
        self.mouse_held = pressed
        for index,(item,amount) in enumerate(entries):
            column,row = index%columns,index//columns
            x,y = 100+column*200,rows*108-54-row*108
            if clicked and abs(pointer[0]-x)<95 and abs(pointer[1]-y)<50:
                self.selected = item
                self.notice = ""
            skin = "#2a4651" if self.selected==item else "#1c303c"
            trim = "#d9ba78" if self.selected==item else "#355565"
            ui.polygon(((x-94,y-49),(x+94,y-49),(x+94,y+49),(x-94,y+49)),fill=skin,color=trim)
            draw_icon(ui,item,x,y+12,55)
            ui.label(item_name(item),(x,y-34),"#f3edda",.90)
            if amount is not None:
                ui.label(f"x{amount}",(x+79,y+31),"#efd08a",1.01,"right")
        ui.end_canvas()

    def preview(self,ui,item):
        if item not in self.meshes:
            self.meshes[item] = ui.mesh_upload(preview_vertices(item))
        turn = (ui.time()*.16)%1.
        ui.scene3d([{"mesh":self.meshes[item],"turn":(turn,0,0)}],
                   eye=(2.7,1.8,3.8),target=(0,.06,0),fov=31,near=.1,far=12,
                   height=285,background="#152832",shader=PREVIEW_SHADER)

    def draw(self,ui,session):
        recipes = self.mode=="recipes"
        ui.text("Workshop  |  K" if recipes else "Inventory  |  I")
        ui.same_line()
        if ui.button("Return to game"):
            self.mode = None
            return
        if not recipes and carried(session):
            ui.same_line()
            if ui.button("Read parchment"):
                session.parchment_open = True
                self.mode = None
                return
        world = session.world
        if recipes:
            self.catalog = ui.combo("Recipe collection",self.catalog,["Valley workbench","Ancient forge"])
            book = FORGE_RECIPES if self.catalog else AWAKENING_RECIPES
            listed = {recipe.item:recipe for recipe in book}
            entries = [(recipe.item,recipe.count) for recipe in book]
        else:
            if session.campaign:
                districts = list(session.campaign.districts.values())
                current = next(i for i,district in enumerate(districts) if district.quest is world)
                self.district = ui.combo("Inventory location",current if self.district is None else self.district,
                                         [district.quest.data["title"] for district in districts])
                world = districts[self.district].quest
            entries = list(inventory(world).items())
        names = [item for item,_ in entries]
        if not names:
            ui.text("No items collected in this district.")
            return
        if self.selected not in names:
            self.selected = names[0]
        if ui.key("left") or ui.key("right"):
            delta = -1 if ui.key("left") else 1
            self.selected = names[(names.index(self.selected)+delta)%len(names)]
            self.notice = ""
        self.draw_grid(ui,entries)
        item = self.selected
        self.preview(ui,item)
        ui.text(item_name(item))
        if not recipes:
            ui.text(tr('Quantity: {0}', dict(entries)[item]))
            if item==PARCHMENT and ui.button("Read selected parchment"):
                session.parchment_open = True
                self.mode = None
                return
            stock = session.hotbar.stock(session)
            slot = next((name for name,(tool,count) in stock.items() if count and tool==item),None)
            if slot is not None and ui.button("Equip in quick bar") and session.hotbar.equip(session,slot):
                ui.data[session.save_key] = session.snapshot()
                self.mode = None
            return
        recipe = listed[item]
        current = getattr(world,"current_recipe",lambda:None)()
        matching = current is not None and current.item==item
        if matching:
            recipe = current
        resources = getattr(world,"inventory",{})
        ui.text(tr("Materials: {0}","  |  ".join(f"{item_name(name)} {resources.get(name,0)}/{amount}"
                                           for name,amount in recipe.costs)))
        if item in DETAILS:
            ui.text(DETAILS[item])
        if self.notice:
            ui.text(self.notice)
        if not matching:
            ui.text("Available when its mission objective is active.")
        elif not world.recipe_in_reach(session.local_position()):
            ui.text("Approach the indicated crafting station.")
        elif any(resources.get(name,0)<amount for name,amount in recipe.costs):
            ui.text("Missing materials.")
        else:
            station = world.current_station()
            choices = station.get("choices") if station else None
            if choices:
                ui.text(station["hint"])
                for number,label in enumerate(choices,1):
                    if number>1:
                        ui.same_line()
                    if ui.button(tr('{0} {1}', number, label)) or ui.key(str(number)):
                        self.craft(ui,session,recipe,number)
                        break
            elif ui.button("Craft") or ui.key("enter"):
                self.craft(ui,session,recipe,None)

    def craft(self,ui,session,recipe,choice):
        if session.interact(choice):
            self.notice = tr('Crafted {0} x {1}', recipe.count, item_name(recipe.item))
            ui.data[session.save_key] = session.snapshot()
        else:
            self.notice = "The station rejected that setting." if choice else "The recipe is unavailable."
