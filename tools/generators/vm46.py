"""Bounded VM case lowering against the verified local ROM."""
from leaves import need,split,reg,sha
import struct,re
def word(raw,pc):
 need(0x80100000<=pc<0x8013c860 and pc%4==0)
 return struct.unpack_from('>I',raw,4096+pc-0x80100000)[0]
def hexpc(pc):return '0x%08Xu'%pc
def lower(q,tag):
 op,s,t,d,h,f,k=split(q);a,b,c=map(reg,(s,t,d))
 if not q:return '/*nop*/'
 if op in (33,35,36,40,41,43,49,57):
  typ={33:'H',35:'W',36:'BU',40:'B',41:'H',43:'W',49:'W',57:'W'}[op]
  size={'B':1,'BU':1,'H':2,'W':4}[typ]
  store=op in (40,41,43,57)
  check=f'{tag}_mem(rdram,(uint32_t)ADD32({a},{k}),{size},{str(store).lower()});'
  mem=f'MEM_{typ}({k},{a})'
  if op in (49,57):b=f'ctx->f{t}.u32l'
  if op==49:return check+f'{b}=(uint32_t){mem};'
  if store:return check+f'{mem}={b};'
  return check+f'{b}=(gpr){mem};'
 if op==9:return f'{b}=ADD32({a},{k});'
 if op==15:return f'{b}=S32(0x{k&65535:04X}0000u);'
 if op in (12,13):return f'{b}={a}'+('&' if op==12 else '|')+f'0x{k&65535:X}u;'
 if op==0:
  if f in (33,35):return f'{c}='+('ADD32' if f==33 else 'SUB32')+f'({a},{b});'
  if f in (36,37):return f'{c}={a}'+('&' if f==36 else '|')+f'{b};'
  if f==2:return f'{c}=S32((uint32_t){b}>>{h});'
 return None
def emit(raw,p,tag):
 x=lower(word(raw,p),tag)
 if x is None:return None
 return ('case '+hexpc(p)+':{'+x+'pc='+hexpc(p+4)+';break;}').encode()
def render(raw,p,tag):
 q=word(raw,p);op,s,t,d,h,f,k=split(q);a,b,c=map(reg,(s,t,d))
 def line(text):return ('case '+hexpc(p)+':{'+text+'}').encode()
 def step(text):return line(text+'pc='+hexpc(p+4)+';break;')
 if tag=='stage74':
  if op==0 and f==0 and q:return step(f'{c}=S32((uint32_t){b}<<{h});')
  if op==0 and f==3:return step(f'{c}=S32((int32_t){b}>>{h});')
  if op==0 and f in (42,43):
   cast='int64_t' if f==42 else 'uint64_t'
   return step(f'{c}=(({cast}){a}<({cast}){b})?1:0;')
  if op==17 and s==4:return step(f'ctx->f{d}.u32l=(uint32_t){b};')
  if op==17 and s==0:return step(f'{b}=S32(ctx->f{d}.u32l);')
  if op==49:return step(lower(q,tag).replace('(uint32_t)MEM_W','MEM_W'))
  if op==37:return step(lower((q&0x3ffffff)|(33<<26),tag).replace('MEM_H','MEM_HU'))
 x=lower(q,tag)
 if x is not None:return step(x)
 delay=lower(word(raw,p+4),tag)
 if delay==None:return None
 target=hexpc(p+4+4*k);resume=hexpc(p+8)
 if op in (1,4,5,6,20,21):
  cond={1:f'(int64_t){a}>=0',6:f'(int64_t){a}<=0'}.get(op,a+('=='if op in (4,20)else '!=')+b)
  likely=op in (20,21)
  return line('bool take=('+cond+');'+('if(take){'+delay+'}' if likely else delay)+'if(take){'+'pc='+target+';break;}else{pc='+resume+';break;}')
 if op==3 and tag!='stage74':
  dest=hexpc(0x80000000|((q&0x3ffffff)<<2))
  return line('ctx->r31=S32('+resume+');'+delay+'LOOKUP_FUNC('+dest+')(rdram,ctx);pc='+resume+';break;')
 if op==0 and f==9 and tag!='stage74':return line('uint32_t target=(uint32_t)'+a+';ctx->r31=S32('+resume+');'+delay+tag+'_indirect(rdram,ctx,target);pc='+resume+';break;')
 if op==0 and f==8 and tag!='stage74':return line('uint32_t ret=(uint32_t)'+a+';'+delay+'if(ret!=entry_ra)'+tag+'_fail(pc,ret);return;')
 if op==0 and f==8 and tag=='stage74':return line(delay+'return;')
 return None
def table46(raw,lo,n,tag):
 need((n,tag) in [(60,'stage87v4'),(192,'stage87v3')])
 out=[]
 for pc in range(lo,lo+n*4,4):
  v=render(raw,pc,tag)
  need(v is not None)
  if pc==lo+n*4-4:
   final=('pc='+hexpc(pc+4)+';break;}').encode()
   need(v.endswith(final))
   v=v[:-len(final)]+(tag+'_fail('+hexpc(pc+4)+',0x00000000u);}').encode()
  out.append(v)
 return b'\n'.join(out)
def variant(raw,p,i,kind):
 tag='stage74' if i==19 else 'stage84'
 if kind=='guard':
  x=render(raw,p,'stage85')
  return x.replace(b'stage85_mem',b'stage84_mem') if x else None
 if kind=='stop':
  return ('case '+hexpc(p)+':{'+tag+'_fail('+hexpc(p)+','+hexpc(word(raw,p))+');}').encode()
 t=render(raw,p,'stage74')
 if not t:return None
 t=t.replace(b'stage74',tag.encode())
 if kind=='lower':return t
 f=('pc='+hexpc(p+4)+';break;}').encode()
 if not t.endswith(f):return None
 if kind=='boundary':return t[:-len(f)]+('stage85_fail('+hexpc(p+4)+',0x00000000u);}').encode()
 need(kind in ('end0','end0x00000000u'))
 return t[:-len(f)]+(tag+'_fail('+hexpc(p+4)+','+kind[3:]+');}').encode()
