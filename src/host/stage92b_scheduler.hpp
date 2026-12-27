#include "bindings49.h"
// CRUISN_AUDIO_STAGE8_FIBER_V1
// Native, *single-host-thread* worker fibers. They never run concurrently with
// the game emulation thread. Stage100B3: Windows/Linux cooperative platform fibers.
#pragma once
#include "audio8_hooks.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <SDL.h>
#if defined(__linux__) || defined(_WIN32)
#include "platform100.hpp"
#include <array>
#include <memory>
#endif

extern "C" bool audio8_active() {
#if defined(__linux__) || defined(_WIN32)
    static bool enabled = [] {
        const char* p = std::getenv("CRUISN_AUDIO_STAGE8");
        return p && std::strcmp(p, "fiber") == 0;
    }();
    return enabled;
#else
    return false;
#endif
}

// This prototype intentionally uses existing N64 memory access macros. Unlike
// the UI/SDL thread, queue and scheduler calls occur on the emulation thread.
static bool audio8_valid_addr(uint32_t a, uint32_t bytes = 4) {
    const uint32_t off = a & 0x1FFFFFFFu;
    return (a & 0xE0000000u) == E9_BIND_AE056E11E2EC996FFA95 &&
           off < 0x00800000u && bytes <= 0x00800000u - off;
}

#if defined(__linux__) || defined(_WIN32)
struct Audio8Fiber {
    cusa100::Fiber* host=nullptr; // emulation-thread/process lifetime
    recomp_context mips{};
    uint32_t id=0, entry=0, arg=0, mips_stack=0;
    uint32_t waiting_queue=0;
    bool registered=false, initialized=false, finished=false;
};
static std::array<Audio8Fiber, 2> g_audio8_fibers{};
static cusa100::Root* g_audio8_root=nullptr; // constructed on emulation thread, not SDL thread
static int g_audio8_running = -1;
static uint8_t* g_audio8_rdram = nullptr;
static uint64_t g_audio8_frames=0, g_audio8_sends=0, g_audio8_recvs=0, g_audio8_yields=0;
static uint64_t g_audio8_invalid=0;
static uint64_t g_audio8_dma_calls=0, g_audio8_pcm_queued=0;
static SDL_AudioDeviceID g_audio8_device=0;
static int g_audio8_rate=0;

