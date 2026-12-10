#pragma once
#include "core.hpp"
#include <cstdio>
#include <string>
namespace trip::deck {
struct Look {
    int scene=-1, symmetry=0, trails=0, feedback=0, length=default_trail_length, speed=speed_default;
    int glow=0, zoom=0, rotation=0, depth=0, palette=0, hue=0, mix=-1, mixAmount=1, sensitivity=0, ripples=1;
    bool operator==(const Look&) const = default;
};
struct Field {const char* label; int Look::*key; int low,high;};
inline constexpr std::array fields{
    Field{"Formation",&Look::scene,worlds_auto,total_scenes-1},Field{"Symmetry",&Look::symmetry,0,4},
    Field{"Trails",&Look::trails,0,1},Field{"Feedback",&Look::feedback,0,9},
    Field{"Trail half-life",&Look::length,0,5},Field{"Animation speed",&Look::speed,1,40},
    Field{"Glow",&Look::glow,0,3},Field{"Zoom",&Look::zoom,0,3},
    Field{"Rotation",&Look::rotation,0,2},Field{"Layered depth",&Look::depth,0,2},
    Field{"Palette",&Look::palette,0,5},Field{"Hue offset",&Look::hue,0,9},
    Field{"Mix formation",&Look::mix,-1,total_scenes-1},Field{"Mix amount",&Look::mixAmount,0,2},
    Field{"Audio sensitivity",&Look::sensitivity,0,3},Field{"Beat ripples",&Look::ripples,0,1}
};
inline constexpr std::array<const char*,total_scenes> scenes{"Nested Pockets","Fractal Orbit","Liquid Interference","Orbital Particles",
    "Resonant Geometry","Recursive Kaleidoscope","Spectral Interference","Endless Tunnel","Confluence","Mandelverse","Magnetosphere","Singularity","Prism Observatory"};
inline constexpr std::array<const char*,6> palettes{"Original","Ocean","Ember","Ultraviolet","Bio Glow","Noir"};
inline constexpr std::array<float,3> mixAmounts{.25f,.5f,.75f};
inline constexpr int width=384, height=490,rowY=62,rowH=18,rowCount=int(fields.size())+7;
inline constexpr std::array<const char*,7> actions{"Save favorite (P)","Load favorite (O)","Reset look",
    "Evolution (E)","Evolution pace (J)","Favorite slot (U)","Undo evolution (Y)"};
inline void step(Look& look,int row,int dir){
    if(row<0||row>=int(fields.size()))return;
    const auto f=fields[row];
    int& v=look.*f.key;
    if(row==0){
        int n=bank_count(v), first=bank_start(v), automatic=bank_auto(v);
        int pos=v<0?0:v-first+1;
        int next=cycle(pos,n+1,dir<0?-1:1);
        v=next==0?automatic:first+next-1;
    }
    else if(row==4||row==5)v=std::clamp(v+(dir<0?-1:1),f.low,f.high);
    else v=f.low+cycle(v-f.low,f.high-f.low+1,dir<0?-1:1);
}
inline constexpr std::string_view magic="PHITRIP_LOOK_V1\n";
inline std::string encode(const Look& l){
    std::string s(magic);
    for(const auto& f:fields){s+=std::to_string(l.*f.key);s+='\n';}
    return s;
}
inline bool decode(std::string_view s,Look& out){
    if(s.size()>256||!s.starts_with(magic))return false;
    s.remove_prefix(magic.size());
    Look parsed{};
    for(const auto& f:fields){
        auto end=s.find('\n');int n=0;
        if(end==s.npos||end==0||!number(s.substr(0,end),n)||n<f.low||n>f.high)return false;
        parsed.*f.key=n;s.remove_prefix(end+1);
    }
    if(!s.empty())return false;
    out=parsed;return true;
}
struct Layout {float x,y,w,h;};
inline Layout layout(float w,float h){
    const float scale=std::max(0.f,std::min({1.35f,(w-20)/width,(h-20)/height}));
    return {10,10,width*scale,height*scale};
}
inline int hit(Layout d,float x,float y){
    if(d.w<=0||d.h<=0||x<d.x||x>=d.x+d.w||y<d.y||y>=d.y+d.h)return -1;
    float local=(y-d.y)*height/d.h;
    if(local<rowY||local>=rowY+rowCount*rowH)return -1;
    return int((local-rowY)/rowH);
}
inline std::string value(const Look& l,int row){
    char buf[32]{};
    switch(row){
    case 0:return l.scene==worlds_auto?"New Worlds Auto":l.scene<0?"Classic Auto":scenes[l.scene];
    case 1:return symmetry_names[l.symmetry];
    case 2:return l.trails?"On":"Off";
    case 3:return feedback_names[l.feedback];
    case 4:std::snprintf(buf,sizeof buf,"%.2f s",trail_halves[l.length]);break;
    case 5:std::snprintf(buf,sizeof buf,"%.1fx",animation_speed(l.speed));break;
    case 6:return std::array{"Off","Low","Medium","High"}[l.glow];
    case 7:return std::array{"Normal","Closer","Close-up","Breathing"}[l.zoom];
    case 8:return std::array{"Off","Clockwise","Counterclockwise"}[l.rotation];
    case 9:return std::array{"Off","Medium","High"}[l.depth];
    case 10:return palettes[l.palette];
    case 11:std::snprintf(buf,sizeof buf,"%d%%",l.hue*10);break;
    case 12:return l.mix<0?"Off":scenes[l.mix];
    case 13:std::snprintf(buf,sizeof buf,"%d%%",25*(1+l.mixAmount));break;
    case 14:return std::array{"1.0x","1.5x","2.0x","0.5x"}[l.sensitivity];
    case 15:return l.ripples?"On":"Off";
    default:return {};
    }
    return buf;
}
}
