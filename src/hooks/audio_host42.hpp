#include "stage99z3_guards.hpp"
#include "recomp.h"
#include "funcs.h"
// Stage92A: native shared renderer transport, bounded diagnostic.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
extern "C" int stage92_render(const unsigned char*,unsigned char*,unsigned,unsigned,unsigned);
#include <chrono>
struct Stage86Result { unsigned commands=0,stores=0,bytes=0,nonzero=0,peak=0,failed=0; uint32_t w0=0,w1=0; const char* reason=nullptr; };
static bool stage86_execute(uint8_t* rdram,uint32_t cmd,unsigned count,uint32_t pcm,unsigned samples,Stage86Result& r){
    r=Stage86Result{};
    auto reject=[&](const char* why){r.reason=why;return false;};
    auto word=[&](unsigned a){uint32_t x;std::memcpy(&x,rdram+a,4);return x;};
    auto inheap=[](unsigned a,unsigned n){return a>=0x3d31e0u&&a<=0x3e2150u&&n<=0x3e2150u-a;};
    unsigned c=cmd&0x1fffffffu,p=pcm&0x1fffffffu;
    if(!count||count>3072||!samples||samples>4096||c%8||p%8||!inheap(c,count*8)||!inheap(p,samples*4)||!(c+count*8<=p||p+samples*4<=c))return reject("guest bounds");
    unsigned n=0;
    for(unsigned k=0;k<count;k++){
        uint32_t a=word(c+8*k),b=word(c+8*k+4);r.failed=k;r.w0=a;r.w1=b;
        if(a>>24==8&&((a>>16)&255)==0)n=b&65535;
        if(a>>24==6){unsigned len=(n+7u)&~7u;if(!len||b!=p+r.bytes||len>samples*4-r.bytes)return reject("save coverage");r.bytes+=len;r.stores++;}
    }
    if(r.bytes!=samples*4||!r.stores)return reject("incomplete PCM coverage");
    static bool linked_reported=false;
    if(!linked_reported){
        std::puts("[Stage99Z5B Renderer] statically linked ABI1 external_library=0");
        std::fflush(stdout);linked_reported=true;
    }
    static std::vector<uint8_t> before(0x400000),next(0x400000);
    auto start=std::chrono::steady_clock::now();
    std::memcpy(before.data(),rdram,before.size());
    int rc=stage92_render(before.data(),next.data(),c,count,p);
    if(rc){std::fprintf(stderr,"[Stage92 Native] renderer rc=%d\n",rc);return reject("native renderer refused task");}
    std::vector<int16_t> audio(samples*2);
    for(unsigned i=0;i<samples*2;i++){int16_t x;std::memcpy(&x,next.data()+((p+2*i)^2u),2);audio[i]=x;if(x){++r.nonzero;r.peak=std::max(r.peak,(unsigned)std::abs((int)x));}}
    for(unsigned base=0;base<next.size();base+=256u){
        const unsigned end=std::min<unsigned>(base+256u,next.size());
        if(std::memcmp(before.data()+base,next.data()+base,end-base)==0)continue;
        for(unsigned i=base;i<end;++i)if(before[i]!=next[i]&&rdram[i]!=before[i])return reject("concurrent audio state write");
    }
    static unsigned frames=0;
    // Worker has checked all modified bytes against the dynamic command write set.
    // No writes to the live guest before success. The game thread is in the bounded probe.
    for(unsigned base=0;base<next.size();base+=256u){
        const unsigned end=std::min<unsigned>(base+256u,next.size());
        if(std::memcmp(before.data()+base,next.data()+base,end-base)==0)continue;
        for(unsigned i=base;i<end;++i)if(before[i]!=next[i])rdram[i]=next[i];
    }
    ++frames;r.commands=count;
    auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    if(frames<=8||frames%60==0)std::printf("[Stage92 NativeTiming] frame=%u render_commit_us=%lld\n",frames,(long long)us);return true;
}