static int audio8_slot_by_id(uint32_t id) { return id == 3 ? 0 : id == 6 ? 1 : -1; }
static bool audio8_queue_ok(uint8_t* rdram, uint32_t addr) {
    // CRUISN_AUDIO_STAGE51_QUEUE_ALIGNMENT_V1: queue words need 4-byte alignment.
    // Keep audio8_valid_addr usable for arbitrary byte ranges.
    if ((addr & 3u) != 0u || !audio8_valid_addr(addr, 24)) return false;
    const int32_t cap = MEM_W(16, addr);
    const uint32_t buf = (uint32_t)MEM_W(20, addr);
    return cap > 0 && cap <= 128 && (buf & 3u) == 0u &&
           audio8_valid_addr(buf, (uint32_t)cap * 4u);
}
static void audio8_yield(uint32_t blocked) {
    if (g_audio8_running < 0) return;
    const int slot = g_audio8_running;
    g_audio8_fibers[slot].waiting_queue = blocked;
    ++g_audio8_yields;
    g_audio8_running = -1;
    g_audio8_fibers[slot].host->yield();
    // resumed here by audio8_tick()
}
static void audio8_trampoline(int slot) {
    Audio8Fiber &f = g_audio8_fibers[slot];
    printf("[AudioStage8 Fiber] entered id=%u entry=%08X n64sp=%08X\n", f.id,f.entry,f.mips_stack);
    fflush(stdout);
    recomp_func_t* fn = get_function((int32_t)f.entry);
    if (fn) fn(g_audio8_rdram, &f.mips);
    f.finished = true;
    printf("[AudioStage8 Fiber] exited id=%u\n", f.id); fflush(stdout);
}
static void audio8_note_start(uint32_t id, uint32_t entry, uint32_t arg, uint32_t stack) {
    if (!audio8_active()) return;
    int slot = audio8_slot_by_id(id);
    if (slot < 0) return;
    auto& f = g_audio8_fibers[slot];
    if (f.registered) return;
    f.id = id; f.entry = entry; f.arg = arg; f.mips_stack = stack;
    f.registered = true;
    printf("[AudioStage8 Register] id=%u entry=%08X stack=%08X valid=%d\n",
           id,entry,stack,(int)audio8_valid_addr(stack,64)); fflush(stdout);
}
static void audio8_tick(uint8_t* rdram) {
    if (!audio8_active()) return;
    g_audio8_rdram = rdram;
    ++g_audio8_frames;
    for (int slot = 0; slot < 2; ++slot) {
        Audio8Fiber& f = g_audio8_fibers[slot];
        if (!f.registered || f.finished || !audio8_valid_addr(f.mips_stack,64)) continue;
        if (!f.initialized) {
            if (!get_function((int32_t)f.entry)) continue;
            f.mips = recomp_context{};
            f.mips.f_odd = &f.mips.f0.u32h;
            f.mips.r29 = (int32_t)f.mips_stack;
            f.mips.r4 = (int32_t)f.arg;
            if(!g_audio8_root)g_audio8_root=new cusa100::Root;
            f.host=new cusa100::Fiber(*g_audio8_root,[slot](cusa100::Fiber&){audio8_trampoline(slot);});
            f.initialized=true;
        }
        if (f.waiting_queue != 0) {
            if (!audio8_queue_ok(rdram, f.waiting_queue)) continue;
            if (MEM_W(8, f.waiting_queue) <= 0) continue;
        }
        f.waiting_queue=0;
        g_audio8_running=slot;
        try { f.host->resume(); }
        catch (...) { g_audio8_running=-1; throw; }
        g_audio8_running=-1;
    }
    if (g_audio8_frames == 1 || g_audio8_frames % 120 == 0) {
        printf("[AudioStage8 State] frame=%llu send=%llu recv=%llu yield=%llu invalid=%llu t3=%d/%08X t6=%d/%08X\n",
               (unsigned long long)g_audio8_frames,
               (unsigned long long)g_audio8_sends, (unsigned long long)g_audio8_recvs,
               (unsigned long long)g_audio8_yields,(unsigned long long)g_audio8_invalid,
               (int)g_audio8_fibers[0].initialized,g_audio8_fibers[0].waiting_queue,
               (int)g_audio8_fibers[1].initialized,g_audio8_fibers[1].waiting_queue);
        printf("[AudioStage8 Playback] ai_dma=%llu queued=%llu device=%u\n",
               (unsigned long long)g_audio8_dma_calls,
               (unsigned long long)g_audio8_pcm_queued,(unsigned)g_audio8_device);
        fflush(stdout);
    }
}
#else
static void audio8_note_start(uint32_t,uint32_t,uint32_t,uint32_t) {}
static void audio8_tick(uint8_t*) {}
#endif

