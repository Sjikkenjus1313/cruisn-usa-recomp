# SPDX-License-Identifier: GPL-2.0-or-later
"""Emit the two host dispatch loops with their own budgets and entry contracts."""
def render(source,**values):
 for key,value in values.items():source=source.replace('@'+key+'@',str(value))
 if '@' in source:raise ValueError('missing field')
 return source
def limits(prefix,tag,detail,decl=''):
 return render(r'''
static unsigned @P@_depth, @DECL@@P@_steps;
extern "C" void @P@_begin_task() {
    if (@P@_depth || stage84_active || stage85_rendering) {
        std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=@P@ reason=reset_while_active depth=%u steps=%u\n",
                     @P@_depth,@P@_steps);
        std::fflush(stderr);
        std::abort();
    }
    @P@_steps=0;
}
extern "C" unsigned @P@_task_steps() { return @P@_steps; }
[[noreturn]] static void @P@_fail(uint32_t at,uint32_t reason) {
    std::fprintf(stderr,"[Stage92B V4 GuardContext] unit=@P@ steps=%u depth=%u\n",
                 @P@_steps,@P@_depth);
    std::fflush(stderr);
    std::fprintf(stderr,"[AudioStage@TAG@ Refuse] @DETAIL@pc=%08x word_or_target=%08x\n",at,reason);
    std::fflush(stderr);
    std::abort();
}
static void @P@_exec(uint8_t*,recomp_context*,uint32_t);
''',P=prefix,TAG=tag,DETAIL=detail,DECL=decl)
def engine(helper):
 p='stage87v6' if helper else 'stage85'
 gate='!stage84_active || !stage85_rendering' if helper else '!stage85_rendering || !stage84_active'
 tail='''
    switch (target) {
#include "selectors47.inc"
        LOOKUP_FUNC(target)(rdram,ctx);
        return;
    default:stage87v6_fail(target,0);
    }
''' if helper else '''
    if (target>=GUEST_U_10 && target<GUEST_U_32 && target%4==0) {
        LOOKUP_FUNC(target)(rdram,ctx);
    } else stage85_fail(target,0);
'''
 trace='' if helper else r'''
    if (++stage85_filters<=24) {
        std::printf("[AudioStage85 Filter] entry=%08x a0=%08x a1=%08x a2=%08x a3=%08x\n",
                    entry,uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
        std::fflush(stdout);
    }
'''
 return render(r'''
static void @P@_indirect(uint8_t *rdram,recomp_context *ctx,uint32_t target) {
    if (target>=GUEST_U_@LOW@ && target<GUEST_U_@HIGH@ && target%4==0) {
        @P@_exec(rdram,ctx,target);
        return;
    }
@TAIL@
}
static void @P@_exec(uint8_t *rdram,recomp_context *ctx,uint32_t entry) {
    if (@GATE@ || ++@P@_depth>@DEPTH@u) @P@_fail(entry,0);
    struct Frame { ~Frame(){ --@P@_depth; } } frame;
    const uint32_t entry_ra=ctx->r31;
    uint64_t hi{},lo{};
    int c1cs{};
    uint32_t pc=entry;
@TRACE@
    for(unsigned remaining=@TICKS@u;remaining;--remaining) {
        if (++@P@_steps>2000000u) {
            std::fprintf(stderr,"[Stage92B V4 BudgetRefuse] unit=@P@ reason=task_dispatch_limit pc=%08x steps=%u depth=%u\n",
                         pc,@P@_steps,@P@_depth);
            std::fflush(stderr);
            @P@_fail(pc,0);
        }
        switch(pc) {
#include "dispatch@ID@.inc"
        default: @P@_fail(pc,0);
        }
    }
    @P@_fail(pc,0);
}
''',P=p,LOW=30 if helper else 19,HIGH=32 if helper else 29,TAIL=tail,GATE=gate,
 DEPTH=16 if helper else 32,TRACE=trace,TICKS=20000 if helper else 100000,ID=33 if helper else 21)
def dispatch(values,rows):
 helper=render(r'''
static unsigned stage87v6_calls;
static void stage87v6_entry(uint8_t *rdram,recomp_context *ctx) {
    const uint32_t stack=ctx->r29;
    const unsigned sequence=++stage87v6_calls;
    if(sequence<=32) {
        std::printf("[AudioStage87V6 HelperEnter] n=%u pc=@PC@ ra=%08x a0=%08x a1=%08x a2=%08x a3=%08x\n",
                    sequence,uint32_t(ctx->r31),uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
        std::fflush(stdout);
    }
    stage87v6_exec(rdram,ctx,GUEST_U_31);
    if (stack!=uint32_t(ctx->r29)) stage87v6_fail(GUEST_U_31,stack);
    if(sequence<=32) {
        std::printf("[AudioStage87V6 HelperReturn] n=%u v0=%08x v1=%08x stack=PASS\n",
                    sequence,uint32_t(ctx->r2),uint32_t(ctx->r3));
        std::fflush(stdout);
    }
}
''',PC='%08x'%values[31])
 if len(rows)!=1316:raise ValueError('binding count')
 pc,name=rows[995]
 if name!=b'func_'+pc:raise ValueError('lookup identifier')
 lookup=render(r'''
static void unhandled_indirect_call(uint8_t*,recomp_context* cpu) {
    if (stage84_active) stage84_fail(uint32_t(cpu->r25),0xbad);
}
#include "entry42.inc"
#include "entry43.inc"
recomp_func_t *get_function(int32_t vram) {
    uint32_t addr=static_cast<uint32_t>(vram);
    if(stage85_rendering && stage84_active && addr==GUEST_U_31) return stage87v6_entry;
    if(stage85_rendering) {
        switch(addr) { CALLBACKS47 default: break; }
    }
    using Index=std::unordered_map<uint32_t,recomp_func_t*>;
    static const Index table = {
#include "lookup0.inc"
    };
    if(yc7_target(addr,g_active_overlay_seg)) return stage99yc7_end_callback;
    if(g_active_overlay_seg==2 && addr>=GUEST_U_2 && addr<GUEST_U_3) {
        static const Index seg2_table = {
#include "lookup996.inc"
        };
        auto slot=seg2_table.find(addr);
        if(slot!=seg2_table.end()) return slot->second;
    }
    auto slot=table.find(addr);
    if(slot!=table.end()) return slot->second;
    static int log_count=0;
    if(log_count++<30) {
        if(uint32_t(vram)==0x@PC@u) return @FN@;
        if(addr==GUEST_U_5 || addr==GUEST_U_6) return unhandled_indirect_call;
        printf("[LookupMiss] Unmapped target VRAM: 0x%08X\n",addr);
        fflush(stdout);
    }
    return unhandled_indirect_call;
}
extern "C" {
gpr cop0_status_read(recomp_context*) { return 0; }
''',PC=pc.decode(),FN=name.decode())
 return {'filter.hpp':engine(False)+'#include "filters48.inc"\n'+limits('stage87v6',87,'helper '),
 'scheduler.hpp':engine(True)+helper,'errors.hpp':lookup}