extern "C" void cusa27_shadow_request(uint32_t, uint32_t, uint32_t); // CRUISN_AUDIO_STAGE27_GUARDED_BOOT_V1
// CRUISN_AUDIO_STAGE23_RESOURCE_REGISTRATION_AUDIT_V1 -- READ ONLY
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static bool cusa23_on() {
    static const bool enabled = []() {
        const char *e = std::getenv("CRUISN_AUDIO_STAGE23");
        return e && std::strcmp(e, "registration") == 0;
    }();
    return enabled;
}
static void cusa23_entry(int code, const char *name,
                         uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    if (!cusa23_on() || code < 0 || code >= 8) return;
    static uint32_t calls[8] = {};
    uint32_t n = ++calls[code];
    if (n <= 12 || (n <= 32768 && (n & (n - 1)) == 0)) {
        std::printf("[AudioStage23 Entry] fn=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X\n",
                    name, n, a0, a1, a2, a3);
        std::fflush(stdout);
    }
}
static void cusa23_snapshot(uint32_t sid, uint32_t accepted,
                            uint32_t count, uint32_t magic,
                            uint32_t count_hdr, uint32_t table_bytes,
                            uint32_t resource_ptr, uint32_t source_arg,
                            uint32_t reader, uint32_t base, uint32_t initialized,
                            uint32_t owner) {
    if (!cusa23_on()) return;
    static uint32_t n = 0;
    ++n;
    if (n <= 24 || (n <= 32768 && (n & (n - 1)) == 0)) {
        std::printf("[AudioStage23 State] n=%u sid=%u valid=%u count=%u "
                    "hdr_magic=%08X hdr_count=%u hdr_table_bytes=%u "
                    "resource_ptr=%08X source_arg=%08X reader=%08X "
                    "base=%08X initialized=%u owner=%08X\n",
                    n, sid, accepted, count, magic, count_hdr, table_bytes,
                    resource_ptr, source_arg, reader, base, initialized, owner);
        std::fflush(stdout);
    }
}
// CRUISN_AUDIO_STAGE22_REQUEST_GATE_V1 -- read-only request acceptance log
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static bool cusa22_enabled() {
    static const bool on = []() {
        const char* x = std::getenv("CRUISN_AUDIO_STAGE22");
        return x && std::strcmp(x, "gate") == 0;
    }();
    return on;
}
static void cusa22_gate_trace(unsigned phase, uint32_t sid,
                              uint32_t status, uint32_t voices,
                              uint32_t resource_count) {
    if (!cusa22_enabled()) return;
    static uint32_t counter[2] = {};
    if (phase > 1) return;
    const uint32_t n = ++counter[phase];
    if (n <= 48 || (n <= 32768 && (n & (n - 1)) == 0)) {
        std::printf("[AudioStage22] phase=%s n=%u sid=%u(0x%02X) "
                    "status=%08X allocated=%u resource_count=%u\n",
                    phase == 0 ? "validated" : "returned", n,
                    sid, sid, status, voices, resource_count);
        std::fflush(stdout);
    }
}
// CRUISN_AUDIO_STAGE21_SOUND_REQUESTS_TRACE_V1 (observational only)
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static bool cusa21_on() {
    static const bool ok=[](){ const char* s=std::getenv("CRUISN_AUDIO_STAGE21");
        return s && std::strcmp(s,"requests")==0; }();
    return ok;
}
static void cusa21_trace(unsigned id, const char* kind,
                         uint64_t a0,uint64_t a1,uint64_t a2,uint64_t a3) {
    if (!cusa21_on()) return;
    static uint32_t n[12] = {};
    if (id>=12) return;
    const uint32_t c=++n[id];
    if (c<=24 || (c<=16384 && (c&(c-1))==0)) {
        std::printf("[AudioStage21] kind=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X\n",
            kind,c,(unsigned)a0,(unsigned)a1,(unsigned)a2,(unsigned)a3);
        std::fflush(stdout);
    }
}
// CRUISN_AUDIO_STAGE20_SOUND_CHAIN_TRACE_V1 -- read-only trace
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static bool cusa20_on() {
    static bool yes=[](){const char* x=std::getenv("CRUISN_AUDIO_STAGE20");
        return x && std::strcmp(x,"commands")==0;}();
    return yes;
}
static void cusa20_trace(unsigned id,const char* site,
                         uint64_t a0,uint64_t a1,uint64_t a2,uint64_t a3) {
    if(!cusa20_on()) return;
    static unsigned cnt[32]={};
    if(id>=32) return;
    unsigned n=++cnt[id];
    if(n<=16 || (n<=4096 && (n&(n-1))==0)) {
        std::printf("[AudioStage20] site=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X\n",
            site,n,(unsigned)a0,(unsigned)a1,(unsigned)a2,(unsigned)a3);
        std::fflush(stdout);
    }
}










