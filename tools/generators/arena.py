# SPDX-License-Identifier: GPL-2.0-or-later
def heap(entry,control,base,limit):
 size=limit-base
 if not (control%4==0 and control<base<limit and size%16==0):raise ValueError('heap contract')
 cold=r'''
if (audio11_mode()==2 && audio11_partial_original_bootstrap(rdram,ctx)) return;
printf("[Seg0] Fast-initializing audio heap (0x@CTL@ -> 0x@BASE@)...\n");
fflush(stdout);
ctx->r4=int32_t(GUEST_U_47-16);
ctx->r5=int32_t(0x@BASE@u);
ctx->r6=int32_t(@SIZE@);
func_@CALL@(rdram,ctx);
MEM_W(0,GUEST_VALUE_47)=int32_t(0x@BASE@u);
printf("[Seg0] Completed seg0_func_@SEG@!\n");
fflush(stdout);
'''
 init=r'''
const char *option=std::getenv("CRUISN_AUDIO_STAGE31");
if (option && !std::strcmp(option,"recover-entries")) {
    const char *again=std::getenv("CRUISN_AUDIO_STAGE31");
    if(!again || std::strcmp(again,"recover-entries")) return;
    ctx->r3=ADD32(0,16);
    ctx->r14=ctx->r5&15;
    ctx->r2=ADD32(ctx->r3,-ctx->r14);
    ctx->r15=ADD32(ctx->r5,ctx->r2);
    if(ctx->r3==ctx->r2) {
        MEM_W(0,ctx->r4)=ctx->r5;
    } else {
        MEM_W(0,ctx->r4)=ctx->r15;
    }
    ctx->r24=MEM_W(0,ctx->r4);
    MEM_W(8,ctx->r4)=ctx->r6;
    MEM_W(12,ctx->r4)=0;
    MEM_W(4,ctx->r4)=ctx->r24;
    return;
}
if (audio11_mode() && uint32_t(ctx->r4)==GUEST_U_47-16 &&
    uint32_t(ctx->r5)==0x@BASE@u && uint32_t(ctx->r6)==@SIZE@u) {
    MEM_W(0,ctx->r4)=ctx->r5;
    MEM_W(4,ctx->r4)=ctx->r5;
    MEM_W(8,ctx->r4)=ctx->r6;
    MEM_W(12,ctx->r4)=0;
    printf("[AudioStage11 ArenaInit] heap=%08X base=%08X capacity=%08X\n",
           uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6));
    fflush(stdout);
}
'''
 def render(s):
  for k,v in dict(CTL=f'{control:08X}',BASE=f'{base:08X}',CALL=entry[13],SEG=entry[6],SIZE=str(size)).items():
   s=s.replace('@'+k+'@',v)
  return s
 return {'host6.inc':render(cold),'host13.inc':render(init)}
