"""Private local menu/boot translation and host boundary provider. HOLD."""
import re,struct,lower43,unit_provider
from leaves import need,sha
pins={1:'d3cc181593df60e5928ff27df9865a93ac467b161325740863e1e37b7e549522',2:'241b15070c03b04f330b9cbb9313166dd975774dc3b3d6947126b1bda2947b08',0:'1cfd3d8ef7fb36fd2e65427d0b1d5669a00b86ef735b41e6973fffa0a27da7dd'}
header={1:b"""#include "stage99v_mode.hpp"
#include "resume_probe.hpp"
#include "resume_format.hpp"
""",2:b"""#include "copy_format.hpp"
extern "C" void stage99v_copy_before(uint8_t*);
extern "C" void stage99v_copy_compare(uint8_t*,recomp_context*);
extern void stage99v_copy_call(uint8_t*,recomp_context*);
extern "C" void stage99v_copy_finish(uint8_t*);
""",0:b"""extern void stage99v_results_call(uint8_t*,recomp_context*);
extern "C" uint32_t stage99z7c2c_snapshot_source(uint32_t,uint32_t);
extern "C" void stage99z7c2c_snapshot_verify(uint8_t*,uint32_t,uint32_t);
"""}
def address(raw,bindings):
 anchor=[l for l in bindings.splitlines()if b'E9_BIND_F6DD61B5B1FE136642AA' in l]
 need(len(anchor)==1)
 target=int(re.search(rb'0x([a-fA-F0-9]{8})',anchor[0])[1],16)-8
 # Require both the nearby global and a unique store/load pair in the main segment.
 code=struct.unpack_from('>%dI'%(0x3c860//4),raw,4096)
 counts=[]
 for op,d in [(43,1),(35,4)]:
  counts.append(sum(1 for n,q in enumerate(code)if n>=d and q>>26==op and q&65535==target&65535 and code[n-d]==((15<<26)|((q>>21&31)<<16)|((target+32768)>>16))))
 need(counts==[1,1])
 return target
def edit(raw,i,j,names,old,bindings):
 key=names[j]
 if (i,j) in [(1,13),(0,7),(0,10),(0,34)]:
  lo,hi=[int(k[-8:],16)for k in names[j:j+2]]
  return lower43.lower(raw,lo,hi,old)
 lines=old.splitlines()
 positions=[n for n,l in enumerate(lines)if l.partition(b'//')[0].strip()]
 def line(g):return lines[positions[g]]
 def call(g):
  need(re.fullmatch(rb'\s*func_[a-fA-F0-9]{8}\(rdram, ctx\);',line(g)))
 def replace(g,statement):lines[positions[g]]=b'    '+statement
 def before(g,statement):replace(g,statement+b'\n'+line(g))
 def formatter(g,hook):
  call(g)
  pc=re.search(rb'//\s*0x([0-9a-fA-F]{8})',lines[positions[g]-3])
  need(pc)
  replace(g,hook+b'(rdram, ctx, 0x'+pc[1].lower()+b'u);')
 if i==1:
  if j==31:
   before(900,b'if (v99::is(v99::Mode::resume)) stage99v_resume_begin(rdram,ctx);')
   before(901,b'if (v99::is(v99::Mode::resume)) stage99v_resume_loaded();')
  if j==37:
   for g in (259,269):formatter(g,b'stage99g_resume_format')
 if i==2:
  if j==23:
   matches=list(unit_provider.jump.finditer(old));need(len(matches)==1)
   var=matches[0][2]
   before(1,b'gpr '+var+b' = 0;')
   replace(17,line(17).strip().replace(b'gpr ',b'',1))
  if j==36:formatter(50,b'stage99v_copy_format')
  if j==37:
   before(79,b'stage99v_copy_before(rdram);')
   call(115)
   replace(115,b'stage99v_copy_compare(rdram,ctx);\n    stage99v_copy_call(rdram,ctx);\n    stage99v_copy_finish(rdram);')
   for g in (810,822):formatter(g,b'stage99v_copy_format')
 if i==0:
  if j==4:
   for g in (18,72):
    need(names[2]+b'(' in line(g))
    replace(g,line(g).strip().replace(names[2],names[3]))
  if j==22:before(1,b'if (MEM_W(0,0x%08X)==0) { seg0_'%address(raw,bindings)+key+b'(rdram,ctx); return; }')
  if j==29:
   need(line(66).strip()==line(69).strip() and b'ctx->r11' in line(66))
   before(65,line(66).strip())
   for g in (66,69):replace(g,b'')
  if j==33:
   call(532);replace(532,b'stage99v_results_call(rdram,ctx);')
  if j==39:
   before(19,b'ctx->r7 = S32(stage99z7c2c_snapshot_source((uint32_t)ctx->r7,(uint32_t)ctx->r15));')
   before(34,b'stage99z7c2c_snapshot_verify(rdram,(uint32_t)MEM_W(0X20,ctx->r29),(uint32_t)MEM_W(0X1C,ctx->r29));')
 return b'\n'.join(lines)
def generate(raw,i,v,bindings):
 need(i in pins and sha(v)==pins[i])
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(bindings)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (\w+)\([^;\n]*\) \{',v))
 need(len(entries)==50)
 names=[m[1]for m in entries]
 out=[v[:entries[0].start()],header[i]]
 for j,m in enumerate(entries):
  end=entries[j+1].start() if j<49 else len(v)
  t=v[m.start():v.rfind(b'}',m.start(),end)+1]
  out.append(edit(raw,i,j,names,t,bindings))
 return b'\n\n'.join(out)+b'\n'
