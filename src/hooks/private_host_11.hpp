extern "C" bool diagnostics20();
#include "stage99z3_guards.hpp"
#include "recomp.h"
#include "funcs.h"
                                                                      
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static int cusa25_mode() {
    const char* s = std::getenv("CRUISN_AUDIO_STAGE25");
    if (!s) return 0;
    if (std::strcmp(s, "trace") == 0) return 1;
    if (std::strcmp(s, "recover") == 0) return 2;
    return 0;
}
static void cusa25_entry(unsigned id, const char* name, int mode,
                         std::uint32_t a0, std::uint32_t a1) {
    if (mode == 0 || id >= 3) return;
    static std::uint32_t calls[3] = {};
    std::uint32_t n = ++calls[id];
    if (n <= 16 || (n <= 32768 && (n & (n - 1)) == 0)) {
        std::printf("[AudioStage25] entry=%s n=%u mode=%s a0=%08X a1=%08X\n",
                    name, n, mode == 2 ? "recover" : "trace", a0, a1);
        std::fflush(stdout);
    }
}
                                                                   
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






































#include <cstdio>
#include <cstdlib>
extern bool stage84_active;
static unsigned stage87v2_alloc_calls=0;
static void stage87v2_mem(uint8_t* rdram,uint32_t a,unsigned n,bool write){
    const uint32_t end=(uint32_t)MEM_W(0,0x801466dcu);
    bool stack=a>=0x8013c000u && a<=0x8013c900u-n;
    bool heap=end==0x803fe6a0u && a>=0x803bec00u && a<=end-n;
    bool bss=a>=0x80149300u && a<=0x8014c000u-n;
    bool ro=!write && a>=0x80100000u && a<=0x8013c860u-n;
    if((a&(n-1)) || !(stack||heap||bss||ro)){std::fprintf(stderr,"[AudioStage87 Refuse] voice prefix memory %08x n=%u write=%u\n",a,n,unsigned(write));std::abort();}
}















