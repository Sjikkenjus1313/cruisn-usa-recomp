"""Local generator for two bounded VM tables and EEPROM-facing entry points."""
import re
from leaves import need,reg,split
import shared44
from vm46 import word,table46
def short(raw,pc,target):
 need(int(target[-8:],16)==pc+12)
 out=[]
 for n in range(3):
  q=word(raw,pc+4*n)
  op,s,t,d,h,f,k=split(q);a,b=reg(s),reg(t)
  v=('-'if k<0 else '')+'0X%X'%abs(k)
  if op==15:x=f'{b}=S32(0X{k&65535:X}<<16);'
  elif op==35:x=f'{b}=MEM_W({a},{v});'
  elif op==9:x=f'{b}=ADD32({a},{v});'
  elif op==17 and s==4:x=f'ctx->f{d}.u32l=(uint32_t){b};'
  else:raise ValueError('entry instruction')
  out.append(x.encode())
 out.append(target+b'(rdram,ctx);')
 return b'\n'.join(out)
def generate(raw,i,v):
 need(i in (17,18))
 data=shared44.partial(raw,i,v)
 ms=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (\w+)\([^;\n]*\) \{',v))
 need(len(ms)==50)
 n,tag,start=(60,'stage87v4',49) if i==17 else (192,'stage87v3',0)
 lo=int(ms[start][1][-8:],16)
 table=table46(raw,lo,n,tag)
 for j in sorted(shared44.held[i]):
  m=ms[j];end=ms[j+1].start() if j<49 else len(v)
  old=v[m.start():v.rfind(b'}',m.start(),end)+1]
  header,rest=old.split(b'\n',1);pc=int(m[1][-8:],16)
  hook=b'#include "hook%d_%d.inc"'%(i,j)
  if i==18 or j==49:
   need(lo<=pc<lo+n*4)
   body=b'#define GUEST_ENTRY 0x%08Xu\n'%pc+b'#include "invoke%d.inc"\n#undef GUEST_ENTRY'%i
  elif j in (2,3):
   body=b'if(stage92b_armed()){stage92b_eeprom_transfer(rdram,ctx,'+(b'true'if j==3 else b'false')+b');return;}\n'+rest[:-1]
  elif j==6:body=b'ctx->r2=0;\nreturn;'
  elif j==8:body=hook+b'\n'+rest[:-1]
  elif j in (27,34):
   body=shared44.gate(m[1])+b'\n#include "mode46.inc"\n'+short(raw,pc,ms[j+1][1])
  elif j==37:
   lines=old[:old.rindex(b"}")].splitlines()[1:]
   slots=[p for p,l in enumerate(lines)if l.strip() and not l.strip().startswith(b'//')]
   lines.insert(slots[55],hook)
   body=b'\n'.join(lines)
  else:raise ValueError('unexpected hook')
  data[j]=header+b'\n'+body+b'\n}'
 need(set(data)==set(range(50)))
 return b'#include "support%d.hpp"\n'%i+b'\n\n'.join(data[j] for j in range(50))+b'\n',table+b'\n'
