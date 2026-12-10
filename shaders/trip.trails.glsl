#version 450
layout(set=2,binding=0) uniform sampler2D currentFrame;
layout(set=2,binding=1) uniform sampler2D previousFrame;
layout(set=3,binding=0,std140) uniform TrailParams { vec2 size; float dt; float hasHistory; float halfLife; float audioMid; };
layout(location=0) out vec4 result;
void main() {
    vec2 uv=gl_FragCoord.xy/size;
    vec3 now=texture(currentFrame,uv).rgb;
    vec2 aspect=vec2(size.x/size.y,1.);
    vec2 p=(uv-.5)*aspect;
    float a=dt*(.18+.52*exp(-2.8*dot(p,p))+.48*audioMid);
    float c=cos(a),s=sin(a);
    vec2 q=(mat2(c,s,-s,c)*p*exp2(.23*dt))/aspect+.5;
    vec2 edge=smoothstep(vec2(0.),vec2(.035),min(q,1.-q));
    vec3 old=texture(previousFrame,q).rgb;
    float fade=hasHistory*exp2(-dt/clamp(halfLife,.1,3.2))*edge.x*edge.y;
    result=vec4(max(now,old*fade*vec3(.997,.999,1.)),1.);
}