extern "C" void audio8_queue_init(uint8_t* rdram, recomp_context* ctx) {
    // CRUISN_AUDIO_STAGE51_QUEUE_ALIGNMENT_V1: check before first queue word write.
    if (((uint32_t)ctx->r4 & 3u) != 0u ||
        !audio8_valid_addr((uint32_t)ctx->r4,24)) { ctx->r2=-1; return; }
    const int cap=(int)ctx->r6;
    if (cap < 1 || cap > 128 || ((uint32_t)ctx->r5 & 3u) != 0u ||
        !audio8_valid_addr((uint32_t)ctx->r5,(uint32_t)cap*4)) {
        ctx->r2=-1; return;
    }
    MEM_W(0, ctx->r4)=0; MEM_W(4,ctx->r4)=0;
    MEM_W(8, ctx->r4)=0; MEM_W(12,ctx->r4)=0;
    MEM_W(16,ctx->r4)=cap; MEM_W(20,ctx->r4)=ctx->r5;
    ctx->r2=0;
    if ((uint32_t)ctx->r4==E9_BIND_CCA29B8ED2E183F16D73)
        printf("[AudioStage8 QueueInit] q=%08X cap=%d buf=%08X\n",
               (uint32_t)ctx->r4,cap,(uint32_t)ctx->r5);
}
extern "C" void audio8_queue_send(uint8_t* rdram, recomp_context* ctx) {
#if defined(__linux__) || defined(_WIN32)
    const uint32_t q=(uint32_t)ctx->r4, message=(uint32_t)ctx->r5;
    if (!audio8_queue_ok(rdram,q)) { ++g_audio8_invalid; ctx->r2=-1; return; }
    for (;;) {
        const int cap=MEM_W(16,q), count=MEM_W(8,q), first=MEM_W(12,q);
        if (count < 0 || count > cap || first < 0 || first >= cap) {
            ++g_audio8_invalid;ctx->r2=-1;return;
        }
        if (count < cap) {
            const uint32_t buf=(uint32_t)MEM_W(20,q);
            MEM_W(4u*((first+count)%cap),buf)=(int32_t)message;
            MEM_W(8,q)=count+1;
            ++g_audio8_sends;
            if (g_audio8_sends < 20)
                printf("[AudioStage8 Send] q=%08X msg=%08X count=%d\n",q,message,count+1);
            ctx->r2=0;return;
        }
        if (ctx->r6!=1 || g_audio8_running<0) {ctx->r2=-1;return;}
        audio8_yield(0); // full queue: recheck next frame
    }
#else
    ctx->r2=-1;
#endif
}
extern "C" void audio8_queue_recv(uint8_t* rdram, recomp_context* ctx) {
#if defined(__linux__) || defined(_WIN32)
    const uint32_t q=(uint32_t)ctx->r4, dest=(uint32_t)ctx->r5;
    if (!audio8_queue_ok(rdram,q) || (dest && !audio8_valid_addr(dest))) {
        ++g_audio8_invalid;ctx->r2=-1;return;
    }
    for (;;) {
        const int cap=MEM_W(16,q), count=MEM_W(8,q), first=MEM_W(12,q);
        if (count<0 || count>cap || first<0 || first>=cap) {
            ++g_audio8_invalid;ctx->r2=-1;return;
        }
        if (count>0) {
            const uint32_t buf=(uint32_t)MEM_W(20,q);
            const uint32_t msg=(uint32_t)MEM_W(4u*first,buf);
            if (dest) MEM_W(0,dest)=(int32_t)msg;
            MEM_W(12,q)=(first+1)%cap;MEM_W(8,q)=count-1;
            ++g_audio8_recvs;
            if (g_audio8_recvs < 20)
                printf("[AudioStage8 Recv] q=%08X msg=%08X remaining=%d\n",q,msg,count-1);
            ctx->r2=0;return;
        }
        if (ctx->r6!=1 || g_audio8_running<0) {ctx->r2=-1;return;}
        audio8_yield(q);
    }
#else
    ctx->r2=-1;
#endif
}
// Called only following successful N64 AI register writes in func_80123540.
extern "C" bool stage92b_armed();
extern "C" void audio8_dma(uint8_t* rdram, uint32_t addr, uint32_t size) {
    if(stage92b_armed())return; // one SDL producer only
#if defined(__linux__) || defined(_WIN32)
    if (!audio8_active()) return;
    ++g_audio8_dma_calls;
    const uint32_t phys = addr & 0x007FFFFFu;
    const uint32_t bytes = size & ~7u;
    if ((addr & 7u) || bytes < 8u || bytes > 0x4000u ||
        phys > 0x00800000u - bytes) {
        if (g_audio8_dma_calls <= 8)
            printf("[AudioStage8 DMA] reject addr=%08X size=%08X\n", addr,size);
        return;
    }
    // DAC divisor at 0xA4500010; port stores MMIO registers in host RDRAM.
    // CRUISN_AUDIO_STAGE9_MMIO_SAFETY_FIX_V1:
    // 0x04500010 is an N64 MMIO address, NOT an offset in 8 MiB RDRAM.
    // Use the same register accessor as the recompiled AI code.
    const uint32_t dac=(uint32_t)MEM_W(0, 0xA4500010u);
    const uint32_t rate=(dac>=700u && dac<=4095u) ? 48681812u/(dac+1u) : 32000u;
    if (!g_audio8_device) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
            printf("[AudioStage8 Device] init failed: %s\n",SDL_GetError());return;
        }
        SDL_AudioSpec want{}, have{};
        want.freq=(int)rate;
        want.format=AUDIO_S16SYS;
        want.channels=2;
        want.samples=1024;
        g_audio8_device=SDL_OpenAudioDevice(nullptr,0,&want,&have,0);
        if (!g_audio8_device) {
            printf("[AudioStage8 Device] open failed: %s\n", SDL_GetError());return;
        }
        g_audio8_rate=have.freq;
        SDL_PauseAudioDevice(g_audio8_device,0);
        printf("[AudioStage8 Device] opened rate=%d channels=%u format=%04X\n",
               g_audio8_rate,(unsigned)have.channels,(unsigned)have.format);
    }
    std::vector<int16_t> pcm(bytes/2u);
    for (uint32_t i=0; i<bytes; i+=4u) {
        uint32_t w=0;
        std::memcpy(&w,rdram+phys+i,4u);
        pcm[i/2u]=(int16_t)(w>>16);
        pcm[i/2u+1u]=(int16_t)(w&0xffffu);
    }
    const uint32_t buffered=SDL_GetQueuedAudioSize(g_audio8_device);
    const uint32_t max_buffer=(uint32_t)g_audio8_rate*4u*150u/1000u;
    if (buffered+bytes <= max_buffer &&
        SDL_QueueAudio(g_audio8_device,pcm.data(),bytes)==0) ++g_audio8_pcm_queued;
    if (g_audio8_dma_calls<=12 || g_audio8_dma_calls%256u==0)
        printf("[AudioStage8 DMA] count=%llu queued=%llu addr=%08X len=%u rate=%u\n",
               (unsigned long long)g_audio8_dma_calls,
               (unsigned long long)g_audio8_pcm_queued,addr,bytes,rate);
