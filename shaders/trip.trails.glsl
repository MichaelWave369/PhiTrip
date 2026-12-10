#version 450
layout(set=2,binding=0) uniform sampler2D currentFrame;
layout(set=2,binding=1) uniform sampler2D previousFrame;
layout(set=3,binding=0,std140) uniform TrailParams { vec2 size; float dt; float hasHistory; float halfLife; float audioMid; float effect; float bloom; };
layout(location=0) out vec4 result;
// Two persistent chemical concentrations; ping-pong state is never the visual trail texture.
uint hash32(uint v){
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);
}
float hash01(uint x){return float(hash32(x)&65535u)/65535.;}
vec2 seedCell(ivec2 p,ivec2 extent,uint seed){
    vec2 grid=vec2(p)+.5;
    float mark=0.;
    for(uint i=0u;i<19u;i++){
        uint k=seed*71u+i*1297u;
        vec2 center=(.14+.72*vec2(hash01(k+1u),hash01(k+2u)))*vec2(extent);
        float rad=2.8+4.6*hash01(k+3u);
        mark=max(mark,1.-smoothstep(rad-1.3,rad,length(grid-center)));
    }
    float jitter=.78+.22*hash01(uint(p.x)+uint(extent.x)*uint(p.y)+seed*1171u);
    return mix(vec2(1,0),vec2(.49,.27)*vec2(1,jitter),mark);
}
vec2 cell(ivec2 p,ivec2 n){
    // Positive integer wrapping, including the negative offsets on top/left.
    return texelFetch(previousFrame,(p+n)%n,0).rg;
}
vec2 growCell(ivec2 p,ivec2 n,float feed,float kill){
    vec2 ab=cell(p,n);
    vec2 lap=-ab+.2*(cell(p+ivec2(-1,0),n)+cell(p+ivec2(1,0),n)+
                     cell(p+ivec2(0,-1),n)+cell(p+ivec2(0,1),n))+
                .05*(cell(p+ivec2(-1,-1),n)+cell(p+ivec2(1,-1),n)+
                     cell(p+ivec2(-1,1),n)+cell(p+ivec2(1,1),n));
    float reaction=ab.x*ab.y*ab.y;
    return clamp(ab+vec2(lap.x-reaction+feed*(1.-ab.x),
                     .5*lap.y+reaction-(feed+kill)*ab.y),0.,1.);
}
mat2 turn(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
vec2 foldLiving(vec2 p,int style){
    if(style==1)return vec2(abs(p.x),p.y);
    if(style==2)return abs(p);
    if(style==3)return turn(.9*log(1.+4.*length(p)))*p;
    if(style==4&&dot(p,p)>.000001){
        float wedge=1.04719755;
        float a=mod(atan(p.y,p.x)+6.2831853,wedge);
        a=min(a,wedge-a);return length(p)*vec2(cos(a),sin(a));
    }
    return p;
}
vec4 livingColor(vec2 uv){
    vec2 aspect=vec2(size.x/max(1.,size.y),1.);
    vec2 p=(uv-.5)*aspect*2.;
    p=foldLiving(turn(hasHistory)*p/max(.6,dt),int(bloom));
    vec2 q=fract(p/(2.*aspect)+.5);
    vec2 texel=1./vec2(textureSize(currentFrame,0));
    float v=texture(currentFrame,q).g;
    float edge=length(vec2(texture(currentFrame,fract(q+vec2(texel.x,0))).g-v,
                           texture(currentFrame,fract(q+vec2(0,texel.y))).g-v));
    vec3 low=vec3(.08,.51,.50), high=vec3(.74,1.,.66);
    if(int(halfLife)==1){low=vec3(.02,.25,.57);high=vec3(.27,.98,1.);}
    if(int(halfLife)==2){low=vec3(.48,.07,.04);high=vec3(1.,.82,.28);}
    if(int(halfLife)==3){low=vec3(.28,.05,.60);high=vec3(.95,.52,1.);}
    if(int(halfLife)==4){low=vec3(.07,.44,.19);high=vec3(.82,1.,.24);}
    if(int(halfLife)==5){low=vec3(.43);high=vec3(.98);}
    float ink=smoothstep(.025,.21,v);
    vec3 color=mix(low,high,clamp(1.2*v+6.*edge+.12*audioMid,0.,1.));
    return vec4(color,.88*ink);
}
void main() {
    if(effect==-3.) {
        result=livingColor(gl_FragCoord.xy/size);
        return;
    }
    if(effect==-2.) {
        ivec2 p=ivec2(gl_FragCoord.xy),n=ivec2(size);
        vec2 ab=hasHistory>0.?growCell(p,n,halfLife,audioMid):seedCell(p,n,uint(dt));
        result=vec4(ab,0.,1.);
        return;
    }
    if(effect==-1.) {
        result=texture(currentFrame,(gl_FragCoord.xy-vec2(dt,hasHistory))/size);
        return;
    }
    vec2 uv=gl_FragCoord.xy/size;
    vec3 now=texture(currentFrame,uv).rgb;
    if(bloom>0.) {
        // Bright-neighbor scatter in a separate pass: no bloom is fed back.
        vec2 px=2.5/vec2(textureSize(currentFrame,0));
        const vec2 offsets[8]=vec2[8](vec2(1,0),vec2(-1,0),vec2(0,1),vec2(0,-1),
                                     vec2(.7,.7),vec2(-.7,.7),vec2(.7,-.7),vec2(-.7,-.7));
        vec3 halo=vec3(0.);
        for(int i=0;i<8;i++) halo+=max(texture(currentFrame,uv+px*offsets[i]).rgb-.34,0.);
        result=vec4(min(now+halo*(bloom/8.),1.),1.);
        return;
    }
    vec2 aspect=vec2(size.x/size.y,1.);
    vec2 p=(uv-.5)*aspect;
    float a=dt*(.18+.52*exp(-2.8*dot(p,p))+.48*audioMid);
    float scale=exp2(.23*dt);
    int mode=int(effect);
    if(mode==1) {a*=.30;scale=exp2(.95*dt);}
    if(mode==2) {a*=.35;scale=exp2(-.78*dt);}
    if(mode==3) {a*=3.4;scale=exp2(.4*dt);}
    if(mode==4) {p+=dt*vec2(.18*sin(9.*p.y),-.58-.14*cos(8.*p.x));a*=.3;}
    if(mode==5) {p+=dt*vec2(.65,.19);a=0.;scale=1.;}
    if(mode==6) {a*=.45;scale=exp2(.1*dt);}
    if(mode==7) {a*=-2.5;scale=exp2(.1*dt);}
    if(mode==8) {a*=.2;scale=1.;}
    if(mode==9) {a*=1.8;scale=exp2(-1.2*dt);}
    float c=cos(a),s=sin(a);
    vec2 q=(mat2(c,s,-s,c)*p*scale)/aspect+.5;
    vec2 edge=smoothstep(vec2(0.),vec2(.035),min(q,1.-q));
    vec3 old=texture(previousFrame,q).rgb;
    if(mode==5) old=max(old*.76,texture(previousFrame,q-dt*vec2(.8,.15)).rgb*.8);
    if(mode==6) {
        vec2 shift=vec2(.28*dt,.11*dt);
        old.r=texture(previousFrame,q+shift).r;
        old.b=texture(previousFrame,q-shift).b;
    }
    if(mode==8) {
        vec2 px=max(1.,dt*32.)/vec2(textureSize(previousFrame,0));
        old=.40*old+.15*(texture(previousFrame,q+vec2(px.x,0)).rgb+
            texture(previousFrame,q-vec2(px.x,0)).rgb+texture(previousFrame,q+vec2(0,px.y)).rgb+
            texture(previousFrame,q-vec2(0,px.y)).rgb);
    }
    if(mode==9) old=max(old,texture(previousFrame,.5+(q-.5)*.71).rgb*.84);
    float fade=hasHistory*exp2(-dt/clamp(halfLife,.1,3.2))*edge.x*edge.y;
    result=vec4(max(now,old*fade*vec3(.997,.999,1.)),1.);
}
