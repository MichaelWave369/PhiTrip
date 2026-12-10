#pragma once
#include "audio_dsp.hpp"
#include <atomic>
#include <thread>

namespace trip::audio {
enum class Status {off,starting,active,unavailable};
constexpr const char* label(Status s) {
    switch(s){case Status::off:return "Off";case Status::starting:return "Starting";
        case Status::active:return "System";default:return "Unavailable";}
}
class Capture {
public:
    Capture()=default;
    ~Capture(){stop();}
    Capture(const Capture&)=delete;Capture& operator=(const Capture&)=delete;
    void start();
    void stop();
    Status status() const {return state.load();}
    Reading reading() const {return unpack_reading(published.load());}
private:
    std::atomic<Status> state{Status::off};
    std::atomic<uint64_t> published{0};
    std::jthread thread;
    void run(std::stop_token);
};
// Negotiates the default playback endpoint and loopback format. Never starts it or reads audio.
bool probe_endpoint();
}
