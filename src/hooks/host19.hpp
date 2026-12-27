#include "vm19_3.inc"
#include "vm19_26.inc"
#include "vm19_27.inc"
#include "vm19_28.inc"
#include "vm19_30.inc"
#include "vm19_31.inc"
#include "vm19_32.inc"
#include "vm19_33.inc"
#include "vm19_34.inc"
#include "vm19_35.inc"
#include "stage99z3_guards.hpp"
#include "stage99z2_synth.hpp"
#include "recomp.h"
#include "funcs.h"

#include <cstdio>
#include <cstdlib>
static void stage73_check(uint8_t* rdram, uint32_t a, unsigned n) {
    const uint32_t cursor=(uint32_t)MEM_W(0,0x801466DCu);
    const bool stack=(a>=0x8013C000u && a<=0x8013C900u-n);
    const bool heap=(cursor>=0x803BEC00u && cursor<=0x80400000u && a>=0x803BEC00u && a<=cursor && n<=cursor-a);
    if ((a&(n-1)) || !(stack||heap)) {
        std::fprintf(stderr,"[AudioStage73 Refuse] helper memory bounds a=%08x bytes=%u cursor=%08x\n",a,n,cursor);std::fflush(stderr);std::abort();
    }
}
static void stage73_nested(uint8_t* rdram, recomp_context* ctx) {
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,0), 4); MEM_W(0,ctx->r4) = 0;
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,4), 4); MEM_W(4,ctx->r4) = ctx->r5;
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,8), 4); MEM_W(8,ctx->r4) = ctx->r6;
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,12), 2); MEM_H(12,ctx->r4) = 0;
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,14), 2); MEM_H(14,ctx->r4) = 0;
    stage73_check(rdram, (uint32_t)ADD32(ctx->r4,16), 4); MEM_W(16,ctx->r4) = ctx->r7;
    return;
}



[[noreturn]] static void stage74_fail(uint32_t pc,uint32_t op) { std::fprintf(stderr,"[AudioStage74 Refuse] unsupported path pc=%08x word=%08x\n",pc,op);std::fflush(stderr);std::abort(); }
static void stage74_mem(uint8_t* rdram,uint32_t a,unsigned n,bool write) {
    const uint32_t cursor=(uint32_t)MEM_W(0,0x801466DCu);
    const bool stack=a>=0x8013C000u && a<=0x8013C900u-n;
    const bool heap=cursor>=0x803BEC00u && cursor<=0x80400000u && a>=0x803BEC00u && a<=cursor && n<=cursor-a;
    const bool cb=a>=0x801493B0u && a<=0x801493C0u-n && (!write || a+n<=0x801493BCu);
    const bool ro=!write && a>=0x80100000u && a<=0x8013C860u-n;
    if ((a&(n-1)) || !(stack||heap||cb||ro)) {std::fprintf(stderr,"[AudioStage74 Refuse] memory a=%08x bytes=%u write=%d cursor=%08x\n",a,n,(int)write,cursor);std::abort();}
}
static void stage74_callback(uint8_t* rdram,recomp_context* ctx) {
uint32_t pc=0x80105fe0u;  for(unsigned step=0;step<256;++step) { switch(pc) {
LOCAL_19_3_0
LOCAL_19_3_1
LOCAL_19_3_2
LOCAL_19_3_3
LOCAL_19_3_4
LOCAL_19_3_5
LOCAL_19_3_6
LOCAL_19_3_7
LOCAL_19_3_8
LOCAL_19_3_9
LOCAL_19_3_10
LOCAL_19_3_11
LOCAL_19_3_12
default: stage74_fail(pc,0); }}
stage74_fail(pc,0);
}







































