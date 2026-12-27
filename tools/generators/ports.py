# SPDX-License-Identifier: GPL-2.0-or-later
"""Host adapters. Configuration consists of prepared identifiers and local ROM metadata."""
def adapters(entry,slot):
 out={}
 def headers(names):return '\n'.join('#include "'+x+'.inc"' for x in names)
 out['startup.hpp']=headers(['entry6','segment47'])
 out['audio47.inc']='\n'.join(f'{fn}(rdram);' for fn in ('cusa27_shadow_boot','cusa28_rehearse_reader','cusa29_run_replay'))
 out['audio.hpp']=headers(['entry%d'%n for n in range(7,15)])+r'''
bool stage84_active{};
unsigned stage84_events{};
[[noreturn]] static void stage84_fail(uint32_t address,uint32_t instruction) {
    std::fprintf(stderr,"[AudioStage84 Refuse] pc=%08x word=%08x\n",address,instruction);
    std::fflush(stderr);
    std::abort();
}
'''
 out['host42.inc']=headers(['leaf43'])
 out['host43.inc']=r'''
#define STORE33(action) if (uint32_t(ctx->r15) >= GUEST_U_0 && uint32_t(ctx->r15) < GUEST_U_0+(8u<<20)-43) action
#define STORE40(action) if (uint32_t(ctx->r10) >= GUEST_U_0 && uint32_t(ctx->r10) < GUEST_U_0+(8u<<20)-47) action
#include "leaf44.inc"
#undef STORE40
#undef STORE33
'''
 out['host7.inc']=r'''
if(audio11_mode()==2) {
    const auto src=uint32_t(ctx->r4);
    if(src<GUEST_U_0 || src>GUEST_U_0+(8u<<20)-64) {
        printf("[AudioStage12 STOP] Invalid config ptr %08X\n",src);
        return;
    }
    const uint32_t flags=MEM_W(0,src);
    for(int i=0;i<14;++i) {
        if(flags & (1u<<i)) MEM_W(0,GUEST_U_36+4u*unsigned(i))=MEM_W(4u*unsigned(i+1),src);
    }
    ctx->r2=int32_t(flags);
    printf("[AudioStage12 Config] mask=%08X p0=%08X p1=%08X p6=%08X p8=%08X\n",
        flags,uint32_t(MEM_W(0,GUEST_U_36)),uint32_t(MEM_W(0,GUEST_U_37)),
        uint32_t(MEM_W(0,GUEST_U_38)),uint32_t(MEM_W(0,GUEST_U_39)));
}
'''
 out['host8.inc']='''
const auto option=std::getenv("CRUISN_AUDIO_STAGE14");
if(audio11_mode()==2 && option && !std::strcmp(option,"asset-payload")) {
    ctx->r14=MEM_W(@DISP@,GUEST_U_32);
    @CONTINUE@(rdram,ctx);
}
'''.replace('@DISP@',str(entry['disp'])).replace('@CONTINUE@',entry['resume'])
 out['host9.inc']=r'''
if(audio11_mode()==2) {
    MEM_W(0,GUEST_U_51)=ctx->r4;
    printf("[AudioStage12 Callback] slot=@SLOT@ func=%08X\n",uint32_t(ctx->r4));
}
'''.replace('@SLOT@',f'{slot:08X}')
 for n in (10,11):
  label=entry[n]
  out[f'host{n}.inc']=f'''

cusa23_entry({n-6},"{label}-stub",uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
const auto mode=cusa25_mode();
cusa25_entry({n-9},"{label}",mode,uint32_t(ctx->r4),uint32_t(ctx->r5));
if(mode==2) {{
'''
 out['host14.inc']='''
MEM_B(0,ctx->r5)=1;
MEM_W(0,ctx->r6)=(5<<16)|4;
MEM_W(4,ctx->r6)=0;
MEM_W(8,ctx->r6)=0;
MEM_W(12,ctx->r6)=0;
ctx->r2=0;
'''
 out['host39.inc']=r'''
const auto site=uint32_t(GUEST_U_9);
const auto stack=uint32_t(ctx->r29);
if(!yc3_stack(stack) || !yc3_words(MEM_W(0,site),MEM_W(4,site),MEM_W(8,site),MEM_W(12,site))) {
    std::fprintf(stderr,"[Stage99YC3 Refuse] pc=%08x sp=%08x\n",site,stack);
    stage84_fail(site,0xbad);
}
if(stage84_active) { stage84_mem(rdram,stack,4,true); stage84_mem(rdram,stack+4,4,true); }
MEM_W(0,ctx->r29)=ctx->r4;
MEM_W(4,ctx->r29)=ctx->r5;
static unsigned n;
if(++n<=16 || n%256==0) {
    std::printf("[Stage99YC3 FunctionReturn] pc=%08x sp=%08x n=%u\n",site,stack,n);
    std::fflush(stdout);
}
'''
 out['system.hpp']=r'''
void cop0_status_write(recomp_context *cpu, gpr) {
    cpu->f_odd=&cpu->f0.u32h;
}
void switch_error(const char *label, uint32_t site, uint32_t table) {
    printf("[Runtime] switch_error in %s at vram 0x%08X (jtbl 0x%08X)\n",
           label ? label : "unknown",site,table);
    fflush(stdout);
}
void do_break(uint32_t site) {
    printf("[Runtime] do_break hit at vram 0x%08X\n",site);
    fflush(stdout);
}
void pause_self(uint8_t *memory) {
    audio8_pause(memory);
}
}
'''
 return out
