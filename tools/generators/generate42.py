# Private generation, host contracts still under review.
import re,struct
from leaves import need,sha
import unit_provider,decode42
pins={5:'3957c5d49bac244b5f3fe437ea6b9eee5012df4c8a86252ff62d683161e8a849',7:'da099faa740f1d620a9ccdf65f9d0c412daaf3922b785da0090e7cd43e6b2440',8:'dd6be63f9ba2d40fa0cc6893dc348672d19e236bb2f99218983c55494ae7e2dc'}
recover={5:(29,42),7:(1,25,30,36,39,48),8:(1,3)}
def insert(t,index,extra,replace=False):
 lines=t.splitlines()
 positions=[n for n,l in enumerate(lines) if l.partition(b'//')[0].strip()]
 pos=positions[index]
 lines[pos:pos+int(replace)]=[extra]
 return b'\n'.join(lines)
def attach(old,bindings):
 def value(id):
  found=[l for l in bindings.splitlines() if b'E9_BIND_'+id in l]
  need(len(found)==1)
  return int(re.search(rb'0x(\w{8})',found[0])[1],16)
 base=value(b'94784B65C46827A2132A')
 card=value(b'79A35BAE022CF5728AC8')
 state=value(b'91D5270E20FB4424EC71')-4
 writes=[b'    MEM_W(0, 0x%08X) = 1;'%address for address in [base,base+8,card,state,state]]
 return b'\n'.join([old.splitlines()[0]]+writes+[b'    stage99v_attach(rdram);',b'    ctx->r2 = 1;',b'}'])
def patch(i,j,k,t,bindings):
 if i==5:
  if j==23:
   t=insert(t,74,b'    stage99v_create_format(rdram, ctx);',True)
   t=insert(t,1,b'    stage99v_empty_decision(rdram, ctx);')
  if j==27:t=attach(t,bindings)
  if j==28:
   steps=re.findall(rb'ADD32\(ctx->r29,\s*-0[Xx]([a-fA-F0-9]+)\)',t)
   need(len(steps)>=1 and len(set(steps))==1)
   t=insert(t,21,b'    ctx->r29 = ADD32(ctx->r29, 0x'+steps[0]+b'); return;',True)
 if i==7:
  if j==0:t=t.splitlines()[0]+b'\n    hle_submit_frame(rdram, ctx);\n}'
  if j==2:t=unit_provider.adapt(t)[0]
  if j==28:t=insert(t,179,b'    z2::finish(rdram,ctx);')
  if j in (24,28,29,36,48):t=insert(t,1,b'    z2::entry("'+k+b'",rdram,ctx);')
  if j==25:
   t=insert(t,1,b"""    auto read_state = z3::read_begin(rdram,uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6));
    if(read_state.active && !audio13_read_enabled()) z3::refuse("read","Audio read requested while disabled");
    if(audio13_read_enabled()){
        ctx->r2 = (int32_t)audio13_sync_rom_read(rdram,(uint32_t)ctx->r4,(uint32_t)ctx->r5,(uint32_t)ctx->r6);
        z3::read_end(rdram,read_state,uint32_t(ctx->r2));
        return;
    }""")
  if j==45:
   t=insert(t,41,b'    z3::validated(expected,uint32_t(ctx->r2));')
   t=insert(t,1,b'    int expected=z3::validator(rdram,uint32_t(ctx->r4));')
 if i==8 and j==9:
  t=insert(t,240,b"""    stage92b_request(request_id,(uint32_t)ctx->r2);
    if(request_id==0u && (uint32_t)ctx->r2!=0u) stage83_tick_probe(rdram,ctx);""")
  t=insert(t,23,b'    cusa27_shadow_request((uint32_t)MEM_W(0X64,ctx->r29),(uint32_t)MEM_W(0X60,ctx->r29),(uint32_t)ctx->r2);')
  t=insert(t,1,b'    z3::request(rdram);\n    const uint32_t request_id=(uint32_t)ctx->r5;')
 return t
includes={5:b"""#include "create_format.hpp"
extern "C" void stage99v_attach(uint8_t*);
extern "C" void stage99v_empty_decision(uint8_t*,recomp_context*);
""",7:b"""#include "read_host42.hpp"
""",8:b'#include "audio_host42.hpp"\n'}
def generate(raw,i,v,bindings):
 need(i in pins and sha(v)==pins[i])
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(bindings)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (\w+)\([^;\n]*\) \{',v))
 need(len(entries)==50)
 out=[v[:entries[0].start()],includes[i]]
 for j,m in enumerate(entries):
  k=m[1];end=entries[j+1].start() if j<49 else len(v)
  t=v[m.start():v.rfind(b'}',m.start(),end)+1]
  if j in recover[i]:
   lo=int(k[-8:],16)
   words=struct.unpack_from('>80I',raw,4096+lo-0x80100000)
   t=decode42.lower(words[:words.index(0x03e00008)+2],lo,t)
  out.append(patch(i,j,k,t,bindings))
 return b'\n\n'.join(out)+b'\n'
