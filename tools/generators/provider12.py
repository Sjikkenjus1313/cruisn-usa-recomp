# Private local generation experiment. Unhandled functions are explicitly absent.
import re,struct,leaves,unit_provider
from leaves import need,split,reg,sha
def emit(q):
 op,s,t,d,h,f,k=split(q)
 if op==0 and f==0 and not d:return ';'
 if op==0 and f==25:return f'product = (uint64_t)(uint32_t){reg(s)} * (uint32_t){reg(t)};'
 if op==0 and f==18:return f'{reg(d)} = (int32_t)product;'
 if op==49:return f'ctx->f{t}.u32l = (uint32_t)MEM_W({k}, {reg(s)});'
 if op!=17:return leaves.emit(q)
 a,b,c=[f'ctx->f{j}' for j in (d,t,h)]
 if s==4 and d%2:return f'ctx->f_odd[{2*(d-1)}] = (uint32_t){reg(t)};'
 if s==4:return f'{a}.u32l = (uint32_t){reg(t)};'
 if s==0:return f'{reg(t)} = (int32_t){a}.u32l;'
 if s==16 and f==33:return f'{c}.d = (double){a}.fl;'
 if s==20 and f==33:return f'{c}.d = (double)(int32_t){a}.u32l;'
 need(s==17)
 if f==60:return f'lt = {a}.d < {b}.d;'
 if f==13:return f'{c}.u32l = (uint32_t)(int32_t){a}.d;'
 need(f in (0,1,2))
 return f'{c}.d = {a}.d {"+-*"[f]} {b}.d;'
def floating(raw,lo,hi,old):
 need(hi-lo==240)
 words=struct.unpack_from('>60I',raw,4096+lo-0x80100000)
 lines=[old.splitlines()[0].decode(),'uint64_t product=0; bool lt=false, take=false;']
 targets={}
 for i,q in enumerate(words):
  o,s,t,*_,k=split(q)
  cond=leaves.branch(q)
  if o==17 and s==8:
   need(t in (0,1));cond='lt' if t else '!lt'
  if cond:
   need(0<=i+1+k<len(words))
   targets[i]=(cond,i+1+k)
 labels={x[1] for x in targets.values()}
 i=0
 while i<len(words):
  q=words[i]
  if i in labels:lines.append('dest%d:;'%i)
  if q==0x03e00008 or i in targets:
   need(i+1 not in labels and i+1 not in targets)
   if i in targets:lines.append('take = '+targets[i][0]+';')
   lines.append(emit(words[i+1]))
   lines.append('return;' if i not in targets else 'if(take) goto dest%d;'%targets[i][1])
   i+=2
  else:lines.append(emit(q));i+=1
 return '\n'.join(lines+['}']).encode()
def partial(raw,source):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(source)=='4fb0e42e47601adb4a9d025a79b096990624b08e1686e5a42f0c365113e7993b')
 syms=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void func_([a-fA-F0-9]{8})\([^;\n]*\) \{',source))
 need(len(syms)==50)
 result={}
 for i,f in enumerate(syms):
  if i in (2,4,6,21):continue
  end=syms[i+1].start() if i<49 else len(source)
  old=source[f.start():source.rfind(b'}',f.start(),end)+1]
  if i==18:old=old.replace(b'\n',b'\n    z3::postboot(rdram);\n',1)
  if i==31:old=unit_provider.adapt(old)[0]
  if i in (33,45,46):
   lo,hi=[int(x[1],16) for x in syms[i:i+2]]
   old=(floating if i==33 else leaves.lower)(raw,lo,hi,old)
  result[i]=old
 return result



