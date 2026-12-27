"""Local translation of bounded menu and boot leaf functions."""
import struct
from leaves import need,reg,split,branch
from decode42 import emit as integer
def emit(q):
 op,s,t,d,h,f,k=split(q)
 a,b,c=['ctx->f%d'%r for r in (d,t,h)]
 if op==0 and f==43:return f'{reg(d)} = (int32_t)((U32({reg(s)}) < U32({reg(t)}) ? 1 : 0));'
 if op==53:return f'{b}.u64 = LD({reg(s)}, {k});'
 if op!=17:return integer(q)
 if s==16 and f==33:return f'{c}.d = (double){a}.fl;'
 if s==17:
  if f==3:return f'{c}.d = ({b}.d != 0.0) ? ({a}.d / {b}.d) : 0.0;'
  if f==2:return f'{c}.d = {a}.d * {b}.d;'
  if f==32:return f'{c}.fl = (float){a}.d;'
  if f==13:return f'{c}.u32l = (uint32_t)(int32_t){a}.d;'
 return integer(q)
def translate(words,lo,old):
 ret=0x03e00008
 need(words[-2]==ret)
 lines=old.decode().splitlines()[:2]
 need('result' in lines[1])
 lines.append('int c1cs = 0, cond = 0;')
 jumps={}
 for i,q in enumerate(words):
  op,s,t,d,h,f,k=split(q)
  condition=branch(q)
  if op in (20,21):condition=reg(s)+(' == ' if op==20 else ' != ')+reg(t)
  if condition:jumps[i]=(condition,i+1+k)
 labels={v for _,v in jumps.values()}
 need(all(0<=v<len(words) for v in labels))
 label=lambda n:'L_%08X'%(lo+n*4)
 i=0
 while i<len(words):
  if i in labels:lines.append(label(i)+':;')
  q=words[i]
  if q==ret or i in jumps:
   need(i+1 not in labels and i+1 not in jumps)
   slot=emit(words[i+1])
   if q==ret:lines.extend([slot,'return;'])
   else:
    test,dest=jumps[i];go='goto '+label(dest)+';'
    if q>>26 in (20,21):
     lines.extend(['if (('+test+')) {',slot,go,'}'])
    elif q>>16==0x1000:lines.extend([slot,go])
    else:lines.extend(['cond = ('+test+');',slot,'if (cond) '+go])
   i+=2
  else:lines.append(emit(q));i+=1
 return '\n'.join(lines+['}']).encode()
def lower(raw,lo,hi,old):
 offset,size,base=(0x7f110,0x1370,0x80000480) if lo<0x80025c80 else (0x5ea10,0x20700,0x80025c80)
 need(base<=lo<hi<=base+size and (lo|hi)%4==0)
 words=struct.unpack_from('>%dI'%((hi-lo)//4),raw,offset+lo-base)
 return translate(words,lo,old)

