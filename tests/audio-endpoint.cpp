#include "../src/audio_capture.hpp"
#include <iostream>
int main(){
    trip::audio::Capture off;
    if(off.status()!=trip::audio::Status::off||trip::audio::pack(off.levels())!=0)return 2;
    if(!trip::audio::probe_endpoint()){
        std::cerr<<"Default playback loopback could not be initialized; no audio was started or read.\n";
        return 1;
    }
    std::cout<<"Windows playback loopback initialization passed; no audio started, read or saved.\n";
}