#else
    (void)rdram;(void)addr;(void)size;
#endif
}

extern "C" void audio8_pause(uint8_t* rdram) {
#if defined(__linux__) || defined(_WIN32)
    (void)rdram;
    if (audio8_active() && g_audio8_running>=0) audio8_yield(0);
#else
    (void)rdram;
#endif
}

// CRUISN_AUDIO_STAGE9_EVENTS_V1
// N64 libultra event IDs: SP=4, SI=5, AI=6, VI=7, PI=8, DP=9.
// An event is delivered only after a real completion/tick has been observed.
// This patch deliberately wires VI timer ticks only. SP/DP must be wired to
// validated task completion in a later patch; do not generate them per frame.
#if defined(__linux__) || defined(_WIN32)
struct Audio9Registration {
    uint32_t queue = 0;
    uint32_t message = 0;
    bool present = false;
};
static std::array<Audio9Registration,15> g_audio9_regs{};
static uint64_t g_audio9_registers = 0, g_audio9_delivered = 0;
static uint64_t g_audio9_dropped = 0, g_audio9_unhandled = 0;
static uint64_t g_audio9_real_vi_ticks = 0, g_audio9_coalesced = 0;
static uint64_t g_audio9_pumps = 0;

extern "C" bool audio9_active_runtime() {
    if (!audio8_active()) return false;
    static const bool enabled = [] {
        const char* mode = std::getenv("CRUISN_AUDIO_STAGE9");
        return mode && std::strcmp(mode,"vi")==0;
    }();
    return enabled;
}

