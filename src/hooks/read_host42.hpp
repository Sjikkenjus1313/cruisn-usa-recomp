#include "stage99z3_guards.hpp"
#include "stage99z2_synth.hpp"
#include "recomp.h"
#include "funcs.h"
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
// CRUISN_AUDIO_STAGE19_TRACE_V1 -- observational diagnostics only
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
// No guest-memory writes, no injected events and no replacement audio.
static inline bool cusa19_enabled() {
    static bool enabled=[](){const char* s=std::getenv("CRUISN_AUDIO_STAGE19");
      return s && std::strcmp(s,"trace")==0;}();
    return enabled;
}
static inline void cusa19_entry(const char* name, unsigned& n, uint64_t a0,
                                uint64_t a1, uint64_t a2, uint64_t a3,
                                uint64_t ra) {
    if (!cusa19_enabled()) return;
    ++n;
    // Capture early calls and a sparse long-run heartbeat; bounded output.
    if (n<=24 || (n<=4096 && (n & (n-1))==0)) {
        std::printf("[AudioStage19 Entry] func=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X guest_ra=%08X\n",
            name,n,(unsigned)a0,(unsigned)a1,(unsigned)a2,(unsigned)a3,(unsigned)ra);
        std::fflush(stdout);
    }
}
// CRUISN_AUDIO_STAGE13_ROM_READER_V1
#include "audio8_hooks.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>

// Only intercept reads when the user explicitly requests Stage 13, and
// Stage 8's cooperative runtime is active. Never intercept graphics DMA.
static bool audio13_read_enabled() {
    const char* s=std::getenv("CRUISN_AUDIO_STAGE13");
    return audio8_active() && s && std::strcmp(s,"rom-banks")==0;
}
static uint32_t audio13_sync_rom_read(uint8_t* rdram, uint32_t off, uint32_t dst, uint32_t len) {
    // CRUISN_AUDIO_STAGE45_ATOMIC_ROM_READER_V1: stage fully, then commit once.
    // The exact Stage13 activation condition and original reader remain unchanged.
    static unsigned count=0;
    if (!len || len>0x00100000u || off>=0x00800000u || len>0x00800000u-off ||
        dst<0x80000000u || dst>=0x80800000u || len>0x80800000u-dst) {
        printf("[AudioStage13 ROM] REFUSED off=%08X dst=%08X len=%08X\n",off,dst,len);
        return 0;
    }
    std::FILE* f=std::fopen("cruisn.z64","rb");
    if (!f) {printf("[AudioStage13 ROM] fopen cruisn.z64 failed\n");return 0;}
    if (std::fseek(f,(long)off,SEEK_SET)!=0) {std::fclose(f);return 0;}
    // At most 1 MiB: never write guest bytes until the entire ROM read succeeds.
    // Host heap allocation avoids a 1 MiB native thread stack allocation.
    unsigned char* staged=(unsigned char*)std::malloc((size_t)len);
    if (!staged) {std::fclose(f);printf("[AudioStage45 ROM] staging allocation failed len=%u\n",len);return 0;}
    const size_t got=std::fread(staged,1,(size_t)len,f);
    const int close_result=std::fclose(f);
    if (got!=(size_t)len || close_result!=0) {
        std::free(staged);
        printf("[AudioStage13 ROM] short read off=%08X copied=%u expected=%u\n",off,(unsigned)got,len);
        return 0;
    }
    // Bounds and file bytes are verified. Preserve the original MEM_B layout.
    for (uint32_t i=0;i<len;++i) MEM_B((int32_t)i,(int32_t)dst)=staged[i];
    std::free(staged);
    ++count;
    if (count<=24 || count%100==0)
        printf("[AudioStage13 ROM] read=%u off=%08X dst=%08X len=%u\n",count,off,dst,len);
    return len;
}



















