extern bool stage84_active;
extern "C" __attribute__((noipa)) void stage83_tick_done(uint8_t* rdram,recomp_context* ctx) { asm volatile("" : : "r"(rdram),"r"(ctx) : "memory"); }
// Optional boot-only output suppression. Never modify guest memory or synth state.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
struct Stage97StartupOutput {
    bool seen=false, active=false;
    unsigned blocks=0, nonzero=0;
    void finish(const char* reason){
        if(!active)return;
        active=false;
        std::printf("[Stage97 StartupOutput] end=%s blocks=%u muted_nonzero=%u\n",reason,blocks,nonzero);std::fflush(stdout);
    }
    void request(unsigned id,unsigned handle,unsigned frame,unsigned tasks){
        if(seen){finish("next_request");return;}
        seen=true;
        const char* e=std::getenv("CRUISN_STAGE97_STARTUP_MUTE");
        active=(!e||std::strcmp(e,"1")==0)&&id==0&&handle==1&&frame==0&&tasks==0;
        std::printf("[Stage97 StartupOutput] active=%u first_id=%u handle=%u frame=%u task=%u\n",unsigned(active),id,handle,frame,tasks);std::fflush(stdout);
    }
    void filter(int16_t* pcm,unsigned values,unsigned task,unsigned raw_nonzero){
        if(!active)return;
        if(task>=32){finish("cap");return;}
        std::memset(pcm,0,values*sizeof(*pcm));++blocks;nonzero+=raw_nonzero;
        if(task==31)finish("cap");
    }
};

// Stage92B: one owner, same emulation thread as the game. No injected sequence.
#include <SDL.h>
#include <chrono>
// Native SDL playback, with the original Stage94 producer timing model.
#include "stage99z4_audio.hpp"
static bool stage94_active=false;
static double stage94_pending=0;
static auto stage94_clock=std::chrono::steady_clock::now();
static unsigned stage94_queue(){
    if(!stage94_active)return 0;
    auto now=std::chrono::steady_clock::now();
    double spent=std::chrono::duration<double>(now-stage94_clock).count()*22047.0*4.0;
    stage94_pending=spent>=stage94_pending?0:stage94_pending-spent;
    stage94_clock=now;
    return (unsigned)stage94_pending;
}
static bool stage94_open(){
    if(!z4::output().open())return false;
    stage94_active=true;
    stage94_clock=std::chrono::steady_clock::now();return true;
}
static bool stage94_send(const int16_t* audio){
    stage94_queue();
    if(!z4::output().push(audio))return false;
    stage94_pending+=3328;return true;
}
extern "C" void stage99z4_audio_close(){z4::output().close();}
extern "C" void stage99z4_audio_set_paused(bool paused){
    z4::output().set_paused(paused);
    if(!paused) stage94_clock=std::chrono::steady_clock::now();
}

