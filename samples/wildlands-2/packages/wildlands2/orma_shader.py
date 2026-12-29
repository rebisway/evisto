"""Sky, light and materials of Orma, from the ochre desert to the green planet.

params[3]: position of the player from the origin of the model, then climate (fraction, 0 to 1)
+ clouds (units, 0 to 9) + rings of chunks which hide the distant relief (tens).
"""

from . import voxels
from .hotbar import tool_shader
from .render import SHADER

NOISE = SHADER[:SHADER.index("vec3 sky(")]

MATERIALS = "".join(f"const int M_{name}={value};\n" for name, value in vars(voxels).items()
                    if name.isupper() and isinstance(value, int) and value != voxels.GROUND
                    or name == "SOLAR")

ORMA_SHADER = tool_shader(MATERIALS+NOISE+"""
float soft(vec2 p) { return QUALITY==0?valueNoise(p): .62*valueNoise(p)+.38*valueNoise(p*2.7+7.); }
float green(vec2 p, float climate) {
    float n=.6*valueNoise(p*.045)+.28*valueNoise(p*.21)+.12*valueNoise(p*1.7);
    return smoothstep(n-.05,n+.07,climate*1.12-.06);
}
vec3 horizon(float climate) { return mix(vec3(.80,.55,.44),vec3(.70,.82,.88),smoothstep(.05,.75,climate)); }
vec3 sky(vec3 d, float climate, float clouds) {
    float up=max(d.y,0.);
    float alive=smoothstep(.05,.75,climate);
    vec3 low=horizon(climate);
    vec3 high=mix(vec3(.23,.13,.36),vec3(.17,.38,.70),alive);
    vec3 color=mix(low,high,pow(up,.5));
    vec3 toSun=normalize(vec3(-.55,.62,-.42));
    float glow=max(dot(d,toSun),0.);
    color+=mix(vec3(1.,.72,.5),vec3(1.,.9,.65),alive)*(smoothstep(.9983,.9993,glow)+.28*pow(glow,28.)+.12*pow(glow,4.));
    // A ringed neighbour planet, fainter once the air is thick.
    vec3 planet=normalize(vec3(.62,.36,.70));
    vec3 side=normalize(cross(planet,vec3(.25,1.,0.))), over=cross(side,planet);
    vec2 disc=vec2(dot(d,side),dot(d,over))/.17;
    float front=step(0.,dot(d,planet)), r=length(disc);
    float fade=mix(.8,.3,alive);
    vec3 globe=mix(vec3(.62,.42,.55),vec3(.88,.70,.60),.5+.5*sin(disc.y*11.+disc.x*1.5));
    color=mix(color,globe*(.55+.55*clamp(dot(disc,vec2(-.6,.6))+.45,0.,1.)),front*(1.-smoothstep(.97,1.,r))*fade);
    vec2 band=vec2(disc.x,disc.y*3.6-disc.x*.9);
    float ring=smoothstep(1.25,1.3,length(band))*(1.-smoothstep(1.8,1.86,length(band)));
    color=mix(color,vec3(.93,.80,.72),front*ring*fade*.6*(r<1.&&disc.y>disc.x*.25?0.:1.));
    // Two layers of far mountains and mesas.
    float angle=atan(d.x,d.z)*3.;
    float far=.045+.085*valueNoise(vec2(angle*2.2+4.,1.))+.02*valueNoise(vec2(angle*9.,3.));
    float mesa=.02+.07*smoothstep(.45,.55,valueNoise(vec2(angle*1.4,9.)))+.015*valueNoise(vec2(angle*13.,5.));
    color=mix(color,mix(low,high,.42),1.-smoothstep(far-.004,far,d.y));
    color=mix(color,mix(low,mix(vec3(.45,.27,.27),vec3(.32,.46,.44),alive),.45),1.-smoothstep(mesa-.004,mesa,d.y));
    if(up>.01) {
        vec2 drift=d.xz/(up+.16)*1.2+vec2(param[0].w*.008,0.);
        float cover=mix(.66,.52,alive)-clouds*.045;
        float cloud=smoothstep(cover,cover+.24,soft(drift))*smoothstep(.03,.25,up);
        vec3 lit=mix(mix(vec3(.86,.62,.58),vec3(1.,.98,.94),alive),vec3(.42,.46,.52),clouds*.09);
        color=mix(color,lit,cloud*.85);
        color=mix(color,vec3(.45,.49,.55),clouds*.05);
    }
    return color;
}
vec4 shade(vec3 p, vec3 normal, vec2 uv) {
    int item=int(uv.x+.5);
    vec3 n=normalize(normal);
    float climate=fract(param[3].w), clouds=mod(floor(param[3].w),10.);
    if(item==19) return vec4(sky(-n,climate,clouds),1.);
    float away=distance(p,param[3].xyz);
    float age=1.;
    if(item==M_FAR || item==M_CROWN) {
        // The distant relief leaves room for the blocks near the player.
        vec2 gap=abs(p.xz-param[3].xz);
        if(max(gap.x,gap.y)<floor(param[3].w*.1)*16.-2.) discard;
    }
    if(item==M_CROWN || item==M_TUFTS) {
        // Wild plants: uv.y holds the climate they need (whole part) and their height (fraction).
        float grown=clamp((climate-floor(uv.y)*.01)*9.,0.,1.);
        if(fract(uv.y)>grown || grown<=0.) discard;
        if(item==M_TUFTS) {
            float across=(p.x+p.z)*9.;
            if(fract(p.y)>.15+.45*hash2(vec2(floor(across),floor(p.x))) || abs(fract(across)-.5)>.42-fract(p.y)*.5) discard;
        }
    }
    bool top=abs(n.y)>.5;
    vec2 cell=top?p.xz:(abs(n.x)>.5?p.zy:p.xy);
    float coarse=soft(cell*.45);
    float fine=QUALITY>0 && away<34.?valueNoise(cell*9.):.5;
    vec3 color=vec3(.5);
    vec3 dust=mix(vec3(.50,.33,.22),vec3(.80,.60,.40),coarse*.75+fine*.25);
    vec3 grass=mix(vec3(.13,.27,.10),vec3(.42,.55,.20),coarse*.7+fine*.3);
    float glowing=0.;
    float edge=min(min(fract(cell.x),1.-fract(cell.x)),min(fract(cell.y),1.-fract(cell.y)));
    if(item==M_SAND || item==M_FAR) {
        color=dust*(.97+.045*sin((cell.x*.5+cell.y*1.7+coarse*3.)*3.)*(1.-smoothstep(12.,45.,away)));
        if(!top || (item==M_FAR && n.y<.86)) {
            float strata=valueNoise(vec2(p.y*1.35,1.5))*.65+.35*valueNoise(vec2(p.y*4.1,cell.x*.12));
            color=mix(vec3(.38,.20,.16),vec3(.80,.50,.33),strata)*(.86+.2*fine);
        }
        float rise=item==M_FAR?smoothstep(.55,.9,n.y):top?1.:smoothstep(.72,.95,fract(p.y))*.8;
        color=mix(color,grass,green(p.xz,climate)*rise*(1.-smoothstep(88.,112.,p.y)*.7));
    } else if(item==M_ROCK || item==M_DARK) {
        float strata=valueNoise(vec2(p.y*1.35,1.5))*.65+.35*valueNoise(vec2(p.y*4.1,cell.x*.12));
        color=item==M_ROCK?mix(vec3(.38,.20,.16),vec3(.80,.50,.33),strata):mix(vec3(.13,.11,.15),vec3(.33,.27,.31),strata);
        color*=.82+.28*fine;
        if(top) color=mix(color,grass,green(p.xz,climate)*.75);
    } else if(item==M_ROAD) {
        color=mix(vec3(.50,.36,.27),vec3(.68,.53,.40),coarse)*(.88+.2*fine);
        color=mix(color,grass,green(p.xz*1.4+9.,climate)*.4);
    } else if(item==M_HULL || item==M_BLUE) {
        vec2 plate=fract(cell*vec2(1.,.5));
        color=mix(vec3(.72,.74,.76),vec3(.90,.90,.87),coarse);
        color*=.80+.20*smoothstep(.0,.05,edge);
        if(item==M_BLUE) { color=vec3(.20,.24,.28)*(.8+.3*coarse);
            if(top||edge>.16) { color=mix(color,vec3(.10,.42,.50),.7); glowing=.25*step(.55,fract(cell.y*5.)); } }
    } else if(item==M_FRAME) color=mix(vec3(.17,.19,.22),vec3(.34,.36,.39),coarse)*(.75+.25*smoothstep(0.,.05,edge));
    else if(item==M_GLASS) {
        float glint=abs(fract(cell.x+cell.y)-.5);
        if(edge>.045 && (glint>.03 || fract(cell.y)<.55 || fract(cell.x)<.55)) discard;
        color=edge<=.045?vec3(.82,.86,.88):vec3(.72,.90,.96);
    } else if(item==M_PIPE) color=mix(vec3(.13,.36,.58),vec3(.27,.58,.80),coarse);
    else if(item==M_GREEN) { color=vec3(.30,.92,.48); glowing=.45; }
    else if(item==M_RED) { color=vec3(.86,.20,.14); glowing=.18; }
    else if(item==M_SOLAR) { vec2 grid=fract(cell*4.);
        color=mix(vec3(.05,.11,.26),vec3(.16,.32,.60),coarse)*(min(grid.x,grid.y)<.1?1.9:1.); }
    else if(item==M_SOIL || item==M_HUMUS) {
        float furrow=.5+.5*sin(p.x*12.566);
        color=item==M_SOIL?mix(vec3(.20,.12,.08),vec3(.42,.27,.17),furrow*.7+fine*.3)
                      :mix(vec3(.12,.09,.06),vec3(.27,.24,.12),furrow*.4+fine*.6);
    } else if(item==M_LEAF) color=mix(vec3(.12,.26,.20),vec3(.42,.66,.36),fine);
    else if(item==M_VIOLET) { color=mix(vec3(.32,.13,.55),vec3(.80,.55,1.),fract(p.y*.6+coarse)); glowing=.18; }
    else if(item==M_RELIC) { float line=step(.86,fract(cell.x*.5+floor(cell.y)*.37))+step(.93,fract(cell.y));
        color=mix(vec3(.12,.17,.20),vec3(.24,.34,.36),coarse);
        if(line>.5) { color=vec3(.28,.86,.80); glowing=.3; } }
    else if(item==M_TRUNK) color=mix(vec3(.16,.13,.20),vec3(.36,.30,.34),fine);
    else if(item==M_CROWN) color=n.y<-.5?vec3(.20,.16,.20):mix(vec3(.05,.22,.21),vec3(.17,.44,.34),coarse);
    else if(item==M_CANOPY) { color=mix(vec3(.04,.20,.22),vec3(.17,.48,.40),coarse*.6+fine*.4)*(.8+.3*n.y);
        if(away<60. && hash2(floor(cell*5.))>.93) { color=vec3(.93,.90,.42); glowing=.3; } }
    else if(item==M_BULB) { color=mix(vec3(.80,.28,.06),vec3(1.,.63,.18),fine); glowing=.15; }
    else if(item==M_BRONZE) color=mix(vec3(.45,.29,.16),vec3(.80,.58,.34),coarse)*(.78+.22*smoothstep(0.,.05,edge));
    else if(item==M_ORE) color=mix(vec3(.40,.24,.20),vec3(.20,.72,.52),smoothstep(.45,.6,soft(cell*3.1)));
    else if(item==M_SILICA) { color=mix(vec3(.44,.30,.28),vec3(.86,.90,1.),smoothstep(.5,.62,soft(cell*3.4))); }
    else if(item==M_CLOTHING) color=vec3(.92,.91,.88);
    else if(item==M_BELT) { color=vec3(.16,.17,.19); if(fract(p.z*1.5+p.x*1.5-param[0].w*.9)<.22) color=vec3(.80,.58,.18); }
    else if(item==M_PAD) { vec2 slab=abs(fract(cell*.5)-.5);
        color=mix(vec3(.46,.47,.48),vec3(.66,.66,.64),coarse)*(.8+.2*smoothstep(.0,.05,edge));
        if(max(slab.x,slab.y)>.47) color=vec3(.80,.58,.26); }
    else if(item==M_TUFTS) color=mix(vec3(.14,.30,.12),vec3(.55,.68,.28),fract(p.y)*1.8);
    else if(item==M_CONSOLE) { color=vec3(.20,.24,.28)*(.8+.3*coarse);
        color*=.75+.25*smoothstep(0.,.05,edge);
        if(top && edge>.12) { color=vec3(.08,.26,.33); if(fract(cell.y*6.)<.3 && fract(cell.x*3.)<.7) { color=vec3(.36,.78,.76); glowing=.2; } }
        else if(!top && fract(cell.y)>.70 && fract(cell.y)<.80 && edge>.1) { color=vec3(.36,.78,.76); glowing=.2; } }
    else if(item==M_FLUID || item==4) {
        vec2 flow=cell*3.+vec2(param[0].w*.35,param[0].w*.2);
        color=mix(vec3(.06,.30,.40),vec3(.45,.80,.84),soft(flow));
    } else if(item==M_CROP) color=mix(vec3(.16,.34,.10),vec3(.52,.72,.24),fine);
    else if(item==9 || item==5) { color=vec3(1.,.80,.30); glowing=.35; }
    else if(item==2 || item==6) color=vec3(.50,.54,.58);
    else if(item==3) color=vec3(.30,.20,.14);
    else if(item==16) color=vec3(.86,.86,.82);
    else if(item==17) color=vec3(.72,.50,.36);
    else if(item==18) color=vec3(.82,.46,.18);
    float sun=max(dot(n,normalize(vec3(-.55,.86,-.42))),0.);
    float corner=1.-.17*clamp(uv.y,0.,3.);
    if(item==M_TUFTS || item==M_CROWN) corner=1.;
    vec3 ambient=mix(vec3(.60,.50,.58),vec3(.56,.64,.72),climate)*(.86+.18*n.y);
    vec3 beam=mix(vec3(.74,.55,.36),vec3(.70,.60,.42),climate)*(1.-clouds*.085);
    vec3 lit=color*(ambient+beam*sun)*corner;
    color=mix(lit,color*1.25,glowing);
    float haze=smoothstep(40.,430.,away);
    return vec4(mix(color,horizon(climate),pow(haze,.7)*.88),1.);
}
""")
