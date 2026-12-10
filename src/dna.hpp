#pragma once
#include "canvas.hpp"
#include <optional>

namespace trip::dna {
inline constexpr unsigned children=9;
inline constexpr std::string_view magic="PHITRIP_DNA_V1\n";
inline constexpr std::array labels{"Parent A","Parent B","Breed / reroll","Offspring","Preview / restore","Save to free slot"};
struct Family {
    canvas::Favorite a,b;
    unsigned slotA=0,slotB=1;
    uint32_t seed=0;
    bool operator==(const Family&) const=default;
};
struct Record {
    Family family;
    unsigned index=0;
    bool operator==(const Record&) const=default;
};
inline uint32_t spread(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
inline canvas::Favorite child(const Record& r){
    const auto& f=r.family;
    const unsigned i=r.index%children;
    uint32_t bits=spread(f.seed+0x9e3779b9u*(i+1));
    const auto& geometry=i%2?f.b:f.a;
    const auto& style=i%2?f.a:f.b;
    canvas::Favorite out=geometry;
    out.look.palette=style.look.palette;
    out.look.feedback=style.look.feedback;
    out.look.trails=style.look.trails;
    out.look.glow=style.look.glow;
    out.look.zoom=style.look.zoom;
    out.look.depth=style.look.depth;
    out.look.rotation=style.look.rotation;
    const int a=8-int(i),b=int(i);
    out.look.speed=(f.a.look.speed*a+f.b.look.speed*b+4)/8;
    out.look.length=(f.a.look.length*a+f.b.look.length*b+4)/8;
    if(bits&1)deck::step(out.look,6,(bits&2)?1:-1);
    if(bits&4)deck::step(out.look,7,(bits&8)?1:-1);
    out.look.hue=(f.a.look.hue+f.b.look.hue+int(spread(f.seed)%10)+int(i)+1)%10;
    out.seed=(geometry.seed^unsigned(bits&0xffffu))&0xffffu;
    return out;
}
inline std::string encode(const Record& r){
    const auto a=canvas::encode(r.family.a),b=canvas::encode(r.family.b);
    return std::string(magic)+std::to_string(r.family.slotA)+"\n"+std::to_string(r.family.slotB)+"\n"+
           std::to_string(r.family.seed)+"\n"+std::to_string(r.index)+"\n"+std::to_string(a.size())+"\n"+a+b;
}
inline bool decode(std::string_view s,Record& result){
    if(s.size()>640||!s.starts_with(magic))return false;
    s.remove_prefix(magic.size());
    auto take=[&](unsigned& n){
        auto end=s.find('\n');
        if(end==s.npos||end==0)return false;
        auto v=std::from_chars(s.data(),s.data()+end,n);
        if(v.ec!=std::errc{}||v.ptr!=s.data()+end)return false;
        s.remove_prefix(end+1);return true;
    };
    Record r;unsigned seed=0,length=0;
    if(!take(r.family.slotA)||!take(r.family.slotB)||!take(seed)||!take(r.index)||!take(length)||
       r.family.slotA>=canvas::slots||r.family.slotB>=canvas::slots||r.family.slotA==r.family.slotB||
       r.index>=children||length>s.size()||!canvas::decode(s.substr(0,length),r.family.a)||
       !canvas::decode(s.substr(length),r.family.b))return false;
    r.family.seed=uint32_t(seed);result=r;return true;
}
inline bool decode_favorite(std::string_view s,canvas::Favorite& f){
    if(!s.starts_with(magic))return canvas::decode(s,f);
    Record r;
    if(!decode(s,r))return false;
    f=child(r);return true;
}
}
