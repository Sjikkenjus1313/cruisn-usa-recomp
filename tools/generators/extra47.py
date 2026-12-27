"""Additional ROM lowering rules. Only selected for the pinned table profiles."""
from vm46 import word,reg,split,hexpc,lower,render
def atom(raw,p,i):
 q=word(raw,p);o,s,t,d,h,f,k=split(q);a,b,c=map(reg,(s,t,d))
 tag='stage74' if i==19 else 'stage84'
 if o==17:
  if i==19:return 'stage74_fail('+hexpc(p)+','+hexpc(q)+');'
  x,y,z=['ctx->f%d'%m for m in (d,t,h)]
  if s==4:
   dst=x+'.u32l' if d%2==0 else '(ctx->mips3_float_mode?'+x+'.u32l:ctx->f%d.u32h)'%(d-1)
   return f'{dst}=(uint32_t){b};'
  if s==20:
   return z+('.fl=(float)'if f==32 else '.d=(double)')+'(int32_t)'+x+'.u32l;'
  if s in (16,17):
   typ='.fl'if s==16 else '.d'
   if f<=3:return z+typ+'='+x+typ+'+-*/'[f]+y+typ+';'
   if f==6:
    v='.u32l' if s==16 else '.u64'
    return z+v+'='+x+v+';'
   if f==7:return z+typ+'=-'+x+typ+';'
   if f==33:return z+'.d=(double)'+x+'.fl;'
   fail='stage85_fail('+hexpc(p)+','+hexpc(q)+');'
   if f in (50,60,62):
    return 'if(!std::isfinite('+x+typ+')||!std::isfinite('+y+typ+'))'+'{'+fail+'}c1cs=('+x+typ+{50:'==',60:'<',62:'<='}[f]+y+typ+');'
   if f==13:return '{double v=std::trunc((double)'+x+typ+');if(!std::isfinite(v)||v<-2147483648.0||v>=2147483648.0){'+fail+'}'+z+'.u32l=(uint32_t)(int32_t)v;}'
 if o==11:return f'{b}=((uint64_t){a}<(uint64_t)(int64_t)({k}))?1:0;'
 if o==0:
  if f==13:return 'stage85_fail('+hexpc(p)+','+hexpc(q)+');'
  if f==26:return f'{{int64_t x=(int32_t){a},y=(int32_t){b};lo=S32((uint32_t)(y?x/y:(x<0?1:-1)));hi=S32((uint32_t)(y?x%y:x));}}'
  if f==18:return c+'=lo;'
  if f==25:return f'{{uint64_t p=(uint64_t)(uint32_t){a}*(uint64_t)(uint32_t){b};lo=S32(p);hi=S32(p>>32);}}'
  if f==4:return f'{c}=S32((uint32_t){b}<<({a}&31));'
  if f==42:return f'{c}=((int64_t){a}<(int64_t){b})?1:0;'
 if o in (53,61):
  guard=f'if({t}&1&&!ctx->mips3_float_mode){{stage85_fail('+hexpc(p)+','+hexpc(q)+');}'
  access=f'stage84_mem(rdram,(uint32_t)ADD32({a},{k}),8,'+('true' if o==61 else 'false')+');'
  return guard+access+(f'ctx->f{t}.u64=LD({a},{k});' if o==53 else f'SD(ctx->f{t}.u64,{k},{a});')
 line=render(raw,p,'stage74') if o not in (1,3,4,5,6,20,21) else None
 if line and b'pc='in line:return line.decode().split(':{',1)[1].split('pc=')[0].replace('stage74_mem',tag+'_mem')
 return lower(q,tag)
def extra(raw,p,i,mode='',limits=None):
 q=word(raw,p);o,s,t,d,h,f,k=split(q);a,b,c=map(reg,(s,t,d))
 def line(text):return ('case '+hexpc(p)+':{'+text+'}').encode()
 def step(text,n=4):return line(text+'pc='+hexpc(p+n)+';break;')
 if mode=='small':
  if o==0:return step(f'{c}=(int64_t){a}<(int64_t){b};')
  if o==13:return step(f'{b}={a}|{k&65535}u;')
  if o==43:return step(lower(q,'stage84').replace('=0;','=0ULL;'))
  if o==4:return extra(raw,p,i).replace(b'==0)',b'==0ULL)')
 if mode in ('jump','call','range'):
  start='uint32_t target=(uint32_t)'+a+';'
  if mode=='range':
   lo,end=limits
   return line(start+'/*nop*/if(target<'+hexpc(lo)+'||target>='+hexpc(end)+'||(target&3))stage85_fail(pc,target);pc=target;break;')
  want=limits[0] if mode=='call' else p+8
  guard='if(target!='+hexpc(want)+')stage74_fail('+hexpc(p)+',target);'
  call='ctx->r31=S32('+hexpc(p+8)+');/*nop*/stage74_callback(rdram,ctx);' if mode=='call' else '/*nop*/'
  return step(start+guard+call,8)
 if o in (1,4,6,20) or o==17 and s==8:
  x=atom(raw,p+4,i)
  if x is None:return
  cond={1:f'(int64_t){a}'+('>=0' if t&1 else '<0'),6:f'(int64_t){a}<=0',17:'c1cs'if t&1 else '!c1cs'}.get(o,a+'=='+b)
  return line('bool take=('+cond+');'+('if(take){'+x+'}'if (o==20 or o==1 and t in (2,3) or o==17 and t&2) else x)+'if(take){pc='+hexpc(p+4+4*k)+';break;}else{pc='+hexpc(p+8)+';break;}')
 if o==3:
  x=atom(raw,p+4,i)
  target=0x80000000|((q&0x3ffffff)<<2)
  if mode=='fail':call='stage85_fail('+hexpc(target)+',0x00000000u);'
  elif i==20:call='stage85_exec(rdram,ctx,'+hexpc(target)+');'
  elif mode=='nested':call='stage73_nested(rdram,ctx);'
  else:call='func_%08X(rdram,ctx);'%target
  return step('ctx->r31=S32('+hexpc(p+8)+');'+x+call,8)
 if o==0 and f==8:
  if mode=='ret':return render(raw,p,'stage87v6')
  if i==19:return line(atom(raw,p+4,i)+'return;')
  return line('uint32_t ret=(uint32_t)'+a+';'+atom(raw,p+4,i)+'if(ret!=entry_ra)stage85_fail(pc,ret);return;')
 x=atom(raw,p,i)
 if x:return step(x)

