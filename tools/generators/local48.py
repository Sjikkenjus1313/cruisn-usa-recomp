"""Private integration. Generate the guest entries independently of the historical stub unit."""
import json,struct,re
from leaves import sha,need
import menu47
def wrapper(k,body):
 return b'void '+k+b'(uint8_t* rdram,recomp_context* ctx){\n'+body+b'\n}'
def inc(n):return b'#include "'+n.encode()+b'.inc"'
def field(image,recipe,pins):
 route,*params=recipe
 if route=='code':return pins[params[0]]
 off=params[0]
 need(0<=off<=len(image)-4 and not off%4)
 q=struct.unpack_from('>I',image,off)[0]
 if route=='word':return q
 if route=='jal':
  need(q>>26 in (2,3))
  return 0x80000000|((q&0x3ffffff)<<2)
 need(route=='pair' and q>>26==15 and 0<params[1]<15)
 t=struct.unpack_from('>I',image,off+params[1]*4)[0]
 need((t>>21)&31==(q>>16)&31)
 return (q&65535)*65536+(t&65535)-(0 if t>>26==13 else 2*(t&32768))
def generate(image,header,bindings,profile):
 need(sha(image)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(profile)==PROFILE)
 spec=json.loads(profile)
 need(sha(header)==spec['header'] and sha(bindings)==spec['bindings'])
 decl=re.findall(rb'\b\w+_[0-9A-Fa-f]{8}\b',header)
 pairs=re.findall(rb'\{0x([a-fA-F0-9]{8})u,&(\w+)\}',bindings)
 need(len(decl)==1315 and len(pairs)==1316)
 roots=set(spec['roots']);matches={}
 for k in range(4096,4096+0x3c860,4):
  h=sha(image[k:k+128])
  if h in roots:
   need(h not in matches)
   matches[h]=0x80100000+k-4096
 need(set(matches)==roots)
 fields=[field(image,r,matches)for r in spec['fields']]
 need(all(0x80000000<=v<0x80800000 for v in fields))
 out={}
 out['values48.inc']=b''.join(b'#define GUEST_VALUE_%d 0x%08X\n'%(i,x)for i,x in enumerate(fields))
 keys={6:decl[1305]}
 for i,j in zip([7,8,9,10,11,12,13,14,39,42,43],[386,404,512,599,601,830,837,946,302,993,994]):keys[i]=pairs[j][1]
 for i,k in keys.items():
  body=inc('host%d'%i)
  if i==12:body=b''
  if i in (10,11):
   pc=int(k[-8:],16);n=3 if i==10 else 1
   ops=struct.unpack_from('>%dI'%n,image,4096+pc-0x80100000)
   need([q>>26 for q in ops]==([15,15,9]if n==3 else[15]))
   body+=b'\n'+b'\n'.join(menu47.emit(q).encode()for q in ops)
   body+=b'\nfunc_%08X(rdram,ctx);\nreturn;\n}'%(pc+4*n)
  prefix=b'static 'if i==39 else b'RECOMP_FUNC 'if i>=42 else b''
  out['entry%d.inc'%i]=prefix+wrapper(k,body)+b'\n'
 callbacks=re.findall(rb'case 0x([A-Fa-f0-9]{8})u:return &(stage85_filter_\w+);',bindings)
 need(len(callbacks)==10)
 out['filters48.inc']=b''.join(b'static void '+name+b'(uint8_t*r,recomp_context*c){stage85_exec(r,c,0x'+pc.lower()+b'u);}\n'for pc,name in callbacks)
 for index,count in [(17,11),(21,1948),(33,23),(36,24)]:
  out['dispatch%d.inc'%index]=b''.join(b'LOCAL_20_%d_%d\n'%(index,j)for j in range(count))
 extra={}
 for pos,fp,name in spec['extra']:
  pc=matches[fp]
  if pos==275:need(pc==struct.unpack_from('>I',image,8)[0])
  need(int(pairs[pos-1][0],16)<pc<int(pairs[pos][0],16))
  extra.setdefault(pos,[]).append(b'{0x%08Xu,&%s},'%(pc,name.encode()))
 need(sum(map(len,extra.values()))==10)
 for lo,hi in [(0,996),(996,1316)]:
  lines=[]
  for j in range(lo,hi):
   lines.extend(extra.get(j,[]));lines.append(b'MAPPED_%d'%j)
  out['lookup%d.inc'%lo]=b'\n'.join(lines)+b'\n'
 out['values48.inc']+=b''.join(b'#define GUEST_U_%d 0x%08Xu\n'%(i,x)for i,x in enumerate(fields))
 roles='bootstrap bank startup audio memory events filter scheduler callbacks errors system'.split()
 out['missing_stubs.c']=b'#include "values48.inc"\n'+b''.join(b'#include "'+n.encode()+b'.hpp"\n'for n in roles)
 return out

PROFILE='8c9feac46abdaff4d57d9e2ea96c36aef4daa236a7047bed494cf2b73cc91017'
