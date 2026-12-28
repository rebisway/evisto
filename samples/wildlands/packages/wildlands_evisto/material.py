MATERIAL = r"""
float hash2(vec2 p) {
    vec3 v = fract(vec3(p.xyx)*.1031);
    v += dot(v,v.yzx+33.33);
    return fract((v.x+v.y)*v.z);
}
float noise2(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash2(i),hash2(i+vec2(1,0)),f.x),
               mix(hash2(i+vec2(0,1)),hash2(i+1.),f.x),f.y);
}
vec3 skyColor(vec3 ray) {
    vec3 sun=normalize(vec3(-.44,.37,.81));
    float elevation=max(ray.y,0.);
    vec3 sky=mix(vec3(.86,.79,.60),vec3(.23,.48,.68),pow(elevation,.43));
    float glow=max(dot(ray,sun),0.);
    sky+=vec3(.32,.23,.09)*pow(glow,12.);
    sky=mix(sky,vec3(1.,.92,.67),smoothstep(.9982,.9991,glow));
    vec2 q=ray.xz/(max(ray.y,.04)+.24)*5.+vec2(param[0].w*.025,0);
    float cloud=.67*noise2(q)+.23*noise2(q*2.7)+.10*noise2(q*7.3);
    cloud=smoothstep(.57,.74,cloud)*smoothstep(.01,.17,elevation);
    return mix(sky,vec3(.99,.88,.72),cloud*.78);
}
vec4 shade(vec3 p, vec3 normal, vec2 uv) {
    mat4 vp=mat4(param[4],param[5],param[6],param[7]);
    vec4 clip=vp*vec4(p,1.);
    vec3 w=p/1.25;                      // position in blocks (SCALE of terrain.py)
    vec3 q=w, n=normalize(normal);
    // the eye is where clip x, y and w vanish
    mat3 a=mat3(vp[0].xyw,vp[1].xyw,vp[2].xyw);
    vec3 eye=-(inverse(a)*vp[3].xyw)/1.25;
    vec3 farRay=normalize(w-eye);
    int material=int(uv.x+.5);
    bool beacon=mod(floor(param[3].w/2.),2.)>.5;
    vec3 color=vec3(.44,.48,.49);
    if(material==11) color=skyColor(farRay);
    else if(material>=21 && material<=24) {
        float facing=.62+.38*abs(dot(n,farRay));
        if(material==21) color=vec3(.44,.26,.13)*facing;
        if(material==22) color=vec3(.24,.17,.12)*facing;
        if(material==23) color=vec3(.48,.60,.63)*facing;
        if(material==24) color=vec3(.80,.89,.88)*facing;
    }
    else {
        vec2 face=abs(n.y)>.5?q.xz:(abs(n.x)>.5?q.zy:q.xy);
        float chips=hash2(floor(face*12.));
        float mottling=noise2(face*3.2);
        float variation=.80+.22*mottling+.10*chips;
        if(material==1 || material==12 || material==13) {
            vec3 moss=mix(vec3(.22,.37,.16),vec3(.62,.67,.29),mottling*.8+chips*.2);
            if(material==12) moss=mix(vec3(.10,.24,.14),vec3(.37,.52,.24),mottling*.75+chips*.25);
            if(material==13) moss=mix(vec3(.31,.35,.24),vec3(.62,.62,.40),mottling*.82+chips*.18);
            vec3 earth=vec3(.43,.30,.20)*variation;
            color=n.y>.5?moss:mix(earth,moss,step(.77-chips*.10,fract(q.y)));
        }
        if(material==2) color=mix(vec3(.27,.18,.13),vec3(.58,.42,.28),mottling*.75+chips*.25);
        if(material==3 || material==7 || material==10) {
            float layer=.5+.5*sin(face.y*15.+noise2(face*4.)*2.);
            color=mix(vec3(.30,.36,.38),vec3(.62,.66,.63),mottling*.65+layer*.22+chips*.13);
            if(material==7 && hash2(floor(face*7.)+31.)>.76) color=mix(color,vec3(.83,.43,.22),.78);
            if(material==10) color*=.63;
        }
        if(material==4) {
            float bark=noise2(face*vec2(26.,3.));
            float rings=.5+.5*sin(length(fract(face)-.5)*79.+mottling*2.);
            color=abs(n.y)>.5?mix(vec3(.55,.32,.16),vec3(.76,.54,.31),rings):mix(vec3(.23,.15,.11),vec3(.51,.32,.17),bark);
        }
        if(material==5) color=mix(vec3(.11,.29,.19),vec3(.39,.58,.31),mottling*.75+chips*.25);
        if(material==6) {
            float seam=step(.055,fract(face.y*4.));
            float grain=noise2(face*vec2(3.,33.));
            color=mix(vec3(.43,.27,.15),vec3(.77,.57,.34),grain)*mix(.60,1.,seam);
        }
        if(material==9) color=vec3(.75,.63,.40)*variation;
        if(material==14) color=mix(vec3(.62,.48,.33),vec3(.95,.88,.71),variation);
        if(material==15) color=vec3(.23,.18,.16)*variation;
        if(material==16) color=vec3(.52,.46,.36)*variation;
        if(material==17) {
            float fur=noise2(face*vec2(23.,5.));
            color=mix(vec3(.20,.13,.105),vec3(.48,.33,.23),fur*.65+chips*.35);
        }
        if(material==18) color=vec3(.57,.33,.27)*variation;
        if(material==19) color=vec3(.94,.88,.73)*variation;
        if(material==20) color=vec3(.045,.037,.027);
        if(material==25) color=vec3(.26,.55,.49)*variation;
        if(material==26) color=vec3(.22,.31,.38)*variation;
        if(material==27) color=vec3(.36,.23,.15)*variation;
        if(material==28) color=vec3(.81,.57,.39)*variation;
        if(material==29) color=vec3(.16,.10,.08)*variation;
        if(material==30) color=vec3(.79,.40,.19)*variation;
        if(material==31) color=vec3(.79,.63,.36)*variation;
        if(material==32) {
            vec2 mark=fract(face)-.5;
            float seal=1.-smoothstep(.032,.067,abs(length(mark)-.27));
            seal=max(seal,1.-smoothstep(.027,.047,abs(mark.x)+max(abs(mark.y)-.23,0.)));
            color=mix(vec3(.30,.34,.33)*variation,vec3(.88,.68,.36),seal);
        }
        if(material==33) color=vec3(.52,.46,.32)*variation;
        if(material==34) color=vec3(.25,.36,.33)*variation;
        if(material==8) {
            float wave=.55+.23*sin(q.x*4.+q.z*3.+param[0].w*1.6)+.20*sin(q.z*11.-q.x*3.-param[0].w*2.);
            float streak=smoothstep(.74,.97,wave);
            color=mix(vec3(.12,.37,.44),vec3(.42,.68,.65),wave*.55+streak*.32);
        } else {
            vec3 sun=normalize(vec3(-.44,.63,.49));
            float diffuse=max(dot(n,sun),0.);
            color*=vec3(.69,.75,.80)+diffuse*vec3(.45,.37,.25);
        }
        vec3 cell=floor(q-n*.012);
        if(material<14 && mod(param[3].w,2.)>.5 && all(equal(cell,floor(param[3].xyz)))) {
            vec2 e=min(fract(face),1.-fract(face));
            color=mix(color,vec3(.99,.88,.49),.12+.60*(1.-smoothstep(.023,.055,min(e.x,e.y))));
        }
        float fog=1.-exp(-pow(max(clip.w/1.25-4.,0.)*.02375,1.35));
        color=mix(color,vec3(.65,.73,.68),fog*.76);
        // fades into the sky before the last chunk shown
        color=mix(color,skyColor(farRay),smoothstep(27.,35.,length(w.xz-eye.xz)));
        if(material==34 && beacon) color=vec3(1.,.79,.31)*(.86+.14*chips);
    }
    vec2 screen=clip.xy/clip.w;
    if(beacon) {
        vec4 lamp=vp*vec4(vec3(18.5,20.5,31.5)*1.25,1.);
        if(lamp.w>.3 && clip.w>lamp.w-.6) {
            vec2 delta=(screen-lamp.xy/lamp.w)*vec2(2.1,1.);
            float r=length(delta);
            float flare=exp(-19.*r)*.38+exp(-62.*r)*.58;
            color+=vec3(1.,.60,.19)*flare*(.94+.06*sin(param[0].w*3.));
        }
    }
    vec2 px=abs(screen)/max(fwidth(screen),vec2(.0001));
    float crossMark=min(max(px.x*.13,px.y*.85),max(px.x*.85,px.y*.13));
    if(param[3].w<4.) {
        color=mix(color,vec3(.06,.13,.12),.76*(1.-smoothstep(.91,1.25,crossMark)));
        color=mix(color,vec3(.99,.94,.76),1.-smoothstep(.52,.81,crossMark));
    }
    color*=1.-.15*dot(screen*vec2(.71,.55),screen*vec2(.71,.55));
    return vec4(clamp(color,0.,1.),1.);
}
"""
