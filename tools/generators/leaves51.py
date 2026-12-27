# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the two checked leaf adapters from the local entry map and ROM."""
from events51 import require,signed,render
import struct,re
def emit(raw,lookup,v):
 targets={int(x,16):k.decode()for x,k in re.findall(rb'0x([A-Fa-f0-9]{8})u,&z6a1::(\w+)',lookup)}
 require(set(targets)=={v[7],v[8]})
 main=int.from_bytes(raw[8:12],'big')
 def words(n,size):
  off=v[n]-main
  require(0<=off<0x3c860 and off%4==0)
  x=struct.unpack_from('>%dI'%size,raw,4096+off)
  require(x[-2:]==((31<<21)|8,0))
  return x
 a=words(7,6);b=words(8,4)
 require(a[0]>>11==(4<<5|14) and a[0]&63==0 and (a[0]>>6)&31==2)
 require(a[1]>>16==0x3c01 and a[2]==(1<<21|14<<16|1<<11|33) and a[3]>>16==0xac25)
 require(b[0]==(43<<26|29<<21|4<<16) and b[1]==(43<<26|29<<21|5<<16|4))
 def array(code):return ','.join(str(q)+'u'for q in code)
 return render(r'''
#pragma once
#include "recomp.h"
#include <cstdlib>
#include <cstdio>
namespace z6a1 {
inline constexpr uint32_t words1754[]={@FIRST@};
inline constexpr uint32_t words176c[]={@SECOND@};
template<size_t Count>
static bool code_matches(uint8_t *rdram,uint32_t address,const uint32_t (&reference)[Count]) {
    for (size_t n=0;n<Count;++n) {
        if (uint32_t(MEM_W(n*4,address))!=reference[n]) return false;
    }
    return true;
}
[[noreturn]] static void refuse(uint32_t address,uint32_t argument,const char *message) {
    std::fprintf(stderr,"[Stage99Z6A1 Refuse] pc=%08x arg=%08x reason=%s\n",address,argument,message);
    std::fflush(stderr);
    std::abort();
}
static bool stack_ok(uint32_t addr) {
    constexpr uint32_t cached=1u<<31, uncached=5u<<29, last=(4u<<20)-8;
    return addr%4==0 && ((addr>=cached && addr<=cached+last)||(addr>=uncached && addr<=uncached+last));
}
static void @TABLE@(uint8_t *rdram,recomp_context *ctx) {
    constexpr uint32_t pc=@A@u;
    const uint32_t row=ctx->r4;
    if(!code_matches(rdram,pc,words1754)) refuse(pc,row,"original instruction mismatch");
    if(row>=2 || stage84_active) refuse(pc,row,"table index or audio scope");
    ctx->r14=S32(row<<2);
    ctx->r1=S32(@PAGE@u);
    ctx->r1=ADD32(ctx->r1,ctx->r14);
    MEM_W(@FIELD@,ctx->r1)=ctx->r5;
    static unsigned calls;
    if(++calls<=16 || calls%256==0) {
        std::printf("[Stage99Z6A1 FunctionReturn] pc=%08x index=%u value=%08x ra=%08x n=%u\n",
                    pc,row,uint32_t(ctx->r5),uint32_t(ctx->r31),calls);
        std::fflush(stdout);
    }
}
static void @STACK@(uint8_t *rdram,recomp_context *ctx) {
    constexpr uint32_t pc=@B@u;
    const uint32_t stack=ctx->r29;
    if(!code_matches(rdram,pc,words176c)) refuse(pc,stack,"original instruction mismatch");
    if(!stack_ok(stack)) refuse(pc,stack,"stack bounds or alignment");
    if(stage84_active) {
        stage84_mem(rdram,stack,4,true);
        stage84_mem(rdram,stack+4,4,true);
    }
    MEM_W(0,ctx->r29)=ctx->r4;
    MEM_W(4,ctx->r29)=ctx->r5;
    static unsigned calls;
    if(++calls<=16 || calls%256==0) {
        std::printf("[Stage99Z6A1 FunctionReturn] pc=%08x sp=%08x ra=%08x n=%u\n",
                    pc,stack,uint32_t(ctx->r31),calls);
        std::fflush(stdout);
    }
}
}
''',FIRST=array(a),SECOND=array(b),TABLE=targets[v[7]],STACK=targets[v[8]],A=v[7],B=v[8],
 PAGE=(a[1]&65535)<<16,FIELD=signed(a[3])).encode()
def boot(source,raw):
 # Separate only the two literal layout fields. The verifier itself stays private.
 offset=raw.index(b'SSEQ',0x5c40d0)
 count=int.from_bytes(raw[offset+14:offset+16],'big')
 require(count==173)
 actual=(offset+32,offset+32+count*16)
 pattern=rb'romtable=(0x[0-9A-Fa-f]+)u?, romdata=(0x[0-9A-Fa-f]+)u?'
 m=re.search(pattern,source)
 require(m and tuple(int(x,16)for x in m.groups())==actual)
 header=b'#pragma once\n#define LOCAL_SEQUENCE_ROWS %du\n#define LOCAL_SEQUENCE_DATA %du\n'%actual
 host=b'#include "sequence_layout.h"\n'+re.sub(pattern,b'romtable=LOCAL_SEQUENCE_ROWS, romdata=LOCAL_SEQUENCE_DATA',source)
 require(not re.search(rb'0x[0-9A-Fa-f]{6,}',host))
 return host,header
