"""Private host integration, pinned local ROM input only."""
from leaves import need,sha
import re,struct,decodeb,unit_provider

pins={4:'f082fc522ae927d424a1f73a2c0c57bb8b61a0835eaae15e34320804e0418835'}
def binding(data,alias):
 rows=[l for l in data.splitlines() if b'E9_BIND_'+alias in l]
 need(len(rows)==1)
 return int(re.search(rb'0x([0-9a-fA-F]{8})',rows[0])[1],16)
def positions(t):return [n for n,l in enumerate(t.splitlines())if l.partition(b'//')[0].strip()]
def insert(t,n,msg,replace=False):
 lines=t.splitlines();pos=positions(t)[n]
 if replace:need(re.fullmatch(rb'\s*func_[0-9A-Fa-f]{8}\(rdram,\s*ctx\);',lines[pos]))
 lines[pos:pos+int(replace)]=[b'    '+msg]
 return b'\n'.join(lines)
def format_call(t,n,hook):
 pc=re.search(rb'//\s*0x([0-9a-fA-F]{8})',t.splitlines()[positions(t)[n]-3])
 need(pc)
 return insert(t,n,hook+b'(rdram,ctx,0x'+pc[1].lower()+b'u);',True)
def adjust(j,t,local):
 if j==10:
  matches=list(unit_provider.jump.finditer(t));need(len(matches)==1)
  var=matches[0][2]
  return insert(unit_provider.jump.sub(rb'\1\2 = \3;',t),1,b'gpr '+var+b' = 0;')
 if j==19:return insert(t,51,b'stage99v_read_page(rdram,ctx);',True)
 if j==20:
  for n,alias in [(19,b'02D9255A611FE56FE517'),(47,b'E7DD79EF0E4D7171B34F'),(91,b'9A631AC57879901832F6')]:
   t=insert(t,n,b'stage99v_query(rdram,ctx,0x%08xu);'%binding(local,alias),True)
  return insert(t,403,b'if (!v99::is(v99::Mode::create) && uint32_t(ctx->r4)==1) stage99v_reload_done(rdram,ctx);')
 if j==22:
  t=insert(t,37,b'stage99v_allocate(rdram,ctx);',True)
  return insert(t,151,b'stage99v_create_done(rdram,ctx);')
 if j==27:return insert(t,81,b'stage99v_write_span(rdram,ctx);',True)
 if j==42:
  for n in [26,63]:t=format_call(t,n,b'stage99w_menu_results')
 return t
def generate(raw,i,v,local):
 need(i in pins and sha(v)==pins[i])
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(local)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 entries=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',v))
 need(len(entries)==50 and i==4)
 out=[v[:entries[0].start()],b'#include "cleanpak.hpp"\nextern void stage99w_menu_results(uint8_t*,recomp_context*,uint32_t);']
 for j,m in enumerate(entries):
  end=entries[j+1].start() if j<49 else len(v)
  t=v[m.start():v.rfind(b'}',m.start(),end)+1]
  if j in (8,20,26,46):
   lo,hi=[int(e[1][-8:],16)for e in entries[j:j+2]]
   if j==8:hi=lo+97*4
   t=decodeb.lower(raw,lo,hi,t)
  out.append(adjust(j,t,local))
 # Isolated 16-word entry recovered in the same gap as header_provider.boundary.
 hi=int(entries[32][1][-8:],16);lo=hi-64
 off=0x5ea10+lo-0x80025c80
 need(struct.unpack_from('>I',raw,off-8)[0]==0x03e00008)
 key=b'func_%08X'%lo
 decl=entries[32][0].replace(entries[32][1],key)
 template=decl+b'\n'+out[2].splitlines()[1]
 out.append(decodeb.lower(raw,lo,hi,template))
 return b'\n\n'.join(out)+b'\n'


