#include "audio_capture.hpp"
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <wrl/client.h>
#include <cstring>
#endif

namespace trip::audio {
void Capture::start(){
    if(thread.joinable())return;
    published.store(0);
#ifdef _WIN32
    state.store(Status::starting);
    try{thread=std::jthread([this](std::stop_token token){run(token);});}
    catch(...){state.store(Status::unavailable);}
#else
    state.store(Status::unavailable);
#endif
}
void Capture::stop(){
    if(thread.joinable()){thread.request_stop();thread.join();}
    published.store(0);state.store(Status::off);
}

#ifdef _WIN32
namespace {
using Microsoft::WRL::ComPtr;
using namespace std::chrono_literals;
struct Apartment {
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
struct Endpoint {
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    WAVEFORMATEX* format=nullptr;
    unsigned bytes=0;
    bool float_mix=false;
    ~Endpoint(){CoTaskMemFree(format);}
    bool open(){
        ComPtr<IMMDeviceEnumerator> devices;
        ComPtr<IMMDevice> output;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&devices)))||
           FAILED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&output))||
           FAILED(output->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,reinterpret_cast<void**>(client.GetAddressOf())))||
           FAILED(client->GetMixFormat(&format))||!format)return false;
        const auto& f=*format;
        auto tag=f.wFormatTag;
        if(tag==WAVE_FORMAT_EXTENSIBLE){
            if(f.cbSize<sizeof(WAVEFORMATEXTENSIBLE)-sizeof(WAVEFORMATEX))return false;
            auto guid=reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format)->SubFormat;
            constexpr GUID pcm{1,0,0x0010,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
            constexpr GUID fp{3,0,0x0010,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
            if(IsEqualGUID(guid,pcm))tag=WAVE_FORMAT_PCM;
            else if(IsEqualGUID(guid,fp))tag=WAVE_FORMAT_IEEE_FLOAT;
            else return false;
        }
        float_mix=tag==WAVE_FORMAT_IEEE_FLOAT;
        if(float_mix?f.wBitsPerSample!=32:(tag!=WAVE_FORMAT_PCM||
            (f.wBitsPerSample!=16&&f.wBitsPerSample!=24&&f.wBitsPerSample!=32)))return false;
        bytes=f.wBitsPerSample/8;
        if(!f.nChannels||f.nChannels>32||f.nBlockAlign<f.nChannels*bytes||
           f.nSamplesPerSec<16000||f.nSamplesPerSec>192000)return false;
        return SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,
                1000000,0,format,nullptr))&&SUCCEEDED(client->GetService(IID_PPV_ARGS(&capture)));
    }
    float decode(const BYTE* p) const {
        if(float_mix){float x;std::memcpy(&x,p,sizeof x);return x;}
        if(bytes==2){int16_t x;std::memcpy(&x,p,sizeof x);return x/32768.f;}
        if(bytes==3){
            int n=int(p[0])|(int(p[1])<<8)|(int(p[2])<<16);
            if(n&0x800000)n-=0x1000000;
            return n/8388608.f;
        }
        int32_t x;std::memcpy(&x,p,sizeof x);return x/2147483648.f;
    }
};
}
bool probe_endpoint(){
    Apartment com;
    if(FAILED(com.hr))return false;
    Endpoint e;
    return e.open();
}
void Capture::run(std::stop_token stop){
    Apartment com;
    if(FAILED(com.hr)){state.store(Status::unavailable);return;}
    Endpoint e;
    if(!e.open()||stop.stop_requested()||FAILED(e.client->Start())){
        state.store(Status::unavailable);return;
    }
    state.store(Status::active);
    Analyzer fft(e.format->nSamplesPerSec);
    RhythmTracker rhythm;
    const double sampleWindow=double(Analyzer::n)/e.format->nSamplesPerSec;
    auto last=std::chrono::steady_clock::now();
    Bands meter{};
    bool good=true;
    while(!stop.stop_requested()&&good){
        for(unsigned limit=0;limit<32&&!stop.stop_requested();++limit){
            UINT32 pending=0;
            if(FAILED(e.capture->GetNextPacketSize(&pending))){good=false;break;}
            if(!pending)break;
            BYTE* input=nullptr;UINT32 frames=0;DWORD flags=0;
            if(FAILED(e.capture->GetBuffer(&input,&frames,&flags,nullptr,nullptr))){good=false;break;}
            bool silent=(flags&AUDCLNT_BUFFERFLAGS_SILENT)||!input;
            auto maximum=std::min<UINT32>(frames,e.format->nSamplesPerSec/4);
            if((flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)||maximum<frames){
                fft.discard_partial();rhythm={};meter={};published.store(0);
            }
            for(UINT32 i=0;i<maximum&&!stop.stop_requested();++i){
                float left=0,right=0;
                if(!silent){
                    auto p=input+size_t(i)*e.format->nBlockAlign;
                    left=e.decode(p);right=e.format->nChannels>1?e.decode(p+e.bytes):left;
                }
                Bands next;
                if(fft.push(left,right,next)){
                    meter=smooth(meter,next);
                    published.store(pack_reading(meter,rhythm.push(next,sampleWindow)));
                    last=std::chrono::steady_clock::now();
                }
            }
            if(FAILED(e.capture->ReleaseBuffer(frames))){good=false;break;}
        }
        if(std::chrono::steady_clock::now()-last>90ms){
            fft.discard_partial();rhythm={};
            meter=smooth(meter,{});published.store(pack_reading(meter,{}));
        }
        if(good&&!stop.stop_requested())std::this_thread::sleep_for(8ms);
    }
    e.client->Stop();
    published.store(0);
    if(!good)state.store(Status::unavailable);
}
#else
bool probe_endpoint(){return false;}
void Capture::run(std::stop_token){}
#endif
}
