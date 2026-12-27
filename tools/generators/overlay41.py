# SPDX-License-Identifier: MIT
"""Target-local overlay preparation. No private units or historical recipe as input."""
import re,hashlib,struct
def digest(b):return hashlib.sha256(b).hexdigest()
def need(v):
 if not v:raise ValueError('overlay contract mismatch')
label=re.compile(rb'(?m)^[ \t]*(L_[A-Fa-f0-9]+):')
jump=re.compile(rb'goto (L_\w+)')
def locate(raw,lines,name):
 pc=int(name[2:],16)
 off=0x3e6f0+pc-0x80025c80
 need(0x3e6f4<=off<0x5b000 and not off%4)
 branch,slot=struct.unpack_from('>II',raw,off-4)
 need(branch>>26 in (4,5,6,17))
 dest=pc+4*((branch&65535)-2*(branch&32768))
 target=('goto L_%08X;'%dest).encode()
 op=slot>>26;rs=slot>>21&31;rt=slot>>16&31;rd=slot>>11&31
 need(op in (9,10,15) or op==0 and slot&63 in (0,33,37))
 expected=[r for r in ((rt,rs) if op else (rd,rs,rt)) if r]
 options=[]
 for i,line in enumerate(lines):
  if i<1 or target not in line:continue
  stmt=lines[i-1].strip()
  regs=[int(x) for x in re.findall(rb'ctx->r(\d+)',stmt)]
  nums=[int(x,0) for x in re.findall(rb'(?<![\w])(0x[0-9a-fA-F]+|[0-9]+)',stmt)]
  if regs!=expected or op and slot&65535 not in nums:continue
  if not op and slot&63==0 and slot>>6&31 not in nums:continue
  options.append(i)
 need(len(options)==1)
 return options[0]
def repair(raw,orig):
 lines=orig.splitlines()
 added={}
 for name in sorted(set(jump.findall(orig))-set(label.findall(orig))):
  i=locate(raw,lines,name)
  need(i not in added)
  added[i]=name
 out=[]
 for i,line in enumerate(lines):
  out.append(line)
  if i in added:
   slot=lines[i-1]
   # One self-increment must execute just once on normal fallthrough.
   if b'ADD32' in slot:
    dest=re.search(rb'ctx->r\d+',slot)
    if dest and slot.count(dest[0])==2:
     out.append(slot.replace(b'ADD32',b'SUB32'))
   out.extend([added[i]+b':;',slot])
 return b'\n'.join(out),len(added)

def header():
 return b"""#include <cmath>
#include <cstdio>
#include <cstdint>
#include "recomp.h"
#include "funcs.h"
uint32_t g_cur_seg2_fn=0, g_prev_seg2_fn=0;
extern "C" int32_t stage99yb_pause_fb(uint8_t*,int32_t);
extern "C" void stage99v_resume_tick(uint8_t*);
"""
def body(raw,index,original):
 lines=original.splitlines()
 if index==102:
  lines.insert(10,b'    ctx->r2 = stage99yb_pause_fb(rdram, (int32_t)ctx->r2);')
 if index==108:lines.insert(1,b'    stage99v_resume_tick(rdram);')
 text,missing=repair(raw,b'\n'.join(lines))
 labels=label.findall(text)
 need(len(set(labels))==len(labels) and not set(jump.findall(text))-set(labels))
 fields=['r'+str(r) for r in (*range(16,24),29,30)]+['f%d.u64'%r for r in range(20,32,2)]
 registers=[('ctx->'+f).encode() for f in fields]
 save=b'    const uint64_t saved_state[] = {'+b', '.join([b'(uint64_t)(int64_t)(int32_t)'+r for r in registers[:10]]+registers[10:])+b'};'
 same=b' && '.join(x+b' == saved_state[%d]'%j for j,x in enumerate(registers[:10]))
 restore=b'    auto restore_state = [&]() { if ('+same+b') return; '+b' '.join(x+b' = saved_state[%d];'%j for j,x in enumerate(registers))+b' };'
 lines=text.splitlines()
 prefix=[lines[0],save,restore,b'    unsigned visits = 0;']
 if index>=5:
  suffix=re.search(rb'func_([a-fA-F0-9]{8})\(',lines[0])
  need(suffix)
  prefix.append(b'    g_prev_seg2_fn = g_cur_seg2_fn; g_cur_seg2_fn = 0x'+suffix[1]+b'u;')
 out=[]
 for l in lines[1:]:
  if b'uint32_t' in l and b'ctx->r25' in l:
   m=re.match(rb'^(\s*)uint32_t\s+(\w+)\s*=(.*)$',l)
   if m:
    prefix.append(b'    uint32_t '+m[2]+b' = 0;')
    l=m[1]+m[2]+b' ='+m[3]
  if index==24 and l.strip()==b'break;':l=b'return;'
  if l.strip()==b'return;':l=b'    { restore_state(); return; }'
  out.append(l)
  if label.match(l):out.append(b'    if (++visits > 100000u) { restore_state(); return; }')
 return b'\n'.join(prefix+out),missing,len(labels)
def generate(raw,source):
 need(digest(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(digest(source)=='cfc1a6b8d6a7dd0fc2f56491cf651779ba8c0d76045a88f3cd94be2faeee73f2')
 segments=re.split(rb'(?m)(?=^RECOMP_FUNC void )',source)
 need(not segments[0].strip() and len(segments)==321)
 functions=[body(raw,i,b.rstrip()) for i,b in enumerate(segments[1:])]
 need(sum(row[1] for row in functions)==23 and sum(row[2] for row in functions)==1844)
 return header()+b'\n\n'.join(x[0] for x in functions)+b'\n'


