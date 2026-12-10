#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <charconv>
#include <cstdint>

namespace trip {
constexpr int scenes = 9, new_worlds = 4, total_scenes = scenes + new_worlds;
constexpr int classic_auto = -1, worlds_auto = -2;
constexpr bool worlds_bank(int selected){return selected == worlds_auto || selected >= scenes;}
constexpr int bank_start(int selected){return worlds_bank(selected) ? scenes : 0;}
constexpr int bank_count(int selected){return worlds_bank(selected) ? new_worlds : scenes;}
constexpr int bank_auto(int selected){return worlds_bank(selected) ? worlds_auto : classic_auto;}
constexpr int toggle_bank(int selected){return worlds_bank(selected) ? classic_auto : worlds_auto;}
constexpr int bank_pick(int selected,int slot){return slot>=0 && slot<bank_count(selected) ? bank_start(selected)+slot : selected;}
constexpr int next_in_bank(int selected){return bank_start(selected)+(selected-bank_start(selected)+1)%bank_count(selected);}
constexpr double dwell = 36.0, transition = 6.0;
struct Scene { int a, b; float blend; };
inline Scene timeline(double seconds, int selected = -1) {
    if (selected >= 0) { int i = selected % total_scenes; return {i,i,0}; }
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    const int first=bank_start(selected), count=bank_count(selected);
    double cycle = std::fmod(seconds, dwell * count);
    int a = static_cast<int>(cycle / dwell);
    double x = std::clamp((std::fmod(cycle,dwell)-(dwell-transition))/transition,0.0,1.0);
    return {first+a,first+(a+1)%count,static_cast<float>(x*x*(3-2*x))};
}
struct alignas(16) Uniforms {
    float resolution[2], time, speed;
    float scene_a, scene_b, blend, quality;
    float hue, motion, symmetry, padding;
    float audio_bass=0, audio_mid=0, audio_high=0, audio_pulse=0;
    float zoom=1, angle=0, depth=0, dimension_pad=0;
    float palette_style=0, mix_scene=-1, mix_amount=0, audio_warp=0;
    std::array<std::array<float,4>,4> touches{};
    std::array<float,4> holo_camera{.57f,.31f,3.65f,0.f};
};
static_assert(sizeof(Uniforms)==176);
inline bool number(std::string_view s, int& n) {
    auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
    return ec==std::errc{} && end==s.data()+s.size();
}
constexpr int speed_min=1, speed_max=40, speed_default=8;
inline constexpr int step_speed(int current,int direction) {return std::clamp(current+direction,speed_min,speed_max);}
inline constexpr float animation_speed(int step){return float(step)/10.f;}
inline constexpr std::array<float,6> trail_halves{.1f,.2f,.4f,.8f,1.6f,3.2f};
constexpr int default_trail_length=2;
inline constexpr int step_trail(int current,int direction) {return std::clamp(current+direction,0,int(trail_halves.size())-1);}
enum class Symmetry{off,double_mirror,quad,spiral,hex};
inline constexpr std::array<const char*,5> symmetry_names{"Off","Double","Quad","Spiral","Hex"};
inline constexpr Symmetry next_symmetry(Symmetry s){return Symmetry((int(s)+1)%int(symmetry_names.size()));}
inline constexpr std::array<const char*,10> feedback_names{
    "Liquid","Inward","Outward","Vortex","Melt","Echo","Prism","Reverse","Diffuse","Recursive"};
inline constexpr std::array<float,4> glow_steps{0,.28f,.52f,.78f};
inline constexpr std::array<float,4> zoom_steps{1.f,1.3f,1.65f,.82f};
inline constexpr std::array<float,3> depth_steps{0,.5f,1.f};
constexpr int cycle(int current,int count,int direction=1){
    return (current+count+direction)%count;
}
struct TrailExtent{uint32_t w,h;};
inline TrailExtent trail_extent(uint32_t w,uint32_t h){
    if(!w||!h)return {};
    const double f=std::min({1.,1280./w,720./h});
    return {std::max(1u,uint32_t(w*f)),std::max(1u,uint32_t(h*f))};
}
struct TrailHistory{
    unsigned index=0;bool valid=false;
    unsigned next() const{return index^1u;}
    void submitted(){index=next();valid=true;}
    void reset(){index=0;valid=false;}
};
enum class Mode { live, saver, config, preview, test, help };
struct Options { Mode mode=Mode::live; int fps=60, scene=-1, frames=0; bool fullscreen=false, trails=false; };
inline bool parse(int argc, char** argv, Options& o) {
    bool system_mode=false;
    for(int i=1;i<argc;i++){
        std::string_view a=argv[i];
        if(a=="/s"||a=="/S"||a=="--saver"){system_mode=true;o.mode=Mode::saver;o.fullscreen=true;o.fps=30;}
        else if(a=="/c"||a=="/C"||a.starts_with("/c:")||a.starts_with("/C:")) {system_mode=true;o.mode=Mode::config;}
        else if(a=="/p"||a=="/P"||a.starts_with("/p:")||a.starts_with("/P:")) {system_mode=true;o.mode=Mode::preview; if(a.size()==2&&i+1<argc)i++;}
        else if(a=="--fullscreen")o.fullscreen=true;
        else if(a=="--trails")o.trails=true;
        else if(a=="--help"||a=="-h")o.mode=Mode::help;
        else if(a=="--fps"||a=="--scene"||a=="--frames"){
            int n=0; if(++i>=argc||!number(argv[i],n))return false;
            if(a=="--fps"){if(n<15||n>240)return false;o.fps=n;}
            else if(a=="--scene"){if(n<1||n>total_scenes)return false;o.scene=n-1;}
            else {if(n<1||n>100000)return false;o.frames=n;o.mode=Mode::test;}
        } else return false;
    }
    if(o.trails&&system_mode)return false;
    return true;
}
}
