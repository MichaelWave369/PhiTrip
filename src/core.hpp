#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>
#include <charconv>
#include <cstdint>

namespace trip {
constexpr int scenes = 9;
constexpr double dwell = 36.0, transition = 6.0;
struct Scene { int a, b; float blend; };
inline Scene timeline(double seconds, int selected = -1) {
    if (selected >= 0) { int i = selected % scenes; return {i,i,0}; }
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    double cycle = std::fmod(seconds, dwell * scenes);
    int a = static_cast<int>(cycle / dwell);
    double x = std::clamp((std::fmod(cycle,dwell)-(dwell-transition))/transition,0.0,1.0);
    return {a,(a+1)%scenes,static_cast<float>(x*x*(3-2*x))};
}
struct alignas(16) Uniforms {
    float resolution[2], time, speed;
    float scene_a, scene_b, blend, quality;
    float hue, motion, padding[2];
};
static_assert(sizeof(Uniforms)==48);
inline bool number(std::string_view s, int& n) {
    auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
    return ec==std::errc{} && end==s.data()+s.size();
}
enum class Mode { live, saver, config, preview, test, help };
struct Options { Mode mode=Mode::live; int fps=60, scene=-1, frames=0; bool fullscreen=false; };
inline bool parse(int argc, char** argv, Options& o) {
    for(int i=1;i<argc;i++){
        std::string_view a=argv[i];
        if(a=="/s"||a=="/S"||a=="--saver"){o.mode=Mode::saver;o.fullscreen=true;o.fps=30;}
        else if(a=="/c"||a=="/C"||a.starts_with("/c:")||a.starts_with("/C:")) o.mode=Mode::config;
        else if(a=="/p"||a=="/P"||a.starts_with("/p:")||a.starts_with("/P:")) {o.mode=Mode::preview; if(a.size()==2&&i+1<argc)i++;}
        else if(a=="--fullscreen")o.fullscreen=true;
        else if(a=="--help"||a=="-h")o.mode=Mode::help;
        else if(a=="--fps"||a=="--scene"||a=="--frames"){
            int n=0; if(++i>=argc||!number(argv[i],n))return false;
            if(a=="--fps"){if(n<15||n>240)return false;o.fps=n;}
            else if(a=="--scene"){if(n<1||n>scenes)return false;o.scene=n-1;}
            else {if(n<1||n>100000)return false;o.frames=n;o.mode=Mode::test;}
        } else return false;
    }
    return true;
}
}
