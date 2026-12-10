#pragma once
#include "core.hpp"
namespace trip::holo {
inline constexpr int observatory=12;
struct Orbit {
    float yaw=.57f,elevation=.31f,distance=3.65f;
    bool dragging=false;
    void move(float dx,float dy){
        if(!dragging||!std::isfinite(dx)||!std::isfinite(dy))return;
        yaw=std::remainder(yaw+std::clamp(dx,-240.f,240.f)*.0065f,6.283185307f);
        elevation=std::clamp(elevation+std::clamp(dy,-240.f,240.f)*.0055f,-.17f,.84f);
    }
    void dolly(float steps){
        if(!std::isfinite(steps))return;
        distance=std::clamp(distance*std::exp(-.12f*std::clamp(steps,-10.f,10.f)),2.50f,5.80f);
    }
    bool available(Scene selected,int mixed,float mixLevel) const {
        return selected.a==observatory||(selected.b==observatory&&selected.blend>0)||
            (mixed==observatory&&mixLevel>0);
    }
    void uniforms(Uniforms& out) const {out.holo_camera={yaw,elevation,distance,0};}
};
}
