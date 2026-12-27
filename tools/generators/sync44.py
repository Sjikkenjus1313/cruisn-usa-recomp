import shared44,re,struct
from leaves import need,sha,split,reg
pins={6:shared44.pins[6]}
def generate(raw,i,v,local):
 need(i==6 and sha(local)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 data=shared44.partial(raw,i,v)
 need(set(data)==set(range(50))-{48})
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',v))
 m=entries[48]
 off=4096+int(m[1][-8:],16)-0x80100000
 need(4096<=off<0x3d860)
 w=struct.unpack_from('>13I',raw,off)
 need(w[11]==0x03e00008 and not w[12] and not w[8])
 def statement(n):
  op,s,t,d,h,f,k=split(w[n]);base=reg(s);dest=reg(t)
  if op==9:return f'{dest} = ADD32({base}, {k});'
  if op==15:return f'{dest} = S32(0x{k&65535:04X}0000u);'
  if op==43:return f'MEM_W({k}, {base}) = {dest};'
  if op==35:return f'{dest} = MEM_W({k}, {base});'
  if op==0 and f==37:return f'{reg(d)} = {base} | {dest};'
  if op==3:return 'func_%08X(rdram, ctx);'%(0x80000000|((w[n]&0x3ffffff)<<2))
  raise ValueError('unexpected sync operation')
 need(w[5]>>26==3 and w[7]>>26==3)
 body=[statement(n)for n in (0,1,2,3,4,6,5)]
 body.extend(['if (!sync_handled44(rdram,ctx)) {',statement(7),'}',statement(9),statement(10),'return;','}'])
 data[48]=m[0]+b'\n'+'\n'.join(body).encode()
 return b'\n\n'.join([v[:entries[0].start()],b'#include <cstdio>\n#include <cstdlib>\n#include "sync_host44.hpp"']+[data[j]for j in range(50)])+b'\n'