extern bool stage84_active, stage85_rendering;
extern "C" void stage85_begin_task();
extern "C" unsigned stage85_task_steps();
extern "C" void stage87v6_begin_task();
extern "C" unsigned stage87v6_task_steps();
extern "C" void stage87v4_begin_task();
extern "C" unsigned stage87v4_task_steps();
extern "C" void stage87v3_begin_task();
extern "C" unsigned stage87v3_task_steps();
static bool stage92b_ready=false;
static bool stage92b_device=false;
static bool stage92b_started=false;
static unsigned stage92b_frames=0, stage92b_tasks=0, stage92b_nonzero=0, stage92b_underruns=0;
#include "guard.hpp"
static unsigned stage92b_requests=0;
static Stage97StartupOutput stage97_startup;
static constexpr unsigned stage92b_rate=22047, stage92b_samples=832, stage92b_bytes=3328;
[[noreturn]] static void stage92b_stop(const char* reason){
    std::fprintf(stderr,"[Stage92B Refuse] %s\n",reason); std::fflush(stderr); std::abort();
}
// Equivalent to the list-aging portion of original func_80106014.
// Its PI completion-drain loop is not applicable: Stage91 DMA is synchronous.
// Only run between tasks, after the previous native RSP rendering has finished.
static void stage92b_cache_maintenance(uint8_t* rdram){
    constexpr uint32_t base=0x803beec0u, data=0x803bf1e0u, usedhead=0x801493b4u, freehead=0x801493b8u;
    constexpr unsigned n=40;
    auto rd=[&](uint32_t a)->uint32_t{return (uint32_t)MEM_W(0,a);};
    auto wr=[&](uint32_t a,uint32_t v){MEM_W(0,a)=S32(v);};
    auto index=[&](uint32_t a)->unsigned{if(a<base||a>=base+20*n||(a-base)%20)stage92b_stop("cache pointer outside record pool");return (a-base)/20;};
    auto validate=[&](){
        uint64_t seen=0;unsigned count=0;
        for(uint32_t head:{usedhead,freehead}){
            uint32_t prev=0;
            for(uint32_t a=rd(head);a;){
                unsigned i=index(a);uint64_t bit=uint64_t(1)<<i;
                if((seen&bit)||rd(a+4)!=prev||rd(a+16)!=data+i*2048u)stage92b_stop("cache list integrity");
                seen|=bit;++count;prev=a;a=rd(a);
            }
        }
        if(count!=n)stage92b_stop("cache partition incomplete");
    };
    if(stage84_active||stage85_rendering||rd(0x80132720u)!=2048u||rd(0x80132684u)>n||rd(0x8013a440u)!=0u)stage92b_stop("cache maintenance contract");
    validate();
    const uint32_t age=rd(0x80132680u),keep=rd(0x80132728u),requests=rd(0x80132684u);
    unsigned recycled=0;
    for(uint32_t a=rd(usedhead);a;){
        uint32_t next=rd(a),prev=rd(a+4);
        // Original unsigned comparison at 801060CC: last_use + retention < age.
        if(uint32_t(rd(a+12)+keep)<age){
            if(a==rd(usedhead))wr(usedhead,next);
            if(next)wr(next+4,prev);
            if(prev)wr(prev,next);
            uint32_t h=rd(freehead);
            if(h){uint32_t hn=rd(h);wr(a+4,h);wr(a,hn);if(hn)wr(hn+4,a);wr(h,a);}
            else {wr(freehead,a);wr(a,0);wr(a+4,0);}
            ++recycled;
        }
        a=next;
    }
    wr(0x80132684u,0);wr(0x80132680u,age+1u);
    validate();
    if(age<5||recycled||age%60==0){std::printf("[Stage92B V13 Cache] age=%u retention=%u previous_reads=%u recycled=%u\n",age,keep,requests,recycled);std::fflush(stdout);}
}