extern "C" void audio9_register_event(uint8_t* rdram, recomp_context* ctx) {
    if (!audio9_active_runtime()) { ctx->r2=0; return; }
    const uint32_t event = (uint32_t)ctx->r4;
    const uint32_t queue = (uint32_t)ctx->r5;
    const uint32_t message = (uint32_t)ctx->r6;
    if (event >= g_audio9_regs.size()) {
        ++g_audio9_unhandled;
        printf("[AudioStage9 Register] ignored event=%u queue=%08X msg=%08X\n",event,queue,message);
        ctx->r2=0; return; // original function is void
    }
    Audio9Registration& reg = g_audio9_regs[event];
    // libultra permits replacing/removing a registration. Null queue removes.
    reg.queue=queue;
    reg.message=message;
    reg.present=queue!=0;
    ++g_audio9_registers;
    if (g_audio9_registers <= 40)
        printf("[AudioStage9 Register] event=%u queue=%08X msg=%08X configured=%d\n",
               event,queue,message,(int)audio8_queue_ok(rdram,queue));
    ctx->r2=0;
}

// Does not invent interrupts: caller must have observed real underlying event.
static void audio9_emit_observed(uint8_t* rdram, uint32_t event) {
    if (event>=g_audio9_regs.size()) return;
    const Audio9Registration& reg = g_audio9_regs[event];
    if (!reg.present || !audio8_queue_ok(rdram,reg.queue)) {
        ++g_audio9_unhandled;
        return;
    }
    recomp_context c{};
    c.r4 = (int32_t)reg.queue;
    c.r5 = (int32_t)reg.message;
    c.r6 = 0; // OS_MESG_NOBLOCK, drop if full
    audio8_queue_send(rdram,&c);
    if (c.r2 == 0) {
        ++g_audio9_delivered;
        if (g_audio9_delivered <= 12)
            printf("[AudioStage9 Deliver] event=%u queue=%08X msg=%08X\n",
                   event,reg.queue,reg.message);
    } else {
        ++g_audio9_dropped;
        if (g_audio9_dropped <= 6)
            printf("[AudioStage9 Drop] event=%u queue=%08X (full/invalid)\n",event,reg.queue);
    }
}

// This is called on the emulation thread, NEVER in the SDL timer callback.
// The timer callback merely increments an atomic tick counter.
static void audio9_pump_vi(uint8_t* rdram, uint64_t observed_host_ticks) {
    if (!audio9_active_runtime()) return;
    static bool initialized=false;
    static uint64_t last_ticks=0;
    ++g_audio9_pumps;
    if (!initialized) {
        last_ticks=observed_host_ticks;
        initialized=true;
    } else if (observed_host_ticks > last_ticks) {
        uint64_t delta=observed_host_ticks-last_ticks;
        last_ticks=observed_host_ticks;
        g_audio9_real_vi_ticks += delta;
        // The game loop may lag behind the SDL timer. Deliver once for the
        // observed transition, and coalesce missed ticks rather than burst.
        if (delta>1) g_audio9_coalesced += delta-1;
        audio9_emit_observed(rdram,7); // OS_EVENT_VI
    }
    if (g_audio9_pumps==1 || g_audio9_pumps%120==0) {
        printf("[AudioStage9 State] frame=%llu registrations=%llu ticks=%llu "
               "vi_delivered=%llu dropped=%llu unhandled=%llu coalesced=%llu "
               "vi_q=%08X sp_q=%08X dp_q=%08X synth=%08X\n",
               (unsigned long long)g_audio9_pumps,
               (unsigned long long)g_audio9_registers,
               (unsigned long long)g_audio9_real_vi_ticks,
               (unsigned long long)g_audio9_delivered,
               (unsigned long long)g_audio9_dropped,
               (unsigned long long)g_audio9_unhandled,
               (unsigned long long)g_audio9_coalesced,
               g_audio9_regs[7].queue,g_audio9_regs[4].queue,g_audio9_regs[9].queue,
               (uint32_t)MEM_W(0, E9_BIND_73F877CBA63CBFCCE07B));
        fflush(stdout);
    }
}
#else
extern "C" bool audio9_active_runtime() {return false;}
extern "C" void audio9_register_event(uint8_t*,recomp_context* ctx) {ctx->r2=0;}
static void audio9_pump_vi(uint8_t*,uint64_t) {}
#endif
