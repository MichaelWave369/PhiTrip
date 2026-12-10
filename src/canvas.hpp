#pragma once
#include "deck.hpp"
#include "living.hpp"

namespace trip::canvas {
inline constexpr unsigned slots=9, historySize=8;
inline constexpr std::array<double,3> periods{12.,7.,3.5};
inline constexpr std::array<const char*,3> paces{"Slow","Flow","Wild"};
inline constexpr double glideSeconds=1.35;
struct Favorite {
    deck::Look look{};
    living::Style layer=living::Style::off;
    unsigned seed=369;
    bool operator==(const Favorite&) const = default;
};
inline constexpr std::string_view magic="PHITRIP_CANVAS_V1\n";
inline std::string encode(const Favorite& f){
    return std::string(magic)+std::to_string(int(f.layer))+"\n"+
        std::to_string(f.seed)+"\n"+deck::encode(f.look);
}
inline bool decode(std::string_view s,Favorite& f){
    if(s.size()>256||!s.starts_with(magic))return false;
    s.remove_prefix(magic.size());
    auto next=[&](int& n){
        auto e=s.find('\n');if(e==s.npos||e==0||!number(s.substr(0,e),n))return false;
        s.remove_prefix(e+1);return true;
    };
    Favorite candidate;int layer=0,seed=0;
    if(!next(layer)||!living::valid(layer)||!next(seed)||seed<0||seed>65535||
       !deck::decode(s,candidate.look))return false;
    candidate.layer=living::Style(layer);candidate.seed=unsigned(seed);f=candidate;return true;
}
inline std::string slot_name(unsigned slot){
    if(slot>=slots)return {};
    return "canvas-look-"+std::to_string(slot+1)+".phitrip";
}
struct Visual {float hue,zoom,glow,depth,speed,half,mix;};
inline Visual visual(const deck::Look& l,double time){
    return {float(l.hue)*.1f,
        zoom_steps[l.zoom]+(l.zoom==3?.16f*float(std::sin(.8*time)):0.f),
        glow_steps[l.glow],depth_steps[l.depth],animation_speed(l.speed),
        trail_halves[l.length],l.mix<0?0.f:deck::mixAmounts[l.mixAmount]};
}
struct Evolution {
    bool active=false;
    uint32_t rng=369;
    unsigned pace=1,next=0,saved=0,changes=0;
    double wait=0,age=glideSeconds;
    deck::Look source{},target{};
    std::array<deck::Look,historySize> history{};
    bool morphing=false;
    void forget_glide(){age=glideSeconds;morphing=false;}
    void start(uint32_t seed,unsigned p){
        rng=seed?seed:369;set_pace(p);active=true;forget_glide();
    }
    void stop(){active=false;}
    void set_pace(unsigned p){pace=p%paces.size();wait=0;}
    uint32_t roll(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
    bool rewind(deck::Look& look){
        stop();forget_glide();
        if(!saved)return false;
        next=(next+historySize-1)%historySize;look=history[next];--saved;return true;
    }
    void apply(const deck::Look& before,deck::Look& after){
        // Only continuous visual channels. Never change audio capture, UI or file state.
        constexpr std::array<int,7> rows{4,5,6,7,9,11,13};
        unsigned n=before.mix<0?6:7;
        unsigned row=rows[(roll()>>8)%n];
        int dir=roll()&1?1:-1;
        after=before;deck::step(after,row,dir);
        if(after==before)deck::step(after,row,-dir);
    }
    bool tick(double dt,bool paused,deck::Look& look){
        if(paused||!std::isfinite(dt)||dt<=0)return false;
        if(morphing&&look!=target)forget_glide(); // Manual edit takes precedence.
        age=std::min(glideSeconds,age+dt);
        if(age>=glideSeconds)morphing=false;
        if(!active)return false;
        wait+=std::min(dt,.25); // never replay a backlog after a stall
        if(wait+1e-9<periods[pace])return false;
        wait=0;
        history[next]=look;next=(next+1)%historySize;saved=std::min(saved+1,historySize);
        source=look;apply(source,look);target=look;age=0;morphing=true;++changes;
        return true;
    }
    Visual appearance(const deck::Look& l,double time)const{
        auto b=visual(l,time);
        if(!morphing||l!=target)return b;
        auto a=visual(source,time);
        float t=float(age/glideSeconds);t=t*t*(3-2*t);
        float hue=a.hue+std::remainder(b.hue-a.hue,1.f)*t;
        return {hue,std::lerp(a.zoom,b.zoom,t),std::lerp(a.glow,b.glow,t),
            std::lerp(a.depth,b.depth,t),std::lerp(a.speed,b.speed,t),
            std::lerp(a.half,b.half,t),std::lerp(a.mix,b.mix,t)};
    }
};
}
