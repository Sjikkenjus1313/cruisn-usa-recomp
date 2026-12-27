"""Partial menu/audio generation. Returns indexed functions only. No private fallback."""
import re,struct
from leaves import need,sha
import decodeb
pins={6:'fd2ce9fe7847d0ea8d2f4596e05976935e5d98aae07f79f68d8c163934cb634b',10:'de0593dfefbf50497f4712fc90323d51927aa385cc7e2ba886966071106a0197',11:'33a0daa90f75793d7ce2fe9aebf2f39c550b55dcf31bfd5f552190a8518b5366',17:'ec6193f4be0999d446a218b0ba1492cfd9fddf289b056a9cabce3f6a8f47d9a4',18:'ec5c309a812dd2e641c5f073d8f125fbdd2bb193cbe02538eeaf7f4ccc0dbf00',19:'352ccc604c8e01eeb5a81eaa9c00f6ee7cb5900cb7f059c1509165c146b504af'}
held={6:{48},10:{23,25,29,44},11:{36,38,44,46},17:{2,3,6,8,27,34,37,49},18:set(range(6)),19:set(range(19,25))|set(range(26,33))}
def translate(raw,i,j,k,old):
 lo=int(k[-8:],16)
 size={(6,15):93,(6,19):23,(6,35):30,(11,20):25}[i,j]
 need(0x80100000<=lo<0x8013c860)
 off=4096+lo-0x80100000
 words=struct.unpack_from('>%dI'%size,raw,off)
 return decodeb.translate(words,lo,old)
def dep(k,flags):
 args=b','.join(b'uint32_t(ctx->r%d)'%n for n in range(4,8))
 return b'z3::dependency("'+k+b'",'+flags+b','+args+b');'
def gate(k):return b'z2::entry("'+k+b'",rdram,ctx);'
def build(i,j,k,old,raw):
 if j in held[i]:return None
 if (i,j)in [(6,15),(6,19),(6,35),(11,20)]:return translate(raw,i,j,k,old)
 head,rest=old.split(b'\n',1)
 def body(t):return head+b'\n    '+t+b'\n}'
 if (i,j)==(6,43):return body(b'hle_dma_request(rdram,ctx);')
 if i>=18 or (i,j)in [(10,13),(10,15),(11,40),(17,5),(17,7),(17,15),(17,32)]:
  flags=b'true,true,true'if (i,j)in [(10,15),(11,40)]else b'true,true,false' if (i,j)==(17,15)else b'true,false,false'
  return body(dep(k,flags)+(gate(k)if (i,j)==(19,25)else b'')+b'ctx->r2=0;return;')
 if i==17:
  if j in (4,9,14):
   test,operation={4:(b'audio8_active',b'audio8_queue_recv'),9:(b'audio9_active_runtime',b'audio9_register_event'),14:(b'audio8_active',b'audio8_queue_send')}[j]
   return body(b'if('+test+b'()){'+operation+b'(rdram,ctx);return;}ctx->r2=0;return;')
  if j==11:return body(b'hle_osViSwapBuffer(rdram,(uint32_t)ctx->r4);return;')
  if j in (17,18):return head+b'\n'+dep(k,b'true,true,false')+b'\n'+rest
  if j in (29,31,45,46):return head+b'\n'+gate(k)+b'\n'+rest
 return old
def partial(raw,i,v):
 need(i in pins and sha(v)==pins[i])
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 matches=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (\w+)\([^;\n]*\) \{',v))
 need(len(matches)==(38 if i==19 else 50))
 out={}
 for j,m in enumerate(matches):
  end=matches[j+1].start() if j+1<len(matches) else len(v)
  old=v[m.start():v.rfind(b'}',m.start(),end)+1]
  t=build(i,j,m[1],old,raw)
  if t is not None:out[j]=t
 return out

