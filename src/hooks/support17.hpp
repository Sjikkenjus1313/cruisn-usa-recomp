#include "stage99z3_guards.hpp"
#include "stage99z2_synth.hpp"
#include "recomp.h"
#include "funcs.h"

#include <cstdio>
#include <cstdlib>
#include <cmath>
extern bool stage84_active;
extern bool stage85_rendering;
static unsigned stage87v4_depth=0,stage87v4_steps=0,stage87v4_calls=0;
extern "C" void stage87v4_begin_task(){
    if(stage87v4_depth!=0u || stage84_active || stage85_rendering){
        std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=stage87v4 reason=reset_while_active depth=%u steps=%u\n",stage87v4_depth,stage87v4_steps);std::fflush(stderr);std::abort();
    }
    stage87v4_steps=0;
}
extern "C" unsigned stage87v4_task_steps(){return stage87v4_steps;}

[[noreturn]] static void stage87v4_fail(uint32_t pc,uint32_t value){
    std::fprintf(stderr,"[Stage92B V4 GuardContext] unit=stage87v4 steps=%u depth=%u\n",stage87v4_steps,stage87v4_depth);std::fflush(stderr);
    std::fprintf(stderr,"[AudioStage87 Refuse] voice start pc=%08x word_or_target=%08x\n",pc,value);std::fflush(stderr);std::abort();
}
static void stage87v4_mem(uint8_t* rdram,uint32_t a,unsigned n,bool write){
    const uint32_t end=(uint32_t)MEM_W(0,0x801466dcu);
    bool stack=a>=0x8013c000u && a<=0x8013c900u-n;
    bool state=a>=0x80132600u && a<=0x80132900u-n;
    bool bss=a>=0x80149300u && a<=0x8014c000u-n;
    bool heap=end==0x803fe6a0u && a>=0x803bec00u && a<=end-n;
    bool ro=!write && a>=0x80100000u && a<=0x8013c860u-n;
    if(!n||(a&(n-1u))||!(stack||state||bss||heap||ro))stage87v4_fail(a,n|(write?0x100u:0));
}
static void stage87v4_exec(uint8_t*,recomp_context*,uint32_t);
static void stage87v4_indirect(uint8_t* rdram,recomp_context* ctx,uint32_t target){
    if(target>=0x80123f50u && target<0x80124040u && !(target&3u))stage87v4_exec(rdram,ctx,target);
    else if(target>=0x80105400u && target<0x80130000u && !(target&3u))LOOKUP_FUNC(target)(rdram,ctx);
    else stage87v4_fail(target,0);
}
static void stage87v4_exec(uint8_t* rdram,recomp_context* ctx,uint32_t entry){
    if(!stage84_active||!stage85_rendering||++stage87v4_depth>16u)stage87v4_fail(entry,0);
    struct Depth{~Depth(){--stage87v4_depth;}} depth;
    const uint32_t entry_ra=(uint32_t)ctx->r31;
    uint64_t hi=0,lo=0;int c1cs=0;uint32_t pc=entry;
    for(unsigned n=0;n<10000u;++n){if(++stage87v4_steps>2000000u){std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=stage87v4 reason=task_dispatch_limit pc=%08x steps=%u depth=%u\n",pc,stage87v4_steps,stage87v4_depth);std::fflush(stderr);stage87v4_fail(pc,0);}switch(pc){
#include "dispatch17.inc"
    default:stage87v4_fail(pc,0);}}
    stage87v4_fail(pc,0);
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
#include "../../audio8_hooks.h"
// CRUISN_AUDIO_STAGE9_EVENTS_V1
extern "C" bool audio9_active_runtime();
extern "C" void audio9_register_event(uint8_t*, recomp_context*);




#include "cleaneep.hpp"
extern "C" bool stage92b_armed();
                                                                       
extern "C" void stage99v_slot_write(unsigned,unsigned);
static uint64_t stage99v_read_mask=0;
extern "C" void stage99v_reset_reads(){stage99v_read_mask=0;}
extern "C" bool stage99v_reads_complete(){return stage99v_read_mask==UINT64_MAX;}
static void stage92b_eeprom_transfer(uint8_t* rdram,recomp_context* ctx,bool write){
    const uint32_t q=(uint32_t)ctx->r4, block=(uint32_t)ctx->r5, addr=(uint32_t)ctx->r6, len=(uint32_t)ctx->r7;
    const uint32_t phys=addr&0x1fffffffu;
    if(block>=64u || len%8u || len>512u-block*8u){ctx->r2=S32(-1);return;}
    if(!len){ctx->r2=0;return;}
    if(q!=0x801475f8u || !rdram || (addr>>29)!=4u || phys>=0x400000u || len>0x400000u-phys){
        std::fprintf(stderr,"[Stage92B Refuse] EEPROM transfer contract q=%08x block=%u addr=%08x bytes=%u\n",q,block,addr,len);std::fflush(stderr);std::abort();
    }
    static save99::Store save("stage99v/cruisn-us-v1.2.eep");
    if(write)stage99v_slot_write(block,len);
    save.transfer(block,len,rdram,phys,write);
    unsigned nz=0;for(unsigned i=0;i<len;++i)nz+=rdram[(phys+i)^3u]!=0;
    if(!write)for(unsigned b=block;b<block+len/8;++b)stage99v_read_mask|=uint64_t(1)<<b;
    std::printf("[Stage99V Payload] %s block=%u bytes=%u nonzero=%u\n",write?"write":"read",block,len,nz);std::fflush(stdout);
    ctx->r2=0;
    std::printf("[Stage92B V13 EEPROM] %s block=%u bytes=%u addr=%08x persistent=1\n",write?"write":"read",block,len,addr);std::fflush(stdout);
}
















































