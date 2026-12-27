# SPDX-License-Identifier: MIT
"""Local lowering for two units of the pinned frontend. The host interfaces remain private."""
import hashlib,re,struct
def digest(b):return hashlib.sha256(b).hexdigest()
def require(x):
 if not x:raise ValueError('unsupported platform or input')
PINS={'funcs_9.c':'34c9121299125c2249db556909fe476af24378d3a24e5d04961cf6ca1f3d3128','funcs_16.c':'c3cdc66fd238c13fd5bd6834ca5c7cdad0a802e9db84fe1817776576e7cf9cd1'}
def immediate(q):return (q&65535)-2*(q&32768)
def pointer(code,r):
 upper=None
 for q in code:
  op=q>>26;src=(q>>21)&31;dst=(q>>16)&31
  if dst!=r:continue
  if op==15:upper=(q&65535)<<16
  if op==9 and src==r and upper is not None:return (upper+immediate(q))&0xffffffff
 raise ValueError('address setup missing')
def assignment(r,value):
 return f'ctx->r{r} = (gpr)(int32_t)0x{value:08X}u;'
def queue(code,platform):
 require(len(code)==14 and code.count(0x03e00008)==1)
 stores=[(immediate(q),q>>16&31) for q in code if q>>26==43 and q>>21&31==4]
 require([k for k,_ in stores]==list(range(0,24,4)))
 seq=['if (audio8_active()) { audio8_queue_init(rdram,ctx); return; }']
 if platform=='windows':
  regs=[14,15]
  for reg in regs:seq.append(assignment(reg,pointer(code,reg)))
  for off,reg in stores:
   require(reg in (0,5,6,14,15))
   seq.append(f'MEM_W({off},ctx->r4) = '+(f'(int32_t)ctx->r{reg};' if reg else '0;'))
 else:
  # Earlier Linux host ABI has one queue link rather than two.
  for i,v in enumerate(['0','0','0','(int32_t)ctx->r6','(int32_t)ctx->r5']):
   seq.append(f'MEM_W({4*i},ctx->r4) = {v};')
 return seq
def generate(raw,unit,source,platform):
 require(platform in ('windows','linux') and unit in PINS)
 require(digest(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 require(digest(source)==PINS[unit])
 if unit=='funcs_9.c':return source
 matches=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[A-Fa-f0-9]{8})\([^;\n]*\) \{',source))
 require(len(matches)==50)
 def words(j):
  lo,hi=[int(m[1][-8:],16) for m in matches[j:j+2]]
  require(0x80100000<=lo<hi<0x8013c860 and not (lo|hi)&3)
  return struct.unpack_from('>'+str((hi-lo)//4)+'I',raw,4096+lo-0x80100000)
 def body(j):
  if j==7:
   code=words(j);require(len(code)==2)
   return [assignment(9,pointer(code,9)),matches[j+1][1].decode()+'(rdram,ctx);']
  if j in (24,25):return [('hle_osCreateThread' if j==24 else 'hle_osStartThread')+'(rdram,ctx);']
  if j==27:return queue(words(j),platform)
  if j in (33,36):
   name=matches[j][1].decode()
   return [f'z3::dependency("{name}",true,false,false,(uint32_t)ctx->r4,(uint32_t)ctx->r5,(uint32_t)ctx->r6,(uint32_t)ctx->r7);','ctx->r2=0;']
  # Existing host owns these initialization and video operations.
  # The five guest entry points have no observable effect in both frozen builds.
  require(j in (23,26,30,31,32))
  return ['(void)rdram;','(void)ctx;']
 chunks=[b'#include "stage99z3_guards.hpp"\n#include "audio8_hooks.h"\n'];p=0
 for j in (7,23,24,25,26,27,30,31,32,33,36):
  x=matches[j].end();y=source.rfind(b'}',x,matches[j+1].start())
  require(x<y and not source[y+1:matches[j+1].start()].strip())
  chunks.extend((source[p:x],('\n    '+'\n    '.join(body(j))+'\n').encode()))
  p=y
 return b''.join(chunks)+source[p:]
