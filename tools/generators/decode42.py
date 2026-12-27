import leaves,re,struct
from leaves import need,split,reg
def emit(q):
 op,s,t,d,h,f,k=split(q)
 a,b,c=['ctx->f%d'%r for r in (d,t,h)]
 if op==49:return f'{b}.u32l = (uint32_t)MEM_W({k}, {reg(s)});'
 if op!=17:return leaves.emit(q)
 if s==4:
  dest=f'ctx->f_odd[{2*(d-1)}]' if d%2 else a+'.u32l'
  return f'{dest} = (uint32_t){reg(t)};'
 if s==0:return f'{reg(t)} = (int32_t)({a}.u32l);'
 if s==20 and f==32:return f'{c}.fl = (float)(int32_t)({a}.u32l);'
 need(s==16)
 if f==62:return f'c1cs = ({a}.fl <= {b}.fl);'
 if f==13:return f'{c}.u32l = (uint32_t)(int32_t){a}.fl;'
 if f==6:return f'{c}.fl = {a}.fl;'
 need(f in (0,2))
 return f'{c}.fl = {a}.fl {"+-*"[f]} {b}.fl;'
def lower(words,lo,old):
 lines=old.decode().splitlines()[:2]
 need('result' in lines[1])
 lines.append('int c1cs = 0, cond = 0;')
 jumps={}
 for i,q in enumerate(words):
  cond=leaves.branch(q);o,s,t,d,h,f,k=split(q)
  if o==17 and s==8:cond='c1cs' if t else '!c1cs'
  if cond:jumps[i]=(cond,i+1+k)
 labels={v for _,v in jumps.values()}
 need(all(0<=v<len(words) for v in labels))
 i=0
 label=lambda n:'L_%08X'%(lo+n*4)
 while i<len(words):
  if i in labels:lines.append(label(i)+':;')
  q=words[i];op,s,t,d,h,f,k=split(q)
  ret=q==0x03e00008
  indirect=op==0 and f==9
  if i in jumps or ret or indirect or op==3:
   need(i+1 not in labels)
   always=q>>16==0x1000
   if i in jumps and not always:lines.append('cond = ('+jumps[i][0]+');')
   if indirect:need(words[i+1]==0)
   lines.append(emit(words[i+1]))
   if i in jumps:lines.append(('' if always else 'if (cond) ')+'goto '+label(jumps[i][1])+';')
   elif ret:lines.append('return;')
   elif indirect:lines.append('LOOKUP_FUNC('+reg(s)+')(rdram, ctx);')
   else:lines.append('func_%08X(rdram, ctx);'%(0x80000000|((q&0x3ffffff)<<2)))
   i+=2
  else:lines.append(emit(q));i+=1
 return '\n'.join(lines+['}']).encode()
