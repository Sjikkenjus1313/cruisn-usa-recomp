"""Generate bounded sequences and named continuations from a verified local image."""
import struct,re
import shared44
from leaves import need,split,reg
def instruction(q,i,j):
 op,s,t,d,h,f,k=split(q)
 a,b,c=map(reg,(s,t,d))
 if op==15:x=f'{b}=S32(0x{k&65535:04X}0000u);'
 elif op==9:x=f'{b}=ADD32({a},{k});'
 elif op==35:x=f'{b}='+('(gpr)' if (i,j) in [(10,29),(11,36)] else '')+f'MEM_W({k},{a});'
 elif op==43:x=f'MEM_W({k},{a})={b};'
 elif op==0 and f==33:x=f'{c}=ADD32({a},{b});'
 elif op==0 and f==2:x=f'{c}=S32((uint32_t){b}>>{h});'
 elif op in (12,13):x=f'{b}={a}'+('&' if op==12 else '|')+f'0x{k&65535:04X}u;'
 else:raise ValueError('unsupported operation')
 if (i,j)==(11,44):
  if op==15:x=f'{b}=S32(0x{k&65535:04X}<<16);'
  if op==9:x=f'{b}=ADD32({a},'+('-' if k<0 else '')+f'0x{abs(k):04X});'
 if (i,j)==(11,46) and op==35:x=f'{b}=MEM_W(-0x{-k:04X},{a});'
 return x.encode()
def ops(words,i,j,nextname):
 return [instruction(q,i,j)for q in words]+[nextname+b'(rdram,ctx);']
def generate(raw,i,v):
 need(i in (10,11))
 data=shared44.partial(raw,i,v)
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',v))
 need(len(entries)==50)
 result={}
 for j in sorted(shared44.held[i]):
  m=entries[j]
  if (i,j)==(11,38):
   data[j]=v[m.start():v.rfind(b'}',m.start(),entries[j+1].start())+1]
   continue
  nxt=entries[j+1][1]
  lo=int(m[1][-8:],16);hi=int(nxt[-8:],16)
  need(0x80100000<=lo<hi<=0x8013c860 and (hi-lo)%4==0 and hi-lo<=88)
  words=struct.unpack_from('>%dI'%((hi-lo)//4),raw,4096+lo-0x80100000)
  result[j]=ops(words,i,j,nxt)
  data[j]=m[0]+b'\n#include "private_%d_%d.inc"\n}'%(i,j)
 need(set(data)==set(range(50)))
 return data,result


def label(i,j,n):return b'E9_STEP_%d_%d_%d'%(i,j,n)
def source(raw,i,v):
 data,blocks=generate(raw,i,v)
 out=[b'#include "private_host_%d.hpp"'%i]
 for j in range(50):
  if j in blocks:
   out.extend(b'#define '+label(i,j,n)+b'() '+s for n,s in enumerate(blocks[j]))
  out.append(data[j])
  if j in blocks:
   out.extend(b'#undef '+label(i,j,n) for n in range(len(blocks[j])))
 return b'\n'.join(out)+b'\n'
