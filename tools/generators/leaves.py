# SPDX-License-Identifier: MIT
"""Bounded local lowering of integer leaf routines in the supported boot segment."""
import re,struct,hashlib
def sha(b):return hashlib.sha256(b).hexdigest()
def need(ok):
 if not ok:raise ValueError('unsupported generation input')
def reg(i):return 'ctx->r'+str(i) if i else '0'
def split(q):
 return q>>26,(q>>21)&31,(q>>16)&31,(q>>11)&31,(q>>6)&31,q&63,(q&65535)-2*(q&32768)
def emit(q):
 op,s,t,d,sh,fn,k=split(q);a=reg(s);b=reg(t);dest=t
 if not q:return '// nop'
 if op==0:
  dest=d
  if fn==0:e=f'S32({b} << {sh})'
  elif fn==2:e=f'S32(U32({b}) >> {sh})'
  elif fn==3:e=f'S32(S32({b}) >> {sh})'
  elif fn in (32,33):e=f'ADD32({a}, {b})'
  elif fn in (34,35):e=f'SUB32({a}, {b})'
  elif fn in (36,37,38):e=f'({a} {"&|^"[fn-36]} {b})'
  elif fn==42:e=f'(SIGNED({a}) < SIGNED({b}) ? 1 : 0)'
  elif fn==43:e=f'((uint64_t){a} < (uint64_t){b} ? 1 : 0)'
  else:raise ValueError('unsupported special')
 elif op==10:e=f'(SIGNED({a}) < {k} ? 1 : 0)'
 elif op==15:e=f'S32(0x{k&65535:04X} << 16)'
 elif op in (8,9):e=f'ADD32({a}, {k})'
 elif op in (12,13,14):e=f'({a} {"&|^"[op-12]} 0x{k&65535:04X})'
 elif op in (32,33,35,36,37):e='MEM_'+{32:'B',33:'H',35:'W',36:'BU',37:'HU'}[op]+f'({k}, {a})'
 elif op in (40,41,43):
  kind,size={40:('B',8),41:('H',16),43:('W',32)}[op]
  return f'MEM_{kind}({k}, {a}) = (int{size}_t){b};'
 else:raise ValueError('unsupported operation')
 need(dest!=0)
 return f'{reg(dest)} = (int32_t)({e});'
def branch(q):
 o,s,t,_,_,_,k=split(q)
 if o in (4,5):return reg(s)+(' == ' if o==4 else ' != ')+reg(t)
 if o in (6,7):return 'SIGNED('+reg(s)+')'+(' <= 0' if o==6 else ' > 0')
 if o==1 and t in (0,1):return 'SIGNED('+reg(s)+')'+(' < 0' if not t else ' >= 0')


def lower(raw,lo,hi,old):
 need(0x80100000<=lo<hi<=0x8013c860 and (lo|hi)%4==0)
 code=struct.unpack_from('>'+str((hi-lo)//4)+'I',raw,4096+lo-0x80100000)
 ret=0x03e00008
 if code.count(ret)<=old.count(b'return;'):return old
 end=max(i for i,q in enumerate(code) if q==ret)+2
 need(end<=len(code) and not any(code[end:]))
 jumps={i:i+1+split(q)[-1] for i,q in enumerate(code[:end]) if branch(q)}
 labels=set(jumps.values())
 need(all(0<=j<end for j in labels))
 lines=old.decode('ascii').splitlines()[:2]
 need(lines[0].endswith('{') and 'result' in lines[1])
 add=lambda x:lines.append('    '+x)
 add('int c1cs = 0, cond = 0;')
 label=lambda i:'L_%08X'%(lo+i*4)
 i=0
 while i<end:
  q=code[i]
  if i in labels:lines.append(label(i)+':;')
  if i in jumps or q==ret:
   need(i+1<end and i+1 not in labels)
   unconditional=(q>>16)==0x1000
   if i in jumps and not unconditional:add('cond = ('+branch(q)+');')
   add(emit(code[i+1]))
   if q==ret:add('return;')
   else:add(('' if unconditional else 'if (cond) ')+'goto '+label(jumps[i])+';')
   i+=2
  else:
   add(emit(q));i+=1
 lines.append('}')
 return '\n'.join(lines).encode('ascii')


PINS={'funcs_14.c': ('8f6084787232dd4f04f4e09cf2a7e594e43eb4a69c9850c86a8be5808a6eb4b8', '762c3de0d091699a7c62751a6b8d23f7354cf73c633267403b171bfba7859c08', 2), 'funcs_15.c': ('08d52df752a8a029a84f81dca51a557f10d217441b65464bbb223fa04496983b', '52af55c364e831c825e5d6aa9c645ba7297e098f5b21ec1490ff5884c79ce18a', 1)}
def generate(image,unit,src):
 need(sha(image)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(unit in PINS)
 before,after,count=PINS[unit]
 need(sha(src)==before)
 symbols=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void func_([a-fA-F0-9]{8})\([^;\n]*\) \{',src))
 need(len(symbols)==50)
 changed=0;chunks=[];cursor=0
 for f,nxt in zip(symbols,symbols[1:]):
  a=f.start();b=src.rfind(b'}',a,nxt.start())+1
  need(a<b and not src[b:nxt.start()].strip())
  lo=int(f[1],16);hi=int(nxt[1],16)
  old=src[a:b]
  try:out=lower(image,lo,hi,old)
  except ValueError:out=old
  if out!=old:changed+=1
  chunks.extend((src[cursor:a],out));cursor=b
 result=b''.join(chunks)+src[cursor:]
 need(changed==count and sha(result)==after)
 return result
