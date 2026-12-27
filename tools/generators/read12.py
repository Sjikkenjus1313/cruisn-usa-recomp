import struct,re
from leaves import need as check
from provider12 import partial
def readers(raw,frontend):
 out=partial(raw,frontend)
 entries={m[1]:m[0] for m in re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',frontend)}
 check(len(entries)==50)
 keys=list(entries)
 for j in (2,4,6):
  k=keys[j]
  lo,hi=[int(x[-8:],16) for x in keys[j:j+2]]
  check(hi-lo==8)
  upper,load=struct.unpack_from('>II',raw,4096+lo-0x80100000)
  reg=(upper>>16)&31
  check(upper>>26==15 and load>>26==35 and load>>21&31==reg==load>>16&31 and reg!=0)
  start=(upper&65535)<<16
  offset=(load&65535)-((load&32768)<<1)
  field='ctx->r%d'%reg
  body=[entries[k].splitlines()[0].decode()]
  if j!=2:body.append('z3::dependency("'+k.decode()+'",false,true,false,'+','.join('uint32_t(ctx->r%d)'%i for i in range(4,8))+');')
  body.extend([f'{field}=S32(0x{start:08X}u);',f'{field}=MEM_W({offset:#x},{field});',keys[j+1].decode()+'(rdram, ctx);','}'])
  if j!=6:out[j]='\n'.join(body).encode()
  else:tail='\n'.join(body[2:-1]).encode()
 return out,tail
