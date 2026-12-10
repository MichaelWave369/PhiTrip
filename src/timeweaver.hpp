#pragma once
#include "core.hpp"

namespace trip::weaver {
struct Mode {const char* label;double rate;};
inline constexpr std::array sceneModes{Mode{"Forward",1.},Mode{"Reverse",-1.},Mode{"Hold",0.},Mode{"Half",.5}};
inline constexpr std::array lifeModes{Mode{"Forward",1.},Mode{"Hold",0.},Mode{"Half",.5},Mode{"Double",2.}};
struct Slices {
    double schedule=0, scene=0, living=0;
};
struct Clocks {
    int scene=0,living=0;
    void step_scene(int dir){scene=trip::cycle(scene,int(sceneModes.size()),dir<0?-1:1);}
    void step_living(int dir){living=trip::cycle(living,int(lifeModes.size()),dir<0?-1:1);}
    Slices slice(double dt,bool paused) const {
        if(paused||!std::isfinite(dt)||dt<=0)return {};
        dt=std::min(dt,.1);
        return {dt,dt*sceneModes[scene].rate,dt*lifeModes[living].rate};
    }
    bool living_held() const {return lifeModes[living].rate==0.;}
};
}