extern "C" bool stage92b_armed(){return stage92b_ready;}
#include "stage99z1_boot.hpp"
extern "C" __attribute__((noipa)) void stage83_tick_probe(uint8_t* rdram,recomp_context* ctx){
    if(stage92b_ready) return;
    z1::guard("handoff",[&](z1::Verifier& v){v.handoff(rdram,(uint32_t)ctx->r2);});
    z3::handoff(rdram);
    if((uint32_t)ctx->r2!=1u || (uint32_t)MEM_W(0,0x80132694u)!=1u || (uint32_t)MEM_W(0,0x80132764u)!=0u || (uint32_t)MEM_W(0,0x80149364u)!=0x80149430u || (uint32_t)MEM_W(0,0x801466dcu)!=0x803fe6a0u)stage92b_stop("startup graph");
    stage92b_ready=true;
    std::printf("[Stage92B Armed] original_startup_handle=1 forced_sequence=0\n"); std::fflush(stdout);
}
static void stage92b_request(unsigned id,unsigned handle){
    const unsigned queued=stage92b_device ? stage94_queue() : 0u;
    const auto now=std::chrono::steady_clock::now();
    static const auto origin=now;
    const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(now-origin).count();
    std::printf("[Stage92B V13 RequestTiming] frame=%u tasks=%u id=%u handle=%u queue=%u queue_ms=%.2f elapsed_us=%lld device_open=%u\n",stage92b_frames,stage92b_tasks,id,handle,queued,1000.0*queued/(4.0*stage92b_rate),(long long)elapsed,unsigned(stage92b_device!=0));std::fflush(stdout);
    stage97_startup.request(id,handle,stage92b_frames,stage92b_tasks);
    if(++stage92b_requests<=200u || stage92b_requests%100u==0){std::printf("[Stage92B Request] n=%u id=%u handle=%u natural=1\n",stage92b_requests,id,handle);std::fflush(stdout);}
}
static void stage92b_summary(unsigned queued){
    std::printf("[Stage92B Progress] frames=%u tasks=%u nonzero=%u requests=%u underruns=%u queue=%u\n",stage92b_frames,stage92b_tasks,stage92b_nonzero,stage92b_requests,stage92b_underruns,queued); std::fflush(stdout);
}
extern "C" void stage92b_pump(uint8_t* rdram,recomp_context* ctx){
    if(!stage92b_ready)return;
    using clock=std::chrono::steady_clock;
    const auto frame_start=clock::now();
    static auto interval_start=frame_start;
    static unsigned interval_frames=0;
    static uint64_t pump_us=0;
    ++stage92b_frames;
    // Measures frame-boundary cadence, not SDL presentation FPS.
    if(interval_frames>=60u){
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(frame_start-interval_start).count();
        if(elapsed>0)std::printf("[Stage92B V13 Timing] frames=%u interval_us=%lld guest_frame_hz=%.2f mean_pump_ms=%.3f\n",stage92b_frames,(long long)elapsed,1000000.0*interval_frames/elapsed,double(pump_us)/interval_frames/1000.0);
        interval_start=frame_start;interval_frames=0;pump_us=0;
    }
    if(!stage92b_device){
        if(!stage94_open())stage92b_stop("Stage99Z4 native audio device not ready");
        stage92b_device=true;
        std::printf("[Stage99Z4 Output] native SDL queue rate=22047 channels=2 external_sink=0\n");std::fflush(stdout);
    }
    unsigned queued=stage94_queue();
    if(stage92b_started && queued==0)++stage92b_underruns;
    // Backpressure: keep 3 packets (~113 ms) buffered during racing and 6 packets (~226 ms) during
    // menus/Top 10 so durable EEPROM/Controller Pak flushes never cause an audio gap.
    extern volatile uint32_t g_active_overlay_seg;
    const bool in_race = (g_active_overlay_seg == 2u);
    const unsigned target_packets = in_race ? 3u : 6u;
    for(unsigned k=0;k<4 && queued<target_packets*stage92b_bytes;++k){
        const uint32_t sp=(uint32_t)ctx->r29;
        if((sp&7u)||sp<0x8013c400u||sp>0x8013c900u){std::fprintf(stderr,"[Stage92B Stack] frame=%u sp=%08x\n",stage92b_frames,sp);stage92b_stop("live stack outside recovered guard range");}
        const uint32_t mgr=(uint32_t)MEM_W(0,0x8013ad40u),cmd=(uint32_t)MEM_W(0,0x80149350u),desc=(uint32_t)MEM_W(0,0x80149358u);
        const uint32_t cap=(uint32_t)MEM_W(0,0x801493ccu);
        if(mgr!=0x80149364u || (uint32_t)MEM_W(0,mgr)!=0x80149430u || (uint32_t)MEM_W(0,0x801466dcu)!=0x803fe6a0u || (uint32_t)MEM_W(0,0x80132764u)!=0u || cmd!=0x803d31e0u || desc!=0x803df1e0u || cap!=3072u || (uint32_t)MEM_W(0,0x801493c8u)!=stage92b_samples || (uint32_t)MEM_W(0,desc)!=0x803df230u){std::fprintf(stderr,"[Stage92B Graph] frame=%u manager=%08x cmd=%08x desc=%08x cap=%u heap=%08x lock=%08x\n",stage92b_frames,mgr,cmd,desc,cap,(uint32_t)MEM_W(0,0x801466dcu),(uint32_t)MEM_W(0,0x80132764u));stage92b_stop("live buffer graph changed");}
        const uint32_t pcm=(uint32_t)MEM_W(0,desc);
        recomp_context tick=*ctx;tick.f_odd=&tick.f0.u32h;tick.r29=S32(sp-0x40u);
        const uint32_t tsp=(uint32_t)tick.r29,countptr=tsp+0x10u,before=(uint32_t)MEM_W(0x20,mgr);
        MEM_W(0,countptr)=0;
        tick.r4=S32(cmd);tick.r5=S32(countptr);tick.r6=S32(pcm&0x1fffffffu);tick.r7=S32(stage92b_samples);
        // All interpreter counters must be reset outside active synthesis.
        stage85_begin_task();
        stage87v6_begin_task();
        stage87v4_begin_task();
        stage87v3_begin_task();
        stage92b_cache_maintenance(rdram);
        stage84_active=true;stage85_rendering=true;
        func_80123748(rdram,&tick);
        stage85_rendering=false;stage84_active=false;
        if(stage92b_tasks<8u || (stage92b_tasks+1u)%60u==0u){
            std::printf("[Stage92B V13 Budget] task=%u filter=%u helper=%u start=%u control=%u\n",stage92b_tasks+1u,stage85_task_steps(),stage87v6_task_steps(),stage87v4_task_steps(),stage87v3_task_steps());std::fflush(stdout);
        }
        const uint32_t count=(uint32_t)MEM_W(0,countptr),after=(uint32_t)MEM_W(0x20,mgr);
        if((uint32_t)tick.r29!=tsp||!count||count>cap||(uint32_t)tick.r2!=cmd+8u*count||after-before!=stage92b_samples||(uint32_t)MEM_W(0,0x80132764u)!=0u||(uint32_t)MEM_W(0,0x801466dcu)!=0x803fe6a0u)stage92b_stop("synth return contract");
        Stage86Result result;
        if(!stage86_execute(rdram,cmd,count,pcm,stage92b_samples,result)){
            std::printf("[Stage92B Unsupported] task=%u n=%u %08x %08x reason=%s\n",stage92b_tasks+1,result.failed,result.w0,result.w1,result.reason);std::fflush(stdout);
            for(unsigned j=0;j<count;++j)std::printf("[Stage92B FailedCommand] i=%u %08x %08x\n",j,(uint32_t)MEM_W(0,cmd+j*8u),(uint32_t)MEM_W(0,cmd+j*8u+4u));
            std::fflush(stdout);
            FILE* f=std::fopen("audio_stage99v_next_capture.bin","wbx");if(f){std::fwrite(rdram,1,0x400000u,f);std::fclose(f);}stage92b_stop("native renderer rejected task");
        }
        // N64 RDRAM is word-swapped; extract host little-endian stereo samples.
        int16_t audio[stage92b_samples*2];for(unsigned i=0;i<stage92b_samples*2;++i)std::memcpy(&audio[i],rdram+(((pcm&0x1fffffffu)+2*i)^2u),2);
        stage97_startup.filter(audio,stage92b_samples*2,stage92b_tasks,result.nonzero);
        if(!stage94_send(audio))stage92b_stop("Stage99Z4 native PCM queue failed");
        ++stage92b_tasks;stage92b_nonzero+=result.nonzero;queued=stage94_queue();
        if(stage92b_tasks<=8 || stage92b_tasks%60==0){std::printf("[Stage92B Task] frame=%u task=%u commands=%u nonzero=%u peak=%u queue=%u\n",stage92b_frames,stage92b_tasks,count,result.nonzero,result.peak,queued);std::fflush(stdout);}
    }
    if(!stage92b_started && queued>=2*stage92b_bytes){stage92b_started=true;std::printf("[Stage92B Playback] started queue=%u\n",queued);std::fflush(stdout);}
    if(stage92b_frames<=4||stage92b_frames%60==0)stage92b_summary(queued);
    ++interval_frames;
    pump_us+=std::chrono::duration_cast<std::chrono::microseconds>(clock::now()-frame_start).count();
    static const unsigned frame_limit=[](){
        const int v=yc3_limit(std::getenv("CRUISN_STAGE99YC3_FRAME_LIMIT"));
        if(v<0)stage92b_stop("invalid C3 diagnostic frame limit");
        std::printf("[Stage99YC3 FrameLimit] limit=%d\n",v);std::fflush(stdout);return (unsigned)v;
    }();
    if(stage92b_frames==12001u){std::printf("[Stage99YC3 BeyondLegacyLimit] frame=%u\n",stage92b_frames);std::fflush(stdout);}
    if(yc3_reached(stage92b_frames,frame_limit)){stage92b_summary(queued);std::printf("[Stage92B Limit] frame=%u\n",stage92b_frames);std::fflush(stdout);std::exit(0);}
}













































