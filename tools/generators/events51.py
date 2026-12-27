# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate private host integration from the pinned layout and local cartridge."""
import re,struct
from engine51 import render,limits
def require(ok):
 if not ok:raise ValueError('audio preparation evidence')
def signed(q):return (q&65535)-2*(q&32768)
def continuation(raw,rows):
 key,fn=rows[589]
 pc=int(key,16)
 require(fn==b'func_'+key)
 offset=pc-int.from_bytes(raw[8:12],'big')-24
 require(0<offset<0x3c860 and offset%4==0)
 w=struct.unpack_from('>6I',raw,4096+offset)
 code=[]
 for step,(reg,op,val) in enumerate(((14,35,14),(15,35,15),(1,43,14))):
  hi,lo=w[step*2:step*2+2]
  require(hi>>16==0x3c00+reg and lo>>16==(op<<10|reg<<5|val))
  target='ctx->r%d'%reg
  imm=signed(lo)
  code.append(f'{target}=S32({(hi&65535)<<16}u);')
  code.append(f'stage84_mem(rdram,uint32_t(ADD32({target},{imm})),4,{"true" if op==43 else "false"});')
  mem=f'MEM_W({imm},{target})'
  code.append(f'ctx->r{val}=gpr({mem});'if op==35 else f'{mem}=ctx->r{val};')
 code.append(fn.decode()+'(rdram,ctx);')
 return '\n'.join(code),offset,key.decode()
def body(name,slot,inc,fail):
 return render('''
static void @NAME@(uint8_t *rdram,recomp_context *ctx) {
    uint32_t pc=GUEST_U_@SLOT@;
    for(unsigned tick=0;tick<128;++tick) {
        switch(pc) {
#include "dispatch@INC@.inc"
        default:stage84_fail(pc,@FAIL@);
        }
    }
    stage84_fail(pc,@FAIL@);
}
''',NAME=name,SLOT=slot,INC=inc,FAIL=fail)
def events(v,rows,raw,layout):
 code,tag,pc=continuation(raw,rows)
 start=layout[179]
 end=layout[183]-16
 require(layout[182]<start<layout[178]<end and layout[183]==v[0]+(4<<20)-6496)
 result='#include "bindings49.h"\n'+body('stage84_event_body',14,17,0)
 for following in (False,True):
  counter='stage84_v2_next_calls'if following else 'stage84_events'
  failure=tag if following else (v[14]&65535)
  if following:result+='static unsigned stage84_v2_next_calls;\n'
  check_stream='stage84_mem(rdram,stream,1,false);' if following else f'if(stream<{start}u || stream>={end}u) stage84_fail(stream,{failure}u);'
  result+=render(r'''
static void @FUNCTION@(uint8_t *rdram,recomp_context *ctx) {
    const uint32_t track=ctx->r4;
    const uint32_t pool=MEM_W(0,GUEST_U_41);
    @EARLY@
    if(!stage84_active || pool!=@POOL@u || track<pool || track-pool>=34u*80 || (track-pool)%80)
        stage84_fail(track,@ERROR@u);
    const uint32_t stream=MEM_W(52,track);
    @LATE@
    @CHECK@
    const unsigned opcode=unsigned(MEM_BU(0,stream));
    if(++@COUNT@<=32) {
        std::printf("[AudioStage84@LABEL@] n=%u track=%08x stream=%08x opcode=%02x\n",
                    @COUNT@,track,stream,opcode);
        std::fflush(stdout);
    }
    @CALL@
    if(uint32_t(ctx->r29)!=stack) stage84_fail(stack,@ERROR@u);
    @EXIT@
}
''',FUNCTION='stage84_v2_next'if following else 'stage84_event',POOL=layout[192],ERROR=failure,
 EARLY='const uint32_t stack=ctx->r29;' if following else '',LATE='' if following else 'const uint32_t stack=ctx->r29;',CHECK=check_stream,COUNT=counter,LABEL='V2 Enter'if following else ' Event',
 CALL=code if following else 'stage84_event_body(rdram,ctx);',
 EXIT=r'''if(stage84_v2_next_calls<=32) {
        std::printf("[AudioStage84V2 Return] n=%u original_continuation='''+pc+r''' PASS\n",stage84_v2_next_calls);
        std::fflush(stdout);
    }'''if following else '')
 return result+'''
#include <cmath>
bool stage85_rendering=false;

'''+limits('stage85',85,'','stage85_filters, ')
def audio(vals,rows,raw,header,level):
 layout=[int(z,16) for z in re.findall(rb'#define \w+ 0x([a-fA-F0-9]{8})',header)]
 require(len(header.splitlines())==194 and len(layout)==193 and layout[186]==vals[45]+2300)
 result={'events.hpp':events(vals,rows,raw,layout)}
 if level>=3:
  from callbacks51 import callbacks
  result['callbacks.hpp']=callbacks(vals,raw,layout)
 return result




