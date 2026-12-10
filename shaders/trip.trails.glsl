#version 450
layout(set=2,binding=0) uniform sampler2D currentFrame;
layout(set=2,binding=1) uniform sampler2D previousFrame;
layout(set=3,binding=0,std140) uniform TrailParams { vec2 size; float dt; float hasHistory; float halfLife; float audioMid; float effect; float bloom; };
layout(location=0) out vec4 result;
void main() {
    if(effect<0.) {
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
