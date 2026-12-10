// Original procedural formations. SDL GPU SPIR-V fragment uniforms: set 3, binding 0.
[[vk::binding(0, 3)]] cbuffer Params {
    float2 resolution; float time; float speed;
    float sceneA; float sceneB; float blend; float quality;
    float hue; float motion; float symmetry; float padding;
    float audioBass; float audioMid; float audioHigh; float onset;
    float zoom; float angle; float layerDepth; float dimensionPad;
    float paletteStyle; float mixScene; float mixAmount; float audioWarp;
    float4 touches[4];
    float4 holoCamera;
};
static const float PI = 3.14159265359;
float2 rot(float2 p, float a) { float s=sin(a), c=cos(a); return float2(c*p.x-s*p.y,s*p.x+c*p.y); }
float3 palette(float x, float h) {
    float3 original=.52+.48*cos(6.2831853*(x+h+float3(.00,.31,.63)));
    int style=int(paletteStyle);
    if(style==0)return original;
    float wave=.5+.5*cos(6.2831853*(x+h));
    if(style==1)return lerp(float3(.02,.12,.28),float3(.22,.98,.91),wave);
    if(style==2)return lerp(float3(.19,.012,.06),float3(1.,.68,.19),wave);
    if(style==3)return lerp(float3(.10,.04,.31),float3(.97,.29,.97),wave);
    if(style==4)return lerp(float3(.015,.15,.20),float3(.71,.99,.25),wave);
    return (.10+.88*wave).xxx;
}
float glow(float x, float width){return exp(-abs(x)/max(.001,width));}
// Folded box fractal with bounded sphere tracing. The orbit colors the surface.
float2 cathedralField(float3 p,float phase){
    float3 z=p;
    float scale=1., trap=2.;
    [unroll] for(int k=0;k<5;k++){
        z=2.*clamp(z,-1.,1.)-z;
        float ss=1.48/clamp(dot(z,z),.37,1.);
        z=z*ss+p+float3(.18,.11,-.09)*phase;
        scale=scale*ss+1.;
        trap=min(trap,length(z.xy));
    }
    return float2((length(z)-1.11)/scale,trap);
}
float3 mandelverse(float2 p,float t){
    float3 eye=float3(0,0,-3.65), ray=normalize(float3(p,1.48));
    float turn=t*.21, tilt=.25+.19*sin(t*.16);
    eye.xz=rot(eye.xz,turn); ray.xz=rot(ray.xz,turn);
    eye.yz=rot(eye.yz,tilt); ray.yz=rot(ray.yz,tilt);
    float b=dot(eye,ray), d=b*b-dot(eye,eye)+6.76;
    float3 sky=palette(.09+.08*sin(6.*length(p)-t*.24),hue)*.075;
    if(d<=0.)return sky;
    d=sqrt(d);
    float travel=max(0.,-b-d), end=-b+d;
    float mist=0., phase=sin(t*.39);
    int limit=int(20.+18.*saturate(quality));
    [loop] for(int k=0;k<38;k++){
        if(k>=limit||travel>end)break;
        float3 surfacePos=eye+travel*ray;
        float2 field=cathedralField(surfacePos,phase);
        mist+=.013*glow(field.x,.035);
        if(field.x<.0035){
            float diffuse=.30+.56*exp(-.062*float(k))+.13*cos(6.*surfacePos.y);
            float ribs=.72+.28*cos(20.*field.y+3.*surfacePos.z);
            return sky+palette(.16*surfacePos.y+.28*field.y+.06*surfacePos.z,hue)*diffuse*ribs;
        }
        travel+=max(.004,.82*field.x);
    }
    return sky+palette(.68+.12*mist,hue)*min(.48,mist);
}
float boxSdf(float3 p,float3 extent){
    float3 q=abs(p)-extent;
    return length(max(q,0.))+min(max(q.x,max(q.y,q.z)),0.);
}
float2 prismMap(float3 p,float t){
    // World-space signed distance and material ID; object and tracks rotate independently.
    float3 q=p;
    q.xz=rot(q.xz,.33*t);
    q.xy=rot(q.xy,.30+.19*sin(t*.42));
    float shell=max(boxSdf(q,float3(.53,.53,.53))-.11,.335-length(q.yz));
    shell=max(shell,.335-length(q.xz));shell=max(shell,.335-length(q.xy));
    float gem=abs(q.x)+abs(q.y)+abs(q.z)-.43;
    gem*=.57735027;
    float3 ring=p;
    ring.yz=rot(ring.yz,.55+t*.19);
    float orbitA=length(float2(length(ring.xz)-1.035,ring.y))-.040;
    ring.xy=rot(ring.xy,.96);
    float orbitB=length(float2(length(ring.xy)-1.125,ring.z))-.034;
    float2 hit=float2(shell,1.);
    if(gem<hit.x)hit=float2(gem,2.);
    if(orbitA<hit.x)hit=float2(orbitA,3.);
    if(orbitB<hit.x)hit=float2(orbitB,4.);
    return hit;
}
float3 prismNormal(float3 p,float t){
    const float e=.002;
    const float3 a=float3(1,-1,-1), b=float3(-1,-1,1), c=float3(-1,1,-1), d=float3(1,1,1);
    return normalize(a*prismMap(p+a*e,t).x+b*prismMap(p+b*e,t).x+
                     c*prismMap(p+c*e,t).x+d*prismMap(p+d*e,t).x);
}
float3 observatory(float2 p,float t){
    float sy=sin(holoCamera.x),cy=cos(holoCamera.x),sp=sin(holoCamera.y),cp=cos(holoCamera.y);
    float3 eye=max(holoCamera.z,2.4)*float3(sy*cp,sp,cy*cp);
    float3 forward=normalize(-eye);
    float3 right=normalize(cross(forward,float3(0,1,0)));
    float3 up=cross(right,forward);
    float3 ray=normalize(forward*1.55+right*p.x-up*p.y);
    float ground=ray.y<-.001?(-1.09-eye.y)/ray.y:100.;
    float3 sky=float3(.018,.023,.052)+.058*palette(.59+.2*ray.y,hue);
    float3 pixel=sky;
    if(ground<17.){
        float3 gp=eye+ground*ray;
        float2 f=abs(frac(gp.xz*1.65+.5)-.5);
        float grid=1.-smoothstep(.012,.053,min(f.x,f.y));
        float dist=length(gp.xz);
        float baseGlow=exp(-1.28*dist);
        pixel=lerp(float3(.017,.026,.048)+.10*baseGlow*palette(.72,hue),sky,smoothstep(4.,17.,ground));
        pixel+=palette(.66+.13*dist,hue)*grid*.15*exp(-.19*ground);
    }
    // Skip empty rays and stop before the analytic ground plane, so the floor
    // and the solid objects occlude one another in the same 3D coordinate space.
    float b=dot(eye,ray),disc=b*b-dot(eye,eye)+1.60;
    if(disc<=0.)return pixel;
    float end=min(-b+sqrt(disc),ground);
    float travel=max(0.,-b-sqrt(disc));
    int budget=int(26.+22.*saturate(quality));
    [loop] for(int i=0;i<48;i++){
        if(i>=budget||travel>end)break;
        float3 surfacePos=eye+travel*ray;
        float2 hit=prismMap(surfacePos,t);
        if(hit.x<.0024){
            float3 n=prismNormal(surfacePos,t);
            float3 lamp=normalize(float3(-.65,.88,.55));
            float diffuse=max(0.,dot(n,lamp));
            float rim=pow(1.-saturate(dot(n,-ray)),2.3);
            float spec=pow(max(0.,dot(reflect(-lamp,n),-ray)),24.);
            float3 mat=palette(hit.y*.21+.13*surfacePos.y+.02*t,hue);
            float emit=hit.y>1.5?.30:.055;
            pixel=mat*(.16+.54*diffuse+emit)+rim*.29*mat+spec*.45;
            break;
        }
        travel+=max(.003,.82*hit.x);
    }
    return pixel;
}
float3 formation(float2 p, float t, int mode) {
    float r=length(p), a=atan2(p.y,p.x), v=0, light=0;
    float2 q=p;
    if(mode==0) { // Nested pockets
        float scale=1;
        [loop] for(int i=0;i<7;i++){
            if(i>=int(3+4*quality))break;
            q=abs(rot(q,.31+t*.13))-float2(.38,.27);
            float d=abs(length(q)-.18);
            light+=glow(d,.023)/scale; v+=.15*cos(6*q.x+4*q.y);
            q*=1.65;scale*=1.25;
        }
        v+=.25*r+.05*t;
    } else if(mode==1){ // Fractal orbit
        float2 z=p*1.15, c=float2(.32*cos(t*.17)-.43,.46*sin(t*.13));
        float trap=9, count=0;
        [loop] for(int i=0;i<48;i++){
            if(i>=int(16+32*quality))break;
            z=float2(z.x*z.x-z.y*z.y,2*z.x*z.y)+c;
            trap=min(trap,abs(length(z)-.65)); count++;
            if(dot(z,z)>16)break;
        }
        light=.25+ .9*glow(trap,.08);v=count*.037+trap*.19;
    } else if(mode==2){ // Liquid interference
        [unroll] for(int i=0;i<4;i++){
            q+=.23*sin(q.yx*3.0+float2(t*.41,-t*.32)+float(i)*1.9);
            q=rot(q,.49);
        }
        v=.21*q.x+.17*q.y+.05*t;light=.4+.6*pow(.5+.5*sin(10*q.x+5*q.y),2);
    } else if(mode==3){ // Orbital particles (analytic, not simulation)
        [loop] for(int i=0;i<36;i++){
            if(i>=int(12+24*quality))break;
            float f=float(i);float phase=f*2.399963+t*(.22+.009*f);
            float2 center=(.12+.024*f)*float2(cos(phase),sin(phase));
            float d=length(p-center);float g=.025/(.025+d*d*50);
            light+=g;v+=g*f*.03;
        }
        light=saturate(light*.8);v+=.1*t;
    } else if(mode==4){ // Resonant geometry (autonomous)
        float spokes=cos(a*9+t*.3), wave=sin(r*16-t*1.2+spokes*2);
        light=.2+.75*glow(wave,.18);v=r*.47+spokes*.12+t*.03;
    } else if(mode==5){ // Recursive kaleidoscope
        float wedge=PI/6;
        a=abs(fmod(a+PI+wedge*.5,wedge)-wedge*.5);
        q=r*float2(cos(a),sin(a));
        [unroll] for(int i=0;i<5;i++)q=abs(rot(q,t*.11+.6))*.97-.21;
        float d=abs(sin(q.x*17)+cos(q.y*16));light=.2+.8*glow(d,.18);v=length(q)*.8+r*.15+t*.03;
    } else if(mode==6){ // Spectral interference
        float k=sin(8*q.x+t*.5)+sin(8*q.y-t*.31)+sin(12*r-t*.7);
        v=k*.18+t*.035;light=.25+.75*glow(sin(k*3),.35);
    } else if(mode==7){ // Endless tunnel
        float depth=1/(.24+r), stripes=sin(depth*7-t*1.8+3*a);
        float ribs=cos(a*12+depth+t*.3);light=.22+.78*glow(stripes,.25)*(.55+.45*ribs);
        v=depth*.17+a/6.2831853+t*.032;light*=smoothstep(.0,.09,r);
    } else if(mode==9){
        return mandelverse(p,t);
    } else if(mode==10){ // Magnetic ribbons: procedural field lines
        q=rot(p,.28*sin(t*.18));
        float2 core=float2(q.x,q.y*.83);
        float radius=max(length(core),.017);
        float azimuth=atan2(core.y,core.x);
        float dipole=core.x*core.x/(radius*radius*radius);
        float phase=dipole*7.8+.5*sin(t*.45);
        float ribbons=pow(.5+.5*cos(phase),12.);
        float flow=.57+.43*cos(azimuth*3.1-t*1.7+phase*.5);
        float aurora=glow(sin(4.8*radius-3.2*cos(azimuth*2.)-t*.55),.14);
        light=.07+.88*ribbons*flow*smoothstep(.065,.22,radius)+.26*aurora;
        v=.48+.16*radius+.17*sin(phase*.36)+.055*t;
    } else if(mode==11){ // Abstract lensing and a tilted accretion disk
        q=rot(p,.24+.13*sin(t*.23));
        float d=max(.014,length(q));
        float shade=smoothstep(.265,.325,d);
        float2 bent=q*(1.+.23/(dot(q,q)+.08));
        float ringRadius=length(float2(q.x,q.y*3.));
        float arc=atan2(q.y*3.,q.x);
        float disk=glow(ringRadius-(.55+.08*sin(arc*2.)),.105)*
            (.44+.56*pow(.5+.5*cos(arc*4.-t*2.5+ringRadius*15.),3.));
        float rim=glow(d-.327,.019);
        float halo=glow(d-.38,.19);
        float2 cell=bent*44.;
        float2 g=frac(cell)-.5;
        float stars=step(.954,frac(sin(dot(floor(cell),float2(127.1,311.7)))*43758.5))*
            exp(-84.*dot(g,g));
        float3 plume=palette(.08+arc*.10+ringRadius*.14+t*.03,hue);
        return shade*(plume*(disk*.86+halo*.12)+(.65*stars).xxx)+palette(.24+arc*.07,hue)*rim*.61;
    } else if(mode==12){ // Prism Observatory: perspective rays through world-space geometry.
        return observatory(p,t);
    } else { // Confluence
        q=rot(p,t*.1); float field=sin(q.x*10+sin(q.y*7+t*.4))+cos(q.y*10-sin(q.x*7-t*.4));
        float rings=sin(r*23-2*cos(a*6)-t);
        light=.25+.75*max(glow(field,.18),glow(rings,.2)*.7);v=field*.15+r*.4+t*.04;
    }
    return palette(v,hue)*saturate(light)*(.72+.28*cos(min(r,2)*.65));
}
float2 symmetry_map(float2 p,int style) {
    if(style==1) return float2(abs(p.x),p.y);
    if(style==2) return abs(p);
    if(style==3) return rot(p,.9*log(1.+4.*length(p)));
    if(style==4) {
        float r=length(p);
        if(r<.00001) return p;
        float wedge=PI/3.;
        float a=fmod(atan2(p.y,p.x)+2.*PI,wedge);
        a=min(a,wedge-a);
        return r*float2(cos(a),sin(a));
    }
    return p;
}
float4 main(float4 pos : SV_Position) : SV_Target0 {
    float2 p=(pos.xy*2-resolution)/max(resolution.y,1.0);
    float t=time*speed*motion;
    float2 view=p;
    [unroll] for(int i=0;i<4;i++){
        float4 hit=touches[i];
        [branch] if(hit.w>0.){
            float2 from=p-(hit.xy*2.-1.)*resolution/max(resolution.y,1.);
            float r=length(from), front=1.42*hit.z;
            float band=exp(-17.*abs(r-front));
            view+=from/max(r,.002)*(.071*hit.w*hit.w)*band*sin(27.*(r-front));
        }
    }
    if(angle!=0.) view=rot(view,angle);
    if(audioWarp>0.){
        float r=length(view);
        view=rot(view, audioWarp*(sin(13.*r-t*1.8)+.3*cos(6.*r)));
    }
    if(zoom!=1.) view/=max(zoom,.6);
    float2 q=symmetry_map(view,int(symmetry));
    // Audio modifies the scene, not the presentation clock or autoplay schedule.
    if(audioBass>0. || audioMid>0.)
        q=rot(q*(1.-.18*audioBass),.14*audioMid);
    // Motion only: avoid full-frame beat flashes.
    [branch] if(onset>0.) {
        float ring=sin(10.*length(q)-(1.-onset)*5.);
        q=rot(q*(1.-.045*onset+.036*onset*ring),.025*onset);
    }
    float3 c=formation(q,t,int(sceneA));
    if(blend>0.0001) c=lerp(c,formation(q,t,int(sceneB)),blend);
    [branch] if(mixAmount>0.) c=lerp(c,formation(q,t,int(mixScene)),mixAmount);
    // Offset and scale a second plane. This is parallax, not stereoscopy.
    [branch] if(layerDepth>0.) {
        float2 drift=.12*layerDepth*float2(sin(t*.42),cos(t*.33));
        float2 back=symmetry_map(view*(1.+.26*layerDepth)+drift,int(symmetry));
        if(audioBass>0. || audioMid>0.)
            back=rot(back*(1.-.18*audioBass),.14*audioMid);
        float3 farColor=formation(back,t-.7*layerDepth,int(sceneA));
        if(blend>0.0001) farColor=lerp(farColor,formation(back,t-.7*layerDepth,int(sceneB)),blend);
        [branch] if(mixAmount>0.) farColor=lerp(farColor,formation(back,t-.7*layerDepth,int(mixScene)),mixAmount);
        c=lerp(c,max(c*.82,farColor*.71),.65*layerDepth);
    }
    // Restrained brightness, smooth continuous motion, no deliberate full-screen flashes.
    c*=.82*(1-smoothstep(.2,1.8,length(p)))+.13;
    c=lerp(c,c.gbr,.18*audioHigh)*(1.+.10*audioHigh);
    return float4(saturate(c),1);
}
