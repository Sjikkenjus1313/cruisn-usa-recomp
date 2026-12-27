#pragma once
#include <SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <chrono>
#include <thread>
// Host playback only. Original guest synthesis, PCM format and producer cadence unchanged.
namespace z4 {
constexpr unsigned rate=22047, frames=832, bytes=frames*4, cap=8*bytes, prebuffer=3*bytes;
class Output {
    std::mutex mu;
    SDL_AudioDeviceID dev=0;
    bool initialized=false,started=false,closed=false;
    uint64_t packets=0,nonzero=0,queued=0,dropped=0,empty=0;
    unsigned peak=0;
    bool error(const char* reason){std::fprintf(stderr,"[Stage99Z4 Refuse] %s: %s\n",reason,SDL_GetError());std::fflush(stderr);return false;}
    void release(){if(dev){SDL_CloseAudioDevice(dev);dev=0;}if(initialized){SDL_QuitSubSystem(SDL_INIT_AUDIO);initialized=false;}}
public:
    // allow_dummy is used only by the isolated test probe, never the runtime.
    bool open(bool allow_dummy=false){
        std::lock_guard<std::mutex> lock(mu);
        if(closed)return true; // shutdown is already in progress
        if(dev)return true;
        if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return error("audio init");
        initialized=true;
        const char* driver=SDL_GetCurrentAudioDriver();
        if(!driver||!*driver||(!allow_dummy&&(!std::strcmp(driver,"dummy")||!std::strcmp(driver,"disk")))){release();return error("non-audible audio driver");}
        SDL_AudioSpec want{},got{};want.freq=rate;want.format=AUDIO_S16LSB;want.channels=2;want.samples=512;
        dev=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);
        if(!dev){release();return error("audio open");}
        if(got.freq!=int(rate)||got.format!=AUDIO_S16LSB||got.channels!=2){release();return error("stream format");}
        std::printf("[Stage99Z4 Device] driver=%s id=%u rate=%d channels=%u format=0x%04x samples=%u\n",driver,unsigned(dev),got.freq,unsigned(got.channels),unsigned(got.format),unsigned(got.samples));std::fflush(stdout);
        return true;
    }
    bool push(const int16_t* pcm){
        std::lock_guard<std::mutex> lock(mu);
        if(closed)return true; // no new host writes after synchronized shutdown
        if(!dev||!pcm)return error("audio not open or null PCM");
        ++packets;for(unsigned i=0;i<frames*2;++i)nonzero+=(pcm[i]!=0);
        const unsigned q=SDL_GetQueuedAudioSize(dev);
        if(started&&!q)++empty;
        if(q>cap-bytes){++dropped;return true;} // same bounded policy as Stage99X
        if(SDL_QueueAudio(dev,pcm,bytes)!=0)return error("SDL_QueueAudio");
        queued+=bytes;peak=std::max(peak,SDL_GetQueuedAudioSize(dev));
        if(!started&&queued>=prebuffer){SDL_PauseAudioDevice(dev,0);started=true;std::puts("[Stage99Z4 PlaybackStarted] prebuffer=3 packets");std::fflush(stdout);}
        return true;
    }
    void set_paused(bool paused){
        std::lock_guard<std::mutex> lock(mu);
        if(!closed && dev && started) SDL_PauseAudioDevice(dev, paused ? 1 : 0);
    }
    void close(){
        std::lock_guard<std::mutex> lock(mu);
        if(closed)return;
        closed=true;
        if(!dev){std::puts("[Stage99Z4 AudioClosed] no device");std::fflush(stdout);return;}
        if(started){const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(500);while(SDL_GetQueuedAudioSize(dev)&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(10));}
        const uint64_t remaining=SDL_GetQueuedAudioSize(dev),consumed=remaining<=queued?queued-remaining:0;
        release();
        std::printf("[Stage99Z4 AudioStats] packets=%llu nonzero_samples=%llu queued_bytes=%llu consumed_bytes=%llu dropped_packets=%llu empty_queue_observations=%llu peak_queue_ms=%.2f remaining_bytes=%llu\n",(unsigned long long)packets,(unsigned long long)nonzero,(unsigned long long)queued,(unsigned long long)consumed,(unsigned long long)dropped,(unsigned long long)empty,1000.0*peak/(rate*4),(unsigned long long)remaining);
        if(started&&consumed>0&&nonzero>0&&!dropped&&!remaining)std::puts("STAGE99Z4_NATIVE_PCM_DELIVERY_PASS");
        std::fflush(stdout);
    }
};
// Deliberately process-lifetime owned: existing game shutdown uses _exit, and
// multiple game/UI exit paths may call close. No static-destructor race.
inline Output& output(){static Output* instance=new Output;return *instance;}
}
