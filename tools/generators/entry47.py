import re
from vm46 import word,lower,split,need,hexpc
import shared44
def straight(raw,pc):
 out=[]
 def inst(q):
  if not q:return '/*nop*/'
  s=lower(q,'stage73')
  need(s is not None)
  return s.replace('stage73_mem','stage73_check').replace(',4,true)',',4)').replace(',4,false)',',4)')
 for p in range(pc,pc+4*22,4):
  q=word(raw,p)
  if q==0x03e00008:
   out.extend([inst(word(raw,p+4)),'return;'])
   return '\n'.join(out).encode()
  if q>>26==3:
   out.extend([inst(word(raw,p+4)),'stage73_nested(rdram,ctx);'])
   continue
  if p!=pc and word(raw,p-4)>>26==3:continue
  out.append(inst(q))
 raise ValueError('unexpected span')
def unit(raw,v,budgets):
 ms=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (\w+)\([^;\n]*\) \{',v))
 data=shared44.partial(raw,19,v)
 need(len(ms)==38 and len(data)==25)
 for j in sorted(shared44.held[19]):
  m=ms[j];pc=int(m[1][-8:],16)
  gate=shared44.gate(m[1])+b'\n'
  if j<=21:body=gate+straight(raw,pc)
  elif j==32:body=b'#include "platform32.inc"'
  else:
   budget,count=budgets[str(j)]
   need(0<budget<1000000 and 0<count<1000)
   body=gate+b'uint32_t pc='+hexpc(pc).encode()+b';\n'
   if j in (27,28,29,31):body+=b'#include "guard%d.inc"\n'%j
   body+=b'for(unsigned step=0;step<%d;++step){switch(pc){\n'%budget
   body+=b'\n'.join(b'LOCAL_19_%d_%d'%(j+4,n)for n in range(count))
   body+=b'\ndefault:stage74_fail(pc,0);}}\nstage74_fail(pc,0);'
  data[j]=m[0]+b'\n'+body+b'\n}'
 return b'#include "host19.hpp"\n'+b'\n\n'.join(data[j] for j in range(38))+b'\n'
