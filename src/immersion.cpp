#include "immersion.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

namespace trip::immersion {
#ifdef _WIN32
namespace {
// One input per application process. Static lifetime keeps context valid even
// if a device driver refuses to close. No driver calls or allocation in callback.
Mailbox mailbox;
std::atomic<unsigned> accepting{0};
void CALLBACK receive(HMIDIIN,UINT msg,DWORD_PTR,DWORD_PTR packet,DWORD_PTR){
    if(msg==MIM_DATA&&accepting.load(std::memory_order_acquire))mailbox.ingest(uint32_t(packet));
}
}
unsigned MidiInput::count(){return midiInGetNumDevs();}
bool MidiInput::stop(){
    accepting.store(0,std::memory_order_release);
    if(native){
        auto h=static_cast<HMIDIIN>(native);
        midiInStop(h);
        auto rc=midiInClose(h);
        if(rc!=MMSYSERR_NOERROR){
            mailbox.clear();description="Close failed ("+std::to_string(rc)+"); input ignored";return false;
        }
        native=nullptr;
    }
    index=-1;mailbox.clear();description="Off";return true;
}
void MidiInput::cycle_input(){
    const auto next=index+1;
    if(!stop())return;
    unsigned n=count();
    if(!n){description="No MIDI inputs";return;}
    if(unsigned(next)>=n)return; // after last device, turn off
    HMIDIIN h=nullptr;
    auto rc=midiInOpen(&h,UINT(next),reinterpret_cast<DWORD_PTR>(&receive),0,CALLBACK_FUNCTION);
    if(rc!=MMSYSERR_NOERROR){index=next;description="Open failed ("+std::to_string(rc)+")";return;}
    native=h;index=next;
    rc=midiInStart(h);
    if(rc!=MMSYSERR_NOERROR){
        if(stop()){index=next;description="Start failed ("+std::to_string(rc)+")";}
        return;
    }
    // Label by index; avoid leaking or misencoding driver-supplied device names.
    description="Input "+std::to_string(index+1)+"/"+std::to_string(n);
    accepting.store(1,std::memory_order_release);
}
bool MidiInput::consume(deck::Look& look){
    if(!native||!accepting.load(std::memory_order_acquire))return false;
    bool changed=false;
    for(unsigned i=0;i<8;++i)if(auto v=mailbox.take(i))changed=apply(look,{i,v-1})||changed;
    return changed;
}
#else
unsigned MidiInput::count(){return 0;}
bool MidiInput::stop(){description="Off";return true;}
void MidiInput::cycle_input(){description="Windows MIDI only";}
bool MidiInput::consume(deck::Look&){return false;}
#endif
}
