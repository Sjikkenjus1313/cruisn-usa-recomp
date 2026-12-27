# SPDX-License-Identifier: MIT
"""Resolve a private input preparation stage, with no fallback source access."""
import hashlib,json,os,sys,tempfile,collections,re
from pathlib import Path as P
from flow import candidates
def sha(b):return hashlib.sha256(b).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
def get(p,h):
 need(p.is_file() and not p.is_symlink(),'bad input')
 b=p.read_bytes();need(sha(b)==h,'digest '+p.name);return b
from flow import regions
import struct
def branch_candidates(rom,pending):
 def match(v):return v>>24==128 and sha(v.to_bytes(4,'big')) in pending
 seen=set();hits=collections.defaultdict(set)
 def walk(pc,stop,regs,budget,branches,redirect=None):
  if budget<=0 or pc>=stop or not regs:return
  key=(pc,tuple(sorted(regs.items())),branches,redirect)
  if key in seen:return
  seen.add(key)
  w=struct.unpack_from('>I',rom,pc)[0]
  op=w>>26;s=w>>21&31;t=w>>16&31;d=w>>11&31;f=w&63
  imm=w&65535;offset=imm-((imm&32768)<<1)
  a=regs.get(s) if s else 0;b=regs.get(t) if t else 0
  dst=None;v=None;target=None
  if op in (4,5,6,7,20,21,22,23):
   if redirect or branches>=2:return
   tgt=pc+4+offset*4
   if s!=t or op not in (4,5,20,21):decision=None
   else:decision=op in (4,20)
   if pc<tgt<stop and decision is not False:
    walk(pc+4,stop,regs.copy(),budget-1,branches+1,tgt)
   if decision is not True:
    walk(pc+(8 if op>=20 else 4),stop,regs.copy(),budget-1,branches+1)
   return
  if op in (8,9,12,13,14,24,25):
   dst=t
   if a is not None:v=(a|imm) if op==13 else (a&imm) if op==12 else (a^imm) if op==14 else a+offset
  elif op==15:dst=t;v=imm<<16
  elif op==0:
   if f in (8,9,12,13):return
   dst=d
   if a is not None and b is not None:
    if f in (32,33,44,45):v=a+b
    if f in (34,35,46,47):v=a-b
    if f==37:v=a|b
  elif op in (*range(32,47),49,53,55,57,61,63):
   if a is not None and match(a+offset):hits[a+offset].add((start,pc))
   if op in (*range(32,40),55):dst=t
  elif op in (10,11):dst=t
  elif op in (16,17,18) and s!=8:
   if s in (0,1,2):dst=t
  else:return
  if dst:
   regs.pop(dst,None)
   if v is not None:
    regs[dst]=v&0xffffffff
    if match(regs[dst]):hits[regs[dst]].add((start,pc))
  walk(redirect or pc+4,stop,regs,budget-1,branches)
 for first,size in regions:
  for start in range(first,first+size,4):
   v=struct.unpack_from('>I',rom,start)[0]
   if v>>21==480 and v>>8&255==128 and v>>16&31:walk(start+4,first+size,{v>>16&31:(v&65535)<<16},40,0)
 for v,paths in sorted(hits.items()):yield v,'branch endpoints',min(paths)
def bind(rom,selectors,stage,dest):
 os.umask(0o077)
 need(not dest.exists() and not dest.is_symlink(),'occupied')
 need((stage/'HOLD').is_file(),'missing guard')
 prior=stage/'bindings'
 receipt=json.loads(get(prior/'receipt.json','c8bdca7d2e1a527d77d387abbf3b6dbea6703ff5e89c395f7790498a627fdcce'))
 need(receipt['status']=='HOLD' and receipt['distribution_clearance'] is False and not receipt['game_build'],'guard')
 header=get(prior/'local.h',receipt['header'])
 sel=json.loads(get(selectors,'10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 need(rom.stat().st_size==8388608,'ROM size')
 b=get(rom,receipt['rom'])
 wanted=collections.defaultdict(list)
 for a in receipt['held']:wanted[sel[a][0]].append(a)
 lines={};proof={}
 for fallthrough in [False,True,2]:
  for val,kind,pcs in (branch_candidates(b,wanted) if fallthrough==2 else candidates(b,fallthrough)):
   h=sha(val.to_bytes(4,'big'))
   if h not in wanted:continue
   for a in wanted.pop(h):
    _,prefix,upper,suffix,digest=sel[a]
    spelling=prefix+format(val,'08X' if upper else '08x')+suffix
    need(sha(spelling.encode())==digest,'spelling')
    lines[a]='#define '+a+' '+spelling+'\n'
    proof[a]=dict(kind=kind,offsets=pcs,conditional=bool(fallthrough),digest=digest)
 header+=''.join(lines[a] for a in sorted(lines)).encode()
 missing=sorted(a for aliases in wanted.values() for a in aliases)
 defs={}
 for l in header.decode().splitlines():
  directive,a,t=l.split()
  need(directive=='#define' and a not in defs and sha(t.encode())==sel[a][-1],'header')
  defs[a]=t
 need(set(defs).isdisjoint(missing) and set(defs)|set(missing)==set(sel),'coverage')
 receipt.update(header=sha(header),held=missing,decoded=len(lines),resolved=len(defs),status='HOLD',game_build=False,distribution_clearance=False)
 get(rom,receipt['rom'])
 dest.mkdir(mode=0o700)
 for n,data in [('local.h',header),('flow.json',json.dumps(proof,sort_keys=True).encode()),('HOLD',b'No game build or distribution.\n'),('receipt.json',json.dumps(receipt,sort_keys=True,indent=2).encode())]:
  with (dest/n).open('xb') as f:f.write(data)
 print('resolved',len(defs),'missing',len(missing),'new',len(lines),'conditional',sum(p['conditional'] for p in proof.values()))
if __name__=='__main__':bind(*(P(x) for x in sys.argv[1:]))

