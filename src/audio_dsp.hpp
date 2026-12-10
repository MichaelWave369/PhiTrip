#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>

namespace trip::audio {
struct Bands {float bass=0, mid=0, high=0;};
class Analyzer {
public:
    static constexpr unsigned n=2048;
    explicit Analyzer(unsigned hz): rate(hz) {
        for(unsigned i=0;i<n;++i)window[i]=.5f-.5f*std::cos(2.f*std::numbers::pi_v<float>*i/(n-1));
    }
    void discard_partial(){used=0;}
    bool push(float left,float right,Bands& out) {
        l[used]=sample(left);r[used]=sample(right);
        if(++used!=n)return false;
        used=0;
        spectrum(l);spectrum(r);
        float power[3]{};
        for(unsigned k=1;k<n/2;++k){
            float hz=float(k)*rate/n;
            int band=hz<35.f?-1:hz<=250.f?0:hz<=2200.f?1:hz<=10000.f?2:-1;
            if(band>=0)power[band]+=.5f*(std::norm(l[k])+std::norm(r[k]));
        }
        auto energy=[](float x){return std::clamp((std::sqrt(x)*(4.f/n)-.002f)*3.8f,0.f,1.f);};
        out={energy(power[0]),energy(power[1]),energy(power[2])};
        return true;
    }
private:
    unsigned rate,used=0;
    std::array<float,n> window{};
    std::array<std::complex<float>,n> l{},r{};
    static float sample(float x){return std::isfinite(x)?std::clamp(x,-1.f,1.f):0.f;}
    void spectrum(std::array<std::complex<float>,n>& z) {
        for(unsigned i=0;i<n;++i)z[i]*=window[i];
        for(unsigned i=1,j=0;i<n;++i){
            unsigned bit=n>>1;
            while(j&bit){j^=bit;bit>>=1;}
            j^=bit;
            if(i<j)std::swap(z[i],z[j]);
        }
        for(unsigned len=2;len<=n;len<<=1){
            float a=-2.f*std::numbers::pi_v<float>/len;
            std::complex<float> root(std::cos(a),std::sin(a));
            for(unsigned i=0;i<n;i+=len){
                std::complex<float> w(1,0);
                for(unsigned j=0;j<len/2;++j){
                    auto p=z[i+j],q=w*z[i+j+len/2];
                    z[i+j]=p+q;z[i+j+len/2]=p-q;w*=root;
                }
            }
        }
    }
};
struct Rhythm {float pulse=0;int bpm=0;};
struct Reading {Bands bands;Rhythm rhythm;};
// Bass-weighted rising energy with a refractory window. Compare three recent
// onset intervals before showing BPM; no phase prediction or source separation.
class RhythmTracker {
    double clock=0,last=-4;
    float baseline=0,previous=0,pulse=0;
    std::array<double,3> intervals{};
    unsigned count=0,index=0;
public:
    Rhythm push(Bands b,double dt){
        if(!std::isfinite(dt)||dt<=0||dt>.25){*this={};return {};}
        auto finite=[](float x){return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;};
        clock+=dt;
        float energy=.72f*finite(b.bass)+.21f*finite(b.mid)+.07f*finite(b.high);
        double age=clock-last;
        pulse*=float(std::exp(-dt/.15));
        if(age>2.2){count=0;index=0;}
        float rise=energy-previous;
        if(age>=.28&&energy>.062f&&rise>.038f&&energy>baseline*1.34f+.020f){
            if(age>=60./190&&age<=60./55){
                intervals[index]=age;index=(index+1)%intervals.size();
                count=std::min(count+1,unsigned(intervals.size()));
            }else{count=0;index=0;}
            pulse=std::clamp(.45f+1.5f*rise,0.f,1.f);
            last=clock;age=0;
        }
        baseline+=float(1.-std::exp(-dt/.24))*(energy-baseline);
        previous=energy;
        int bpm=0;
        if(count==intervals.size()){
            auto [lo,hi]=std::minmax_element(intervals.begin(),intervals.end());
            double mean=(intervals[0]+intervals[1]+intervals[2])/3.;
            if(*hi-*lo<=.18*mean&&age<=std::max(.8,mean*1.7))
                bpm=int(std::lround(60./mean));
        }
        return {pulse<.005f?0.f:pulse,bpm};
    }
};
inline Bands smooth(Bands was,Bands now) {
    auto s=[](float prev,float target){return prev+(target-prev)*(target>prev?.54f:.21f);};
    return {s(was.bass,now.bass),s(was.mid,now.mid),s(was.high,now.high)};
}
inline uint32_t pack(Bands v) {
    auto p=[](float x){return uint32_t(std::clamp(x,0.f,1.f)*255.f+.5f);};
    return p(v.bass)|(p(v.mid)<<8)|(p(v.high)<<16);
}
inline Bands unpack(uint32_t v) {
    return {float(v&255)/255.f,float((v>>8)&255)/255.f,float((v>>16)&255)/255.f};
}
inline uint64_t pack_reading(Bands b,Rhythm r){
    uint64_t level=uint32_t(std::clamp(r.pulse,0.f,1.f)*255.f+.5f);
    return uint64_t(pack(b))|(level<<24)|(uint64_t(std::clamp(r.bpm,0,255))<<32);
}
inline Reading unpack_reading(uint64_t bits){
    return {unpack(uint32_t(bits)),{float((bits>>24)&255)/255.f,int((bits>>32)&255)}};
}
inline constexpr std::array<float,4> sensitivity{1.f,1.5f,2.f,.5f};
inline float boost(float v,unsigned step){
    return std::clamp(v*sensitivity[step%sensitivity.size()],0.f,1.f);
}
}
