import math

from .biomes import HIGHLANDS, WOODLAND, RIVERBANK
from .watchtower import BRIDGE, CONSOLE

INK, GRID = "#111d22", "#2c4144"
GOLD, MINT, PAPER = "#f4d28d", "#8ce0cb", "#dce9dd"
PALETTE = ("#202c34","#638454","#335f4b","#87816a","#b59d69","#436e8a")
PLOT = (76,89,956,597)


def rect(ui,x,y,w,h,fill,edge=None):
    ui.polygon(((x,y),(x+w,y),(x+w,y+h),(x,y+h)),fill=fill,color=edge or fill,width=1)


class Chart:
    def __init__(self, world, saved=None):
        self.width,self.length = world.width,world.length
        self.tile = max(2,math.ceil(max(self.width,self.length)/256))
        self.cols = math.ceil(self.width/self.tile)
        self.rows = math.ceil(self.length/self.tile)
        saved = saved or {}
        self.seen = {i for i in saved.get("seen",()) if isinstance(i,int) and 0<=i<self.cols*self.rows}
        pin = saved.get("pin")
        self.pin = (tuple(pin) if isinstance(pin,(list,tuple)) and len(pin)==2
                    and all(isinstance(v,(int,float)) for v in pin) and self.known(*pin) else None)
        self.last = None
        self.center = [0.,0.]
        self.zoom = 1.0
        self.mouse_held = False

    def snapshot(self):
        return {"seen":sorted(self.seen),"pin":list(self.pin) if self.pin is not None else None}

    def known(self,x,z):
        return (0<=x<self.width and 0<=z<self.length
                and int(z//self.tile)*self.cols+int(x//self.tile) in self.seen)

    def reveal(self,x,z):
        c,r = int(x//self.tile),int(z//self.tile)
        if self.last == (c,r):
            return False
        self.last = c,r
        old = len(self.seen)
        radius = max(1,math.ceil(7/self.tile))
        for b in range(max(0,r-radius),min(self.rows,r+radius+1)):
            for a in range(max(0,c-radius),min(self.cols,c+radius+1)):
                if (a-c)**2+(b-r)**2 <= radius**2:
                    self.seen.add(b*self.cols+a)
        return len(self.seen) != old

    def recenter(self,pos):
        self.center[:] = pos[0],pos[2]

    def move(self,dx,dz,dt):
        speed = 42*dt/self.zoom
        self.center[0] = max(0,min(self.width,self.center[0]+dx*speed))
        self.center[1] = max(0,min(self.length,self.center[1]+dz*speed))

    def magnify(self,steps):
        self.zoom = max(.25,min(4.,self.zoom*1.3**max(-8,min(8,steps))))

    def mark(self,x,z):
        if not self.known(x,z):
            return False
        self.pin = float(x),float(z)
        return True

    def direction(self,pos):
        x,z = self.pin[0]-pos[0],self.pin[1]-pos[2]
        distance = math.hypot(x,z)
        if distance < 1:
            return "Waypoint reached"
        compass = ("N","NE","E","SE","S","SW","W","NW")
        heading = int((math.atan2(x,z)/math.tau*8+.5)%8)
        return "Waypoint  %d blocks  %s" % (round(distance),compass[heading])

    def region(self):
        span = int(max(10,min(116,40/self.zoom))/self.tile)+1
        nx,nz = min(self.cols,span),min(self.rows,span)
        x = max(0,min(self.cols-nx,int(self.center[0]/self.tile)-nx//2))
        z = max(0,min(self.rows-nz,int(self.center[1]/self.tile)-nz//2))
        return x,z,nx,nz

    def draw(self,ui,game,active):
        ui.begin_canvas((0,1600),(0,728),height=.455,equal=False,mouse=active,background=INK)
        ui.label("F I E L D   M A P",(76,671),GOLD,1.8,"right")
        ui.label("Surveyed ground and landmarks",(76,628),PAPER,.94,"right")
        ui.label("N  ↑",(956,628),GOLD,.95,"left")
        left,bottom,right,top = PLOT
        rect(ui,left,bottom,right-left,top-bottom,"#18272c",GRID)
        x0,z0,nx,nz = self.region()
        scale = min((right-left-30)/nx,(top-bottom-24)/nz)
        x = (left+right-nx*scale)/2
        y = (bottom+top-nz*scale)/2

        def project(px,pz):
            return x+(px/self.tile-x0)*scale,y+(pz/self.tile-z0)*scale

        values = bytearray()
        for row in range(z0+nz-1,z0-1,-1):
            for col in range(x0,x0+nx):
                if row*self.cols+col not in self.seen:
                    values.append(0)
                    continue
                wx = min(self.width-1,col*self.tile+self.tile//2)
                wz = min(self.length-1,row*self.tile+self.tile//2)
                h,biome,_,_ = game.world.column(wx,wz)
                values.append(5 if h<game.world.sea else 2 if biome==WOODLAND else
                              3 if biome==HIGHLANDS else 4 if biome==RIVERBANK else 1)
        ui.cells(bytes(values),nx,PALETTE,low=(x,y),high=(x+nx*scale,y+nz*scale))
        for col in range(nx+1):
            if (x0+col)%4==0:
                xx=x+col*scale
                ui.segment((xx,y),(xx,y+nz*scale),"#90aba02c",1)
        for row in range(nz+1):
            if (z0+row)%4==0:
                yy=y+row*scale
                ui.segment((x,yy),(x+nx*scale,yy),"#90aba02c",1)

        def marker(px,pz,color,label):
            a,b = project(px,pz)
            if x+9<=a<=x+nx*scale-9 and y+9<=b<=y+nz*scale-9:
                ui.polygon(((a,b+8),(a+8,b),(a,b-8),(a-8,b)),fill=color,color=INK,width=1)
                if a>x+nx*scale-112:
                    ui.label(label,(a-13,b),PAPER,.81,"left")
                else:
                    ui.label(label,(a+13,b),PAPER,.81,"right")

        camp_pin = self.pin is not None and math.dist(self.pin,(18.5,16.5))<self.tile
        beacon_pin = (self.pin is not None and game.challenge and game.challenge.lit
                      and math.dist(self.pin,(CONSOLE[0],CONSOLE[2]))<self.tile)
        marker(18.5,16.5,GOLD,"Camp / waypoint" if camp_pin else "Camp")
        if self.pin and not (camp_pin or beacon_pin):
            marker(*self.pin,MINT,"Waypoint")
        if game.challenge:
            if game.challenge.next_span(game.world) is None:
                a,b = project(BRIDGE[0][0]+.5,BRIDGE[0][2])
                c,d = project(BRIDGE[-1][0]+.5,BRIDGE[-1][2]+1)
                if x<=a<=x+nx*scale and y<=min(b,d)<=max(b,d)<=y+nz*scale:
                    ui.segment((a,b),(c,d),GOLD,3)
            if game.challenge.lit:
                marker(CONSOLE[0],CONSOLE[2],"#ffb960","Beacon / waypoint" if beacon_pin else "Watchtower beacon")
        px,_,pz = game.pos
        a,b = project(px,pz)
        if x<=a<=x+nx*scale and y<=b<=y+nz*scale:
            sn,cs = math.sin(game.yaw),math.cos(game.yaw)
            ui.polygon(((a+sn*13,b+cs*13),(a-sn*8+cs*7,b-cs*8-sn*7),
                        (a-sn*5,b-cs*5),(a-sn*8-cs*7,b-cs*8+sn*7)),
                       fill="#f3f5e1",color=INK,width=2)
        a,b = project(*self.center)
        if x+8<=a<=x+nx*scale-8 and y+8<=b<=y+nz*scale-8:
            ui.segment((a-6,b),(a+6,b),MINT,1)
            ui.segment((a,b-6),(a,b+6),MINT,1)

        click = ui.mouse() if active else None
        held = bool(click and click[2])
        changed = False
        if held and not self.mouse_held:
            a,b,_ = click
            if x<=a<x+nx*scale and y<=b<y+nz*scale:
                changed = self.mark((x0+(a-x)/scale)*self.tile,(z0+(b-y)/scale)*self.tile)
                game.say("Waypoint set." if changed else "Explore this area before marking it.")
        self.mouse_held = held
        rect(ui,1000,89,517,508,"#18272c",GRID)
        for label,yy,color,size in (
                ("POSITION",552,GOLD,1.12),("X %04d   /   Z %04d" % (px,pz),516,PAPER,1.05),
                ("%d%% surveyed" % round(100*len(self.seen)/(self.cols*self.rows)),483,MINT,.95),
                ("LEGEND",428,GOLD,1.12),("Camp  ·  Waypoint  ·  Restored beacon",394,PAPER,.93),
                ("Unsurveyed ground is shown in charcoal.",365,"#a4b9b4",.84),
                ("CONTROLS",309,GOLD,1.12),("Arrows / stick   Pan   ·   Wheel / triggers   Zoom",271,PAPER,.93),
                ("Click / E / A   Mark surveyed ground",238,PAPER,.93),
                ("Delete / X   Clear   ·   Space / Y   Recenter",205,PAPER,.93),
                ("K / Back   Return to the world",160,MINT,.95)):
            ui.label(label,(1035,yy),color,size,"right")
        ui.end_canvas()
        return changed
