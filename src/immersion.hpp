#pragma once
#include "deck.hpp"
#include <atomic>
#include <optional>
#include <limits>
#include <span>

namespace trip::immersion {
struct Cc {unsigned knob,value;};
inline std::optional<Cc> decode(uint32_t packet){
    const auto status=packet&255, cc=(packet>>8)&255, value=(packet>>16)&255;
    if((status&0xf0)!=0xb0||cc<1||cc>8||value>127)return {};
    return Cc{cc-1,value};
}
struct Mailbox{
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::array<std::atomic<unsigned>,8> cells{};
    void ingest(uint32_t p) {
        if(auto m=decode(p))cells[m->knob].store(m->value+1,std::memory_order_relaxed);
    }
    unsigned take(unsigned i){return cells[i].exchange(0,std::memory_order_relaxed);}
    void clear(){for(auto& c:cells)c.store(0,std::memory_order_relaxed);}
};
inline bool apply(deck::Look& look,Cc p){
    constexpr std::array<int,8> rows{11,5,6,7,9,4,13,14};
    if(p.knob>=rows.size()||p.value>127)return false;
    auto f=deck::fields[rows[p.knob]];
    int n=f.low+(int(p.value)*(f.high-f.low)+63)/127;
    int& v=look.*f.key;
    if(v==n)return false;
    v=n;return true;
}
inline uint32_t next_display(std::span<const uint32_t> displays,uint32_t current,int direction){
    if(displays.size()<2)return 0;
    const auto it=std::find(displays.begin(),displays.end(),current);
    if(it==displays.end())return direction<0?displays.back():displays.front();
    auto i=size_t(it-displays.begin());
    return displays[(i+(direction<0?displays.size()-1:1))%displays.size()];
}
struct Box {int x,y,w,h;};
inline std::optional<Box> fit(Box usable,int w,int h){
    if(usable.w<=0||usable.h<=0||w<=0||h<=0)return {};
    w=std::min(w,usable.w);h=std::min(h,usable.h);
    const int64_t x=int64_t(usable.x)+(usable.w-w)/2,y=int64_t(usable.y)+(usable.h-h)/2;
    if(x>std::numeric_limits<int>::max()||y>std::numeric_limits<int>::max())return {};
    return Box{int(x),int(y),w,h};
}
class MidiInput {
    void* native=nullptr;
    int index=-1;
    std::string description="Off";
public:
    MidiInput()=default;
    MidiInput(const MidiInput&)=delete;MidiInput& operator=(const MidiInput&)=delete;
    ~MidiInput(){stop();}
    static unsigned count();
    void cycle_input();
    bool stop();
    bool consume(deck::Look& look);
    const std::string& label()const{return description;}
};
}
