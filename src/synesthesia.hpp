#pragma once
#include "core.hpp"
#include "audio_dsp.hpp"
#include <array>
#include <string>

namespace trip::syn {
inline constexpr std::array sources{"Bass","Mids","Treble","Beat","Energy"};
inline constexpr std::array targets{"Zoom","Rotate","Glow","Warp","Trail","Hue"};
inline constexpr int rows=int(sources.size()), cols=int(targets.size());
inline constexpr float cellX=72, cellY=115, cellW=48, cellH=38;
inline constexpr std::array strengths{"OFF","LOW","MED","HIGH"};

struct Matrix {
    bool custom=false;
    std::array<std::array<unsigned,cols>,rows> cells{{
        {{2,0,0,0,0,0}}, {{0,1,0,0,0,0}}, {{0,0,0,0,0,2}},
        {{0,0,0,2,0,0}}, {{0,0,2,0,1,0}}
    }};
    void cycle_cell(int row,int col,int direction=1){
        if(row>=0&&row<rows&&col>=0&&col<cols)
            cells[row][col]=unsigned(trip::cycle(int(cells[row][col]),4,direction<0?-1:1));
    }
    std::string signature(int row,int col) const {
        std::string s=custom?"custom":"classic";
        s+=char('0'+row);s+=char('0'+col);
        for(const auto& r:cells)for(auto v:r)s+=char('0'+v);
        return s;
    }
};
struct Cursor {int row=-1,col=-1;};
inline Cursor hit(float x,float y){
    if(!std::isfinite(x)||!std::isfinite(y)||x<cellX||x>=cellX+cellW*cols||
       y<cellY||y>=cellY+cellH*rows)return {};
    return {int((y-cellY)/cellH),int((x-cellX)/cellW)};
}
inline float unit(float v){return std::isfinite(v)?std::clamp(v,0.f,1.f):0.f;}
using Inputs=std::array<float,rows>;
inline Inputs read(const audio::Reading& r,unsigned sensitivity,bool beat){
    float b=audio::boost(unit(r.bands.bass),sensitivity),
          m=audio::boost(unit(r.bands.mid),sensitivity),
          t=audio::boost(unit(r.bands.high),sensitivity);
    // Energy is a conservative blend of the existing bands, not a separate loudness meter.
    return {b,m,t,beat?audio::boost(unit(r.rhythm.pulse),sensitivity):0.f,.48f*b+.34f*m+.18f*t};
}
struct Envelope {
    Inputs value{};
    void tick(const Inputs& x,float dt,bool active,bool paused){
        if(!active){value={};return;}
        if(paused||!std::isfinite(dt)||dt<=0)return;
        dt=std::min(dt,.1f);
        for(int r=0;r<rows;r++){
            float t=unit(x[r]), tau=t>value[r]?.050f:.22f;
            value[r]+=(t-value[r])*(-std::expm1(-dt/tau));
        }
    }
};
inline std::array<float,cols> route(const Matrix& m,const Inputs& s){
    std::array<float,cols> out{};
    if(!m.custom)return out;
    for(int c=0;c<cols;c++){
        float sum=0;
        for(int r=0;r<rows;r++)sum+=float(std::min(m.cells[r][c],3u))*(1.f/3.f)*unit(s[r]);
        out[c]=unit(sum);
    }
    return out;
}
inline void apply(const Matrix& m,const Inputs& s,Uniforms& u,float& half,float& glow){
    if(!m.custom)return;
    u.audio_bass=u.audio_mid=u.audio_high=u.audio_pulse=0;
    auto v=route(m,s);
    if(v[0]>0)u.zoom=std::min(2.3f,u.zoom*(1.f+.24f*v[0]));
    u.angle+=.32f*v[1];
    if(v[2]>0)glow=std::min(.9f,glow+.68f*v[2]);
    u.audio_warp=.12f*v[3];
    if(v[4]>0)half=std::min(trail_halves.back(),half*(1.f+2.f*v[4]));
    u.hue+=.32f*v[5];
}
}
