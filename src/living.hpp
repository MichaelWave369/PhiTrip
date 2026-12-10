#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace trip::living {
enum class Style : int { off, coral, veins, maze };
struct Recipe {const char* name;float feed,kill;};
inline constexpr std::array recipes{Recipe{"Off",0,0},Recipe{"Coral",.0545f,.062f},
    Recipe{"Veins",.029f,.057f},Recipe{"Maze",.026f,.051f}};
constexpr Style next(Style m,int direction=1){return Style((int(m)+4+direction)%4);}
inline constexpr unsigned width=256,height=144,max_steps=8;
inline constexpr double cadence=240.;
struct Clock {
    double carry=0;
    unsigned advance(double seconds,bool paused) {
        if(paused||!std::isfinite(seconds)||seconds<=0)return 0;
        // Cap backlog: resuming or recovering a slow frame does not create a catch-up spiral.
        carry+=std::min(seconds,double(max_steps)/cadence)*cadence;
        unsigned steps=std::min(unsigned(carry+1e-9),max_steps);
        carry=std::clamp(carry-steps,0.,.999999999);
        return steps;
    }
};
}
