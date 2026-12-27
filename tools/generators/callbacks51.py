# SPDX-License-Identifier: GPL-2.0-or-later
import struct
from events51 import render,require,body,signed
def overlay(raw,v):
 # Resolve from the menu overlay mapping and validate the leaf before emitting the host gate.
 start=0x5ea10
 offset=45080
 pc=v[2]+offset
 words=struct.unpack_from('>5I',raw,start+offset)
 a,b,c,ret,pad=words
 require(v[2]<=pc< v[3]-20 and a>>16==0x240e and b>>16==0x3c01 and c>>16==0xac2e)
 require(ret==(31<<21|8) and pad==0 and raw.count(struct.pack('>5I',*words))==1)
 page=(b&65535)<<16
 store=page+signed(c)
 require(v[3]<store<v[4] and store%4==0 and signed(a)==10)
 test=' ||\n       '.join(f'uint32_t(MEM_W({i*4},pc))!={x}u'for i,x in enumerate(words))
 return render(r'''
extern volatile uint32_t g_active_overlay_seg;
static constexpr bool yc7_target(uint32_t candidate,uint32_t segment) {
    return candidate==@PC@u && segment==3;
}
static void stage99yc7_end_callback(uint8_t *rdram,recomp_context *ctx) {
    constexpr uint32_t pc=@PC@u;
    if (!yc7_target(pc,g_active_overlay_seg) || stage84_active || @TEST@) {
        std::fprintf(stderr,"[Stage99YC7 Refuse] callback ROM/overlay context mismatch overlay=%u\n",unsigned(g_active_overlay_seg));
        std::fflush(stderr);
        std::abort();
    }
    const uint32_t prior=MEM_W(0,@FIELD@u);
    ctx->r14=ADD32(0,@PHASE@);
    ctx->r1=S32(@PAGE@u);
    MEM_W(@DISP@,ctx->r1)=ctx->r14;
    std::printf("[Stage99YC7 CallbackReturn] pc=@LABEL@ overlay=3 phase=%u->%u\n",
                prior,unsigned(MEM_W(0,@FIELD@u)));
    std::fflush(stdout);
}
#include "stage99z6a1_leaves.hpp"
''',PC=pc,TEST=test,FIELD=store,PHASE=signed(a),DISP=signed(c),PAGE=page,LABEL='%08x'%pc)
def single(slot,v,layout):
 gated=slot==15
 span=f'''const uint32_t stack=ctx->r29;
    if(stack<GUEST_U_45 || stack>{layout[186]}u) stage84_fail(stack,{v[slot]&65535}u);'''if gated else ''
 return render(r'''
static void stage92b_callback_@NAME@(uint8_t *rdram,recomp_context *ctx) {
    if(!stage84_active || uint32_t(ctx->r25)!=GUEST_U_@SLOT@)
        stage84_fail(GUEST_U_@SLOT@,0xbad);
    @SPAN@
    stage84_mem(rdram,uint32_t(ctx->r29),4,true);
    MEM_W(0,ctx->r29)=ctx->r4;
    static unsigned calls;
    if(++calls<=8 || calls%256==0) {
        std::printf("[Stage92B V13 @TYPE@CallbackReturn] entry=@LABEL@ n=%u arg=%08x\n",calls,uint32_t(ctx->r4));
        std::fflush(stdout);
    }
}
''',NAME='f400'if gated else 'e0e4',SLOT=slot,SPAN=span,TYPE='Race'if gated else '',LABEL='%08x'%v[slot])
def callbacks(v,raw,layout):
 s='#include "bindings49.h"\n'+single(13,v,layout)
 tag=v[12]&65535
 s+=body('stage92b_df04_body',12,36,tag)
 s+=render(r'''
static void stage92b_df04(uint8_t *rdram,recomp_context *ctx) {
    const uint32_t track=ctx->r4, pool=MEM_W(0,GUEST_U_41), stack=ctx->r29;
    if(!stage84_active || uint32_t(ctx->r25)!=GUEST_U_12 || pool!=@POOL@u ||
       track<pool || track-pool>=34u*80 || (track-pool)%80)
        stage84_fail(track,@TAG@u);
    const uint32_t stream=MEM_W(52,track);
    stage84_mem(rdram,stream,1,false);
    static unsigned calls;
    const unsigned visit=++calls;
    if(visit<=16 || visit%256==0) {
        std::printf("[Stage92B V13 TrackEnter] n=%u track=%08x stream=%08x\n",visit,track,stream);
        std::fflush(stdout);
    }
    stage92b_df04_body(rdram,ctx);
    if(uint32_t(ctx->r29)!=stack) stage84_fail(stack,@TAG@u);
    if(visit<=16 || visit%256==0) {
        std::printf("[Stage92B V13 TrackReturn] n=%u stream=%08x stack=PASS\n",visit,uint32_t(MEM_W(52,track)));
        std::fflush(stdout);
    }
}
''',TAG=tag,POOL=layout[192])
 s+=single(15,v,layout)
 s+=r'''
#include "callback.hpp"
static void stage99yb2_callback_fa6c(uint8_t *rdram,recomp_context *ctx) {
    const uint32_t pc=GUEST_U_16, stack=ctx->r29, track=ctx->r4;
    const uint32_t pool=MEM_W(0,GUEST_U_41), active=MEM_W(0,GUEST_U_52);
    if (!yb2_context(stage84_active,uint32_t(ctx->r25),stack,pool,track,active)) {
        std::fprintf(stderr,"[Stage99YB2 Refuse] context sp=%08x track=%08x base=%08x current=%08x\n",
                     stack,track,pool,active);
        stage84_fail(pc,0xbad);
    }
    stage84_mem(rdram,pc,4,false);
    stage84_mem(rdram,pc+4,4,false);
    const uint32_t branch=MEM_W(0,pc), slot=MEM_W(4,pc);
    const int action=yb2_kind(branch,slot);
    if(action<0) stage84_fail(pc,branch);
    if(action==1) {
        stage84_mem(rdram,stack,4,true);
        MEM_W(0,ctx->r29)=ctx->r4;
    }
    static unsigned n;
    if(++n<=16 || n%256==0) {
        std::printf("[Stage99YB2 CallbackReturn] pc=%08x words=%08x,%08x track=%08x n=%u\n",pc,branch,slot,track,n);
        std::fflush(stdout);
    }
}
#include "guard.hpp"
#include "entry39.inc"
'''
 return s+overlay(raw,v)

