#include "stage99z3_guards.hpp"
#include "recomp.h"
#include "funcs.h"

#include <cstdio>
#include <cstdlib>
#include <cmath>
extern bool stage84_active;
extern bool stage85_rendering;
static unsigned stage87v3_depth=0,stage87v3_steps=0,stage87v3_calls=0;
extern "C" void stage87v3_begin_task(){
    if(stage87v3_depth!=0u || stage84_active || stage85_rendering){
        std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=stage87v3 reason=reset_while_active depth=%u steps=%u\n",stage87v3_depth,stage87v3_steps);std::fflush(stderr);std::abort();
    }
    stage87v3_steps=0;
}
extern "C" unsigned stage87v3_task_steps(){return stage87v3_steps;}

[[noreturn]] static void stage87v3_fail(uint32_t pc,uint32_t value){
    std::fprintf(stderr,"[Stage92B V4 GuardContext] unit=stage87v3 steps=%u depth=%u\n",stage87v3_steps,stage87v3_depth);std::fflush(stderr);
    std::fprintf(stderr,"[AudioStage87 Refuse] voice control pc=%08x word_or_target=%08x\n",pc,value);std::fflush(stderr);std::abort();
}
static void stage87v3_mem(uint8_t* rdram,uint32_t a,unsigned n,bool write){
    const uint32_t end=(uint32_t)MEM_W(0,0x801466dcu);
    bool stack=a>=0x8013c000u && a<=0x8013c900u-n;
    bool state=a>=0x80132600u && a<=0x80132900u-n;
    bool bss=a>=0x80149300u && a<=0x8014c000u-n;
    bool heap=end==0x803fe6a0u && a>=0x803bec00u && a<=end-n;
    bool ro=!write && a>=0x80100000u && a<=0x8013c860u-n;
    if(!n||(a&(n-1u))||!(stack||state||bss||heap||ro))stage87v3_fail(a,n|(write?0x100u:0));
}
static void stage87v3_exec(uint8_t*,recomp_context*,uint32_t);
static void stage87v3_indirect(uint8_t* rdram,recomp_context* ctx,uint32_t target){
    if(target>=0x80124040u && target<0x80124340u && !(target&3u))stage87v3_exec(rdram,ctx,target);
    else if(target>=0x80105400u && target<0x80130000u && !(target&3u))LOOKUP_FUNC(target)(rdram,ctx);
    else stage87v3_fail(target,0);
}
static void stage87v3_exec(uint8_t* rdram,recomp_context* ctx,uint32_t entry){
    if(!stage84_active||!stage85_rendering||++stage87v3_depth>16u)stage87v3_fail(entry,0);
    struct Depth{~Depth(){--stage87v3_depth;}} depth;
    const uint32_t entry_ra=(uint32_t)ctx->r31;
    uint64_t hi=0,lo=0;int c1cs=0;uint32_t pc=entry;
    for(unsigned n=0;n<10000u;++n){if(++stage87v3_steps>2000000u){std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=stage87v3 reason=task_dispatch_limit pc=%08x steps=%u depth=%u\n",pc,stage87v3_steps,stage87v3_depth);std::fflush(stderr);stage87v3_fail(pc,0);}switch(pc){
#include "dispatch18.inc"
    default:stage87v3_fail(pc,0);}}
    stage87v3_fail(pc,0);
}




















































