#pragma once
#include "core.hpp"
#include <optional>
namespace trip::touch {
struct Point {float x=0,y=0;};
inline std::optional<Point> normalize(float x,float y,float width,float height){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height)
        ||width<=0||height<=0||x<0||y<0||x>=width||y>=height)return {};
    return Point{x/width,y/height};
}
inline Point rotate(Point p,float angle){
    float c=std::cos(angle),s=std::sin(angle);
    return {c*p.x-s*p.y,s*p.x+c*p.y};
}
inline Point dye_uv(Point screen,const Uniforms& u){
    const float aspect=u.resolution[0]/std::max(1.f,u.resolution[1]);
    if(!std::isfinite(aspect)||aspect<=0)return {};
    Point p=rotate({(2*screen.x-1)*aspect,2*screen.y-1},u.angle);
    p.x/=std::max(.6f,u.zoom);p.y/=std::max(.6f,u.zoom);
    const int sym=int(u.symmetry);
    const float radius=std::hypot(p.x,p.y);
    if(sym==1||sym==2)p.x=std::abs(p.x);
    if(sym==2)p.y=std::abs(p.y);
    if(sym==3)p=rotate(p,.9f*std::log(1+4*radius));
    if(sym==4&&radius>.001f){
        constexpr float pi=3.14159265f,wedge=pi/3;
        float a=std::fmod(std::atan2(p.y,p.x)+2*pi,wedge);
        a=std::min(a,wedge-a);p={radius*std::cos(a),radius*std::sin(a)};
    }
    const float x=p.x/(2*aspect)+.5f,y=p.y*.5f+.5f;
    return {x-std::floor(x),y-std::floor(y)};
}
inline float pack(Point p){
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.y<0||p.x>1||p.y>1)return 0;
    const auto x=unsigned(std::lround(p.x*1023)),y=unsigned(std::lround(p.y*1023));
    return float(1+x+1024*y);
}
inline constexpr float lifetime=1.20f;
struct Pulse {Point center{};float age=lifetime;};
struct Input {
    bool enabled=false,held=false;
    unsigned next=0;
    std::array<Pulse,4> pulses{};
    std::optional<Point> brush;
    float brushTime=0;
    void cancel_drag(){held=false;brush.reset();brushTime=0;}
    void toggle(){bool on=!enabled;*this={};enabled=on;}
    void click(Point p,bool accepted){
        if(!enabled||!accepted)return;
        held=true;pulses[next]={p,0};next=(next+1)%unsigned(pulses.size());
    }
    void motion(Point p,bool accepted){
        if(!enabled||!held||!accepted){cancel_drag();return;}
        brush=p;brushTime=.115f;
    }
    void tick(float dt,bool paused){
        if(paused||!std::isfinite(dt)||dt<0)return;
        dt=std::min(dt,.1f);
        for(auto& p:pulses)p.age=std::min(lifetime,p.age+dt);
        brushTime=std::max(0.f,brushTime-dt);
        if(brushTime==0)brush.reset();
    }
    void uniforms(Uniforms& u)const{
        if(!enabled)return;
        for(unsigned i=0;i<pulses.size();i++){
            const auto& p=pulses[i];
            if(p.age<lifetime)u.touches[i]={p.center.x,p.center.y,p.age,1.f-p.age/lifetime};
        }
    }
    float brush_uniform(const Uniforms& u)const{
        return enabled&&held&&brush?pack(dye_uv(*brush,u)):0.f;
    }
};
}
