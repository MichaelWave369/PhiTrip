// Original procedural formations. SDL GPU SPIR-V fragment uniforms: set 3, binding 0.
[[vk::binding(0, 3)]] cbuffer Params {
    float2 resolution; float time; float speed;
    float sceneA; float sceneB; float blend; float quality;
    float hue; float motion; float symmetry; float padding;
    float audioBass; float audioMid; float audioHigh; float onset;
    float zoom; float angle; float layerDepth; float dimensionPad;
    float paletteStyle; float mixScene; float mixAmount; float palettePad;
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
    if(angle!=0.) view=rot(view,angle);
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
