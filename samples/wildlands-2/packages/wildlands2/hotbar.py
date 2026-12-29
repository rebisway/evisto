"""Inventory-backed quick slots and first-person scene3d tool instances."""

import math

from .campaign import AWAKENING, DEPTHS, FORGE, HEIGHT, SIZE
from .item_models import PALETTE, preview_vertices
from .render import SHADER

SLOTS = (("7","axe","axe","Axe"),("8","pick","reinforced pickaxe","Pickaxe"),
         ("9","torch","torches","Torch"))
SLOT_KEYS = {key:slot for key,slot,_,_ in SLOTS}
MATERIAL_BASE = 32
DURATION = .45
palette = ",".join("vec3("+",".join(f"{int(c[i:i+2],16)/255:.4f}" for i in (1,3,5))+")"
                   for c in PALETTE)


def tool_shader(source):
    """Add the materials of the tools and items to a scene shader."""
    return source.replace("    vec3 n=normalize(normal);",f"""    vec3 n=normalize(normal);
    if(param[3].w<-.5) {{
        // Cloth of a flag, or skin of a ball: see flags.py. The last digit tells the planet.
        int kind=int(.5-param[3].w);
        vec3 tint=param[1].rgb;
        if(kind<3) {{
            vec2 middle=(uv-.5)*vec2(1.6,1.);
            float ray=length(middle);
            if(uv.x<.07) tint*=.7;
            if(ray<.2 || ray<.36 && ray>.25 && fract(atan(middle.y,middle.x)*1.2732+.5)<.45) tint=vec3(.97,.86,.52);
        }} else if(fract(uv.x*3.)<.5) tint=vec3(.95,.92,.84);
        float light=.62+.42*max(0.,dot(n,normalize(vec3(-.55,.86,-.42))));
        float veil=kind%2==1?smoothstep(20.,54.,distance(p,param[3].xyz))*.86:0.;
        return vec4(mix(tint*light,vec3(.72,.82,.82),veil),1.);
    }}
    if(item>={MATERIAL_BASE} && item<{MATERIAL_BASE+len(PALETTE)}) {{
        vec3 tools[{len(PALETTE)}] = vec3[]({palette});
        float light=.60+.46*max(0.,dot(n,normalize(vec3(.4,.8,.5))));
        vec3 material=tools[clamp(item-{MATERIAL_BASE},0,{len(PALETTE)-1})];
        if(item=={MATERIAL_BASE+9}) material*=1.24+.12*sin(param[0].w*19.);
        return vec4(material*light,1.);
    }}""")


TOOL_SHADER = tool_shader(SHADER)


class Hotbar:
    slots = SLOTS

    def __init__(self, selection):
        self.selection = selection if selection in SLOT_KEYS.values() else None
        self.meshes = {}
        self.swing = 0.
        self.swing_item = None
        self.pressed = False
        self.notice = ""

    def stock(self,session):
        if not session.campaign:
            return {}
        districts = session.campaign.districts
        valley = districts[AWAKENING].quest.inventory
        forge = districts[FORGE].quest.inventory
        depths = districts[DEPTHS].quest
        pick = "metal pick" if depths.stage>=1 else "reinforced pickaxe"
        return {"axe":("axe",valley.get("axe",0)),
                "pick":(pick,1 if depths.stage>=1 else forge.get(pick,0)),
                "torch":("torches",valley.get("torches",0))}

    def equip(self,session,slot):
        if slot is None:
            self.selection = None
            self.notice = ""
            return True
        item,count = self.stock(session).get(slot,(None,0))
        if not count:
            self.notice = "That slot is empty."
            return False
        self.selection = slot
        self.notice = ""
        return True

    def animate(self,session,action):
        item,count = self.stock(session).get(action,(None,0))
        if count:
            self.selection = action
        self.swing_item = item if count else "hand"
        if action=="torch":
            self.swing_item = "torches"
        self.swing = DURATION

    def plant(self,session):
        if self.selection!="torch" or not self.stock(session).get("torch",("",0))[1]:
            self.notice = "Equip a torch from slot 9."
            return False
        campaign = session.campaign
        x,y,z = session.position
        target = (math.floor(x+1.35*math.sin(session.yaw)),math.floor(y),
                  math.floor(z+1.35*math.cos(session.yaw)))
        a,b,c = target
        support = campaign.block(a,b-1,c)
        if (not (0<=a<SIZE and 0<b<HEIGHT and 0<=c<SIZE)
                or target in campaign.torches or support in (None,4,12,13)
                or campaign.block(a,b,c) is not None):
            self.notice = "Aim at an empty tile with solid ground."
            return False
        if not campaign.districts[AWAKENING].quest.pay(torches=1):
            return False
        campaign.torches.add(target)
        self.animate(session,"torch")
        self.notice = "Torch placed."
        return True

    def held_item(self,session):
        if self.swing>0:
            return self.swing_item
        item,count = self.stock(session).get(self.selection,(None,0))
        return item if count else None

    def release(self,ui):
        for handle in self.meshes.values():
            ui.mesh_release(handle)
        self.meshes.clear()

    def mesh(self,ui,item):
        if item not in self.meshes:
            vertices = preview_vertices(item)
            for i in range(6,len(vertices),8):
                vertices[i] += MATERIAL_BASE
            self.meshes[item] = ui.mesh_upload(vertices)
        return self.meshes[item]

    def scene(self,ui,session,eye,dt):
        result = []
        campaign = session.campaign
        if campaign:
            x,y,z = session.position
            for a,b,c in sorted(campaign.torches):
                if (a-x)**2+(b-y)**2+(c-z)**2 <= 48**2:
                    result.append({"mesh":self.mesh(ui,"torches"),"at":(a+.5,b+.34,c+.5),"scale":.39})
        controls = session.controls
        if not session.overlook and not controls.third_person:
            item = self.held_item(session)
            if item:
                phase = 1-self.swing/DURATION if self.swing else 0
                sweep = math.sin(math.pi*phase)**2
                yaw, pitch = session.yaw, controls.pitch
                sn,cs = math.sin(yaw),math.cos(yaw)
                sp,cp = math.sin(pitch),math.cos(pitch)

                def place(right, up, forward):
                    """Camera space to world space."""
                    depth = forward*cp-up*sp
                    return (eye[0]+sn*depth+cs*right, eye[1]+forward*sp+up*cp,
                            eye[2]+cs*depth-sn*right)

                offset = (.36-sweep*.22, -.37+sweep*.09, .82+sweep*.14)
                result.append({"mesh":self.mesh(ui,item),"at":place(*offset),"scale":.30,
                               "turn":(yaw/math.tau-.12-sweep*.16,.06+sweep*.23-pitch/math.tau,-.07+sweep*.11)})
                if item!="hand":
                    grip = place(offset[0]-.064, offset[1]-.144, offset[2]-.05)
                    result.append({"mesh":self.mesh(ui,"grip"),"at":grip,"scale":.29,
                                   "turn":(yaw/math.tau,-.03+sweep*.15-pitch/math.tau,-.09+sweep*.11)})
        self.swing = max(0.,self.swing-dt)
        return result
