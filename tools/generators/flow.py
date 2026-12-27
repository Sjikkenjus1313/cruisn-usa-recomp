# SPDX-License-Identifier: MIT
"""Bounded address candidates from constant propagation in five ROM regions."""
import struct,hashlib
regions=[(0x7F110,0x1370),(0x5EA10,0x20700),(0x1000,0x3C860),(0x3D860,0xE70),(0x3E6F0,0x1C910)]
def candidates(rom,fallthrough=False):
 for start,size in regions:
  regs={};reset=False;discard=()
  for pc in range(start,start+size,4):
   w=struct.unpack_from('>I',rom,pc)[0]
   op=w>>26;s=w>>21&31;t=w>>16&31;d=w>>11&31
   imm=w&65535;off=imm-(imm&32768)*2;fn=w&63
   regs[0]=(0,())
   dst=None;val=None;proof=()
   if op==15:
    dst=t;val=imm<<16
   elif op in (8,9,12,13,14,24,25):
    dst=t
    if s in regs:
     a,proof=regs[s]
     if op==13:val=a|imm
     elif op==12:val=a&imm
     elif op==14:val=a^imm
     else:val=a+off
   elif op==0:
    dst=d
    if fn in (32,33,34,35,36,37,38,44,45,46,47) and s in regs and t in regs:
     a,x=regs[s];b,y=regs[t];proof=tuple(sorted(set(x+y)))
     if fn==36:val=a&b
     elif fn==37:val=a|b
     elif fn==38:val=a^b
     elif fn in (34,35,46,47):val=a-b
     else:val=a+b
    elif fn==0 and t in regs:
     a,proof=regs[t];val=a<<(w>>6&31)
   elif op in (26,27,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,48,49,52,53,55,56,57,60,61,63):
    if s in regs:
     a,chain=regs[s];address=(a+off)&0xffffffff
     if address>>24==128:yield address,'effective',chain+(pc,)
    if op in (26,27,32,33,34,35,36,37,38,39,48,52,55,56,60):dst=t
   elif op in (10,11):dst=t
   elif op in (16,17,18) and s in (0,1,2):dst=t
   elif op not in (1,2,3,4,5,6,7,16,17,18,20,21,22,23):regs.clear()
   if dst:
    regs.pop(dst,None)
    if val is not None and len(proof)<12:
     val&=0xffffffff
     regs[dst]=(val,proof+(pc,))
     if val>>24==128:yield val,'constant',proof+(pc,)
   if reset:regs.clear()
   for k in discard:regs.pop(k,None)
   discard=()
   reset=op in (1,2,3,4,5,6,7,20,21,22,23) or (op==0 and fn in (8,9)) or (op in (16,17,18) and s==8)
   if fallthrough:
    if op in (4,5,6,7) and not (op==4 and s==t):reset=False
    if op==3 or (op==0 and fn==9):
     discard=tuple(k for k in range(1,32) if k not in (*range(16,24),28,29,30))
     reset=False
   if op==3 or (op==1 and t>=16):regs.pop(31,None)

