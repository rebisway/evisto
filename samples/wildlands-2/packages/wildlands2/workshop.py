"""Inventory and recipe pages for the existing campaign inventories."""

from dataclasses import dataclass
from textwrap import wrap

from .i18n import translate, tr
from .atlas import Atlas
from .awakening import Awakening
from .forge import AncientForge
from .item_models import draw_icon, draw_model
from .parchment import PARCHMENT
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
TABS = (("inventory","Inventory  |  I",190),("recipes","Workshop  |  K",500),("map","Map  |  O",810))
COLUMNS, ROWS = 5, 4
GOOD, BAD = "#9fd08a", "#e58f6f"


def item_name(item):
    return translate(NAMES.get(item,item.title()))


@dataclass
class Card:
    """One item of a page. `action` is (label, key, function) when the player can use it."""
    item: str
    amount: int
    costs: tuple = ()
    detail: str = ""
    notice: str = ""
    current: bool = False        # recipe of the present objective
    action: tuple = None


def rectangle(ui,x,y,w,h,fill,color):
    ui.polygon(((x-w,y-h),(x+w,y-h),(x+w,y+h),(x-w,y+h)),fill=fill,color=color)


class Workshop:
    """Full-screen page with three tabs: items carried, recipes and map."""

    def __init__(self):
        self.mode = None
        self.section = 0
        self.selected = None
        self.held = True             # state of the mouse button in the previous frame
        self.notice = ""
        self.atlas = Atlas()

    def toggle(self,mode,session):
        self.mode = None if self.mode==mode else mode
        self.selected,self.notice,self.held = None,"",True
        if self.mode=="map":
            self.atlas.open(session)
        elif self.mode:
            self.section = self.opening_section(session)
            current = next((card for card in self.cards(session) if card.current),None)
            self.selected = current and current.item

    # Contents, replaced by the expeditions.
    def sections(self,session):
        """Titles of the pages of the current tab."""
        if self.mode=="recipes":
            return ("Valley workbench","Ancient forge")
        if session.campaign:
            return [district.quest.data["title"] for district in session.campaign.districts.values()]
        return ()

    def opening_section(self,session):
        if self.mode=="recipes":
            return int(isinstance(session.world,AncientForge))
        if session.campaign:
            return next(i for i,district in enumerate(session.campaign.districts.values())
                        if district.quest is session.world)
        return 0

    def cards(self,session):
        if self.mode=="recipes":
            return [self.recipe_card(session,recipe)
                    for recipe in (FORGE_RECIPES if self.section else AWAKENING_RECIPES)]
        world = session.world
        if session.campaign:
            world = list(session.campaign.districts.values())[self.section].quest
        return [self.item_card(item,amount,session) for item,amount in inventory(world).items()]

    def item_card(self,item,amount,session):
        card = Card(item,amount)
        slot = next((name for name,(tool,count) in session.hotbar.stock(session).items()
                     if count and tool==item),None) if session.campaign else None
        if item==PARCHMENT:
            card.action = "Read parchment",lambda ui:self.read(session)
        elif slot is not None:
            card.action = "Equip in quick bar",lambda ui:self.equip(ui,session,slot)
        uses = self.uses(item)
        if uses:
            card.detail = tr("Used for: {0}",", ".join(map(item_name,uses)))
        return card

    def uses(self,item):
        return [recipe.item for recipe in AWAKENING_RECIPES+FORGE_RECIPES
                if any(name==item for name,_ in recipe.costs)]

    def recipe_card(self,session,recipe):
        world = session.world
        current = getattr(world,"current_recipe",lambda:None)()
        matching = current is not None and current.item==recipe.item
        if matching:
            recipe = current
        stock = getattr(world,"inventory",{})
        card = Card(recipe.item,recipe.count,recipe.costs,DETAILS.get(recipe.item,""),current=matching)
        if not matching:
            card.notice = "Available when its mission objective is active."
        elif any(stock.get(name,0)<amount for name,amount in recipe.costs):
            card.notice = "Missing materials."
        elif not world.recipe_in_reach(session.local_position()):
            card.notice = "Approach the indicated crafting station."
        else:
            card.action = "Craft",lambda ui:self.craft(ui,session,recipe.item,recipe.count)
        return card

    # Actions.
    def read(self,session):
        session.parchment_open = True
        self.mode = None

    def equip(self,ui,session,slot):
        if session.hotbar.equip(session,slot):
            ui.data[session.save_key] = session.snapshot()
        self.mode = None

    def craft(self,ui,session,item,count):
        if session.interact():
            self.notice = tr('Crafted {0} x {1}', count, item_name(item))
            ui.data[session.save_key] = session.snapshot()
        else:
            self.notice = session.world.message or "The recipe is unavailable."

    # Drawing.
    def draw(self,ui,session):
        ui.begin_canvas((0,1600),(0,850),height=.53,equal=False,background="#122427",mouse=True)
        pointer = ui.mouse()
        down = pointer is not None and pointer[2]
        click = down and not self.held
        self.held = down

        def over(x,y,w,h):
            return pointer is not None and abs(pointer[0]-x)<w and abs(pointer[1]-y)<h

        def pressed(x,y,w,h):
            if click and over(x,y,w,h):
                ui.pressed = True
                return True
            return False

        for mode,title,x in TABS:
            lit = self.mode==mode
            rectangle(ui,x,800,145,30,"#2b4952" if lit or over(x,800,145,30) else "#1c303c",
                      "#eed39a" if lit else "#345460")
            ui.label(title,(x,800),"#f3d9a1" if lit else "#c4d2b8",1.25)
            if not lit and pressed(x,800,145,30):
                self.toggle(mode,session)
        rectangle(ui,1520,800,34,30,"#2b4952" if over(1520,800,34,30) else "#1c303c","#345460")
        for side in (-1,1):
            ui.segment((1508,800-12*side),(1532,800+12*side),"#e8dcb9",3)
        if pressed(1520,800,34,30):
            self.mode = None
        if self.mode=="map":
            self.atlas.draw(ui,session,over,pressed,pointer)
            ui.end_canvas()
            return
        titles = self.sections(session)
        if titles:
            self.draw_sections(ui,titles,over,pressed)
        cards = self.cards(session) if self.mode else []
        if cards:
            card = self.choose(ui,cards)
            card = self.draw_grid(ui,cards,card,over,pressed)
            self.draw_card(ui,session,card,over,pressed)
        elif self.mode:
            ui.label("Nothing here yet.",(800,400),"#9bbab6",1.3)
        ui.end_canvas()

    def draw_sections(self,ui,titles,over,pressed):
        step = 0
        for side,x in ((-1,75),(1,975)):
            ink = "#eed39a" if over(x,725,28,24) else "#9bbab6"
            ui.polygon(((x-9*side,713),(x+11*side,725),(x-9*side,737)),fill=ink)
            if pressed(x,725,28,24):
                step = side
        ui.label(titles[self.section],(525,725),"#d0e7ca",1.3)
        if step:
            self.section = (self.section+step)%len(titles)
            self.selected,self.notice = None,""

    def choose(self,ui,cards):
        """Selected card, moved with the arrows."""
        names = [card.item for card in cards]
        index = names.index(self.selected) if self.selected in names else 0
        move = (ui.key("right")-ui.key("left"))+COLUMNS*(ui.key("down")-ui.key("up"))
        if move:
            index = max(0,min(len(cards)-1,index+move))
            self.notice = ""
        self.selected = names[index]
        return cards[index]

    def draw_grid(self,ui,cards,chosen,over,pressed):
        size = COLUMNS*ROWS
        page,pages = cards.index(chosen)//size,(len(cards)+size-1)//size
        for index,card in enumerate(cards[page*size:(page+1)*size]):
            x,y = 148+index%COLUMNS*188,615-index//COLUMNS*160
            if pressed(x,y,88,74):
                chosen,self.selected,self.notice = card,card.item,""
            lit = card is chosen
            rectangle(ui,x,y,88,74,"#2b4952" if lit or over(x,y,88,74) else "#1c303c",
                      "#eed39a" if lit else GOOD if card.current else "#345460")
            draw_icon(ui,card.item,x,y+16,74)
            name = item_name(card.item)
            ui.label(name,(x,y-52),"#f3edda",min(1.05,23/len(name)))
            if card.amount>1 or self.mode=="inventory":
                ui.label(f"x{card.amount}",(x+80,y+56),"#efd08a",.95,"left")
        if pages>1:
            for index in range(pages):
                x = 525+(index-(pages-1)/2)*34
                ui.circle((x,28),8,fill="#eed39a" if index==page else "#345460")
                if pressed(x,28,17,20):
                    self.selected = cards[index*size].item
        return chosen

    def draw_card(self,ui,session,card,over,pressed):
        """Panel of the selected item: model, materials and action."""
        rectangle(ui,1303,391,257,366,"#152c33","#345460")
        draw_model(ui,card.item,1303,605,112,ui.time()*.9)
        ui.label(item_name(card.item),(1303,455),"#f3d9a1",1.55)
        y = 412
        if self.mode=="inventory":
            ui.label(tr('Quantity: {0}',card.amount),(1303,y),"#efd08a",1.2)
            y -= 42
        stock = getattr(session.world,"inventory",{})
        for name,amount in card.costs:
            have = stock.get(name,0)
            draw_icon(ui,name,1085,y,34)
            ui.label(item_name(name),(1115,y),"#f3edda",1.2,"right")
            ui.label(f"{have}/{amount}",(1530,y),GOOD if have>=amount else BAD,1.2,"left")
            y -= 42
        for line in wrap(translate(card.detail),44):
            ui.label(line,(1303,y),"#c4d2b8",1.15)
            y -= 27
        lines = wrap(translate(self.notice or card.notice),44)
        for index,line in enumerate(lines):
            ui.label(line,(1303,112+27*(len(lines)-1-index)),"#f3d9a1",1.15)
        if card.action:
            label,use = card.action
            near = over(1303,62,215,28)
            rectangle(ui,1303,62,215,28,"#3d6a5a" if near else "#2c5147","#eed39a")
            ui.label(label,(1303,62),"#f3edda",1.3)
            if pressed(1303,62,215,28) or ui.key("enter"):
                use(ui)
