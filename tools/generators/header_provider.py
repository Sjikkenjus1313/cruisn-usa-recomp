# SPDX-License-Identifier: MIT
"""Local ABI declaration generation for the supported ROM and frontend."""
import re,struct,hashlib,collections
def check(x):
 if not x:raise ValueError('header generation failed')
def sha(b):return hashlib.sha256(b).hexdigest()
def address(s):return int(s[-8:],16)
def boundary(words,symbols):
 low={address(x) for x in symbols if re.fullmatch(rb'func_[\da-fA-F]{8}',x) and address(x)>>20==0x800}
 ends=[i+2 for i,q in enumerate(words) if q==0x03e00008]
 votes=collections.Counter(a-i*4 for a in low for i in ends)
 (base,score),(_,second)=votes.most_common(2)
 check(score>second and score>=len(low)*0.85)
 candidates=[base+i*4 for i in ends if base+i*4 not in low and base+(i+16)*4 in low and i+14<len(words) and words[i+14]==0x03e00008]
 check(len(candidates)==1)
 return candidates[0],score
def generate(raw,files):
 check(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 def unique(suffix):
  hits=[v for n,v in files.items() if n.endswith(suffix)]
  check(len(hits)==1)
  return hits[0]
 rx=rb'\bvoid\s+(\w+)\s*\('
 core=re.findall(rx,next(v for n,v in files.items() if '/baseline/' in n and n.endswith('.h')))
 overlay=unique('segment2-generated.c')
 seg0=unique('segment0-generated.c')
 def defs(b):return re.findall(rb'(?m)^(?:RECOMP_FUNC\s+)?void\s+(\w+)\s*\([^;{}]*\)\s*\{',b)
 extra=sorted(defs(seg0));game=defs(overlay)
 calls=sorted(set(re.findall(rb'\bfunc_[\da-fA-F]{8}',seg0))-set(core+game+extra))
 check(list(map(len,[core,game,extra,calls]))==[988,320,2,8])
 words=struct.unpack_from('>'+str(0x20700//4)+'I',raw,0x5EA10)
 leaf,score=boundary(words,core)
 def decl(name,prefix='',arg='recomp_context* ctx'):
  return prefix+'void '+name+'(uint8_t* rdram, '+arg+');'
 def host(n,arg='recomp_context* ctx'):return decl('hle_'+n,'extern "C" ',arg)
 early=[host('load_segment','int32_t seg_idx'),host('osCreateThread'),host('osStartThread')]
 lines=['#include "recomp.h"','','#include <cstdio>','#include <cstdint>',*early,'','','#ifdef __cplusplus','extern "C" {','#endif','']
 lines.extend(decl(n.decode()) for n in core)
 lines.append('')
 lines.extend(decl(n.decode(),'RECOMP_FUNC ') for n in game)
 lines.extend(['#ifdef __cplusplus','}','#endif','','','',*early,host('dma_request'),host('submit_frame'),host('osViSwapBuffer','uint32_t fb_vram')])
 lines.extend(decl(n.decode()) for n in extra)
 lines.append('')
 lines.extend(decl(n.decode()) for n in calls)
 lines.extend(['','',decl('func_%08X'%leaf),''])
 return '\n'.join(lines).encode()


