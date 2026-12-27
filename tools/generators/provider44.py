from cardb import binding,positions,insert,format_call,need,sha,struct,re
import decodeb,cardb
pins={3:'217e6dfaade637039c914489a18ea4c475fc595275787135f7ef4d1a6d9016a6',**cardb.pins}
def menu_guard(old,words,local):
 values=[binding(local,k) for k in [b'61BA9615',b'94784B65',b'6E0AB306',b'13635518',b'82501869',b'F2EFE127']]
 dest,ready,top,sig,limit,other=values
 gate=b"""
    if (!stage92b_armed() || stage99v_menu_pending || (uint32_t)ctx->r4 > 1 ||
        (uint32_t)ctx->r5 != 0x%08Xu || MEM_W(0,0x%08Xu) != 2 ||
        (uint32_t)ctx->r29 < 0x80001000u || (uint32_t)ctx->r29 > 0x%08Xu || (ctx->r29 & 3)) std::abort();
    uint32_t sig=(uint32_t)MEM_W(0,0x%08Xu);
    if (sig < 0x80000000u || sig > 0x%08Xu) std::abort();
    stage99v_menu_device=(uint32_t)ctx->r4;
    stage99v_menu_ram=rdram;
    if (MEM_W(0,0x%08Xu)!=1 || MEM_W(0,0x%08Xu)!=0) std::abort();
    if(stage99v_menu_device==0) stage99v_reset_reads();
    stage99v_menu_pending=true;
"""%(dest,ready,top,sig,limit-4,ready+8,other)
 need(len(words)==11 and words[5]>>26==3 and words[9]==0x03e00008)
 lines=[old.splitlines()[0],gate]
 def one(n):
  q=words[n]
  if q>>26==15:return b'ctx->r%d = S32(0x%08Xu);'%((q>>16)&31,(q&65535)<<16)
  t=decodeb.emit(q)
  if q>>26 in (9,35):t=t.replace('= (int32_t)(', '= ')[:-2]+';'
  return t.encode()
 for n in (0,1,2,3,4,6):lines.append(one(n))
 lines.append(b'func_%08X(rdram,ctx);'%(0x80000000|((words[5]&0x3ffffff)<<2)))
 lines.extend(one(n) for n in (7,8))
 lines.append(b'stage99v_menu_pending=false;\n    (void)stage99v_reads_complete();\n}')
 return b'\n'.join(lines)
def generate(raw,i,v,local):
 if i==4:return cardb.generate(raw,i,v,local)
 need(i==3 and sha(v)==pins[i])
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(local)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',v))
 need(len(entries)==50)
 out=[b'#include "menu_host44.hpp"']
 for j,m in enumerate(entries):
  end=entries[j+1].start() if j<49 else len(v)
  t=v[m.start():v.rfind(b'}',m.start(),end)+1]
  if j in (20,24,28,29,30,31,32):
   lo,hi=[int(e[1][-8:],16)for e in entries[j:j+2]]
   if j==28:
    t=menu_guard(t,struct.unpack_from('>11I',raw,0x5ea10+lo-0x80025c80),local)
   else:t=decodeb.lower(raw,lo,hi,t)
  if j==22:t=insert(t,62,b'stage99v_race_call(rdram,ctx);',True)
  if j==29:t=insert(t,1,b'stage99v_create_begin(rdram,ctx);')
  if j==30:
   t=insert(t,10,b'if (slot_sync_scope) slot_sync99::leave();')
   t=insert(t,1,b'const bool slot_sync_scope=slot_sync99::enter(rdram,ctx);')
  if j==32:
   body=t.splitlines();idx=positions(t)[41];need(body[idx].startswith(b'func_'))
   body[idx]=body[idx].replace(b'func_',b'static_3_',1);t=b'\n'.join(body)
  if j==35:t=insert(t,207,b'stage99z7b3_delete_call(rdram,ctx,uint32_t(ctx->r21),uint32_t(ctx->r11),uint32_t(ctx->r18));',True)
  if j==38:
   for n in [286,335,344,532,583,778]:t=format_call(t,n,b'stage99v_slot_format')
  out.append(t)
 return b'\n\n'.join(out)+b'\n'
