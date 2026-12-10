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
}
