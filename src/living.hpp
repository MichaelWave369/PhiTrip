#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace trip::living {
enum class Style : int { off, coral, veins, maze, dye_flow };
struct Recipe {const char* name;float feed,kill;};
inline constexpr std::array recipes{Recipe{"Off",0,0},Recipe{"Coral",.0545f,.062f},
    Recipe{"Veins",.029f,.057f},Recipe{"Maze",.026f,.051f},Recipe{"Dye Flow",0,0}};
constexpr bool valid(int id){return id>=0&&id<int(recipes.size());}
constexpr Style next(Style m,int direction=1){
    return Style((int(m)+int(recipes.size())+(direction<0?-1:1))%int(recipes.size()));
}
inline constexpr unsigned width=256,height=144,max_steps=8;
inline constexpr double cadence=240., flow_cadence=60.;
inline constexpr unsigned flow_period=7200;
struct Clock {
    double carry=0;
    unsigned advance(double seconds,bool paused,double rate=cadence) {
        if(paused||!std::isfinite(seconds)||seconds<=0)return 0;
        // Cap backlog: resuming or recovering a slow frame does not create a catch-up spiral.
        carry+=std::min(seconds,double(max_steps)/rate)*rate;
        unsigned steps=std::min(unsigned(carry+1e-9),max_steps);
        carry=std::clamp(carry-steps,0.,.999999999);
        return steps;
    }
};
}
