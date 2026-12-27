#include "stage99z3_guards.hpp"
#include "recomp.h"
#include "funcs.h"
                                                                    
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
                                                                  
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
                                                                       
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
                                                                           
    if (n<=24 || (n<=4096 && (n & (n-1))==0)) {
        std::printf("[AudioStage19 Entry] func=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X guest_ra=%08X\n",
            name,n,(unsigned)a0,(unsigned)a1,(unsigned)a2,(unsigned)a3,(unsigned)ra);
        std::fflush(stdout);
    }
}

























static void stage81_require(bool ok,const char* msg) {
    if(!ok){std::fprintf(stderr,"[AudioStage81 Refuse] %s\n",msg);std::fflush(stderr);std::abort();}
}
static unsigned stage81_locks=0,stage81_unlocks=0,stage81_payloads=0;








[[noreturn]] static void stage83_fail(uint32_t pc,uint32_t op){std::fprintf(stderr,"[AudioStage83 Refuse] tick pc=%08x word=%08x\n",pc,op);std::fflush(stderr);std::abort();}
static void stage83_mem(uint8_t* rdram,uint32_t a,unsigned n,bool write){
    bool stack=a>=0x8013c000u && a<=0x8013c900u-n;
    bool state=a>=0x80132600u && a<=0x80132900u-n;
    bool bss=a>=0x80149300u && a<=0x8014c000u-n;
    bool heap=a>=0x803bec00u && a<=0x803fe6a0u-n;
    if ((a&(n-1)) || !(stack||state||bss||heap)) stage83_fail(a,n|(write?0x100:0));
}






















