# SPDX-License-Identifier: MIT
"""Private compatibility profile. No saved trace, guest code or absolute binding table consumed."""
import hashlib,json,struct
from pathlib import Path as P
def sha(b):return hashlib.sha256(b).hexdigest()
def need(v,label):
 if not v:raise ValueError(label)
def checked(p,h):
 need(p.is_file() and not p.is_symlink(),'input')
 b=p.read_bytes();need(sha(b)==h,p.name);return b
def put(p,b):
 with p.open('xb') as f:f.write(b)
def align(n):return (n+15)&~15
# Unordered size classes from the frozen host. No ordering or allocator trace is shipped.
CORE={24:1,72:3,320:1,672:1,800:1,1600:1,2048:40,3328:3,24576:2}
PLAYER={28:1,32:73,76:1,80:24,96:2,1568:1,5280:1}
def footprint(classes,count):
 need(sum(classes.values())==count and all(n>0 and c>0 for n,c in classes.items()),'allocation profile')
 return sum(align(n)*c for n,c in classes.items())
def calculate(start,limit,rom,layout):
 from provider import audio,resolve_audio
 need(start%16==0 and limit-start==0x41400,'heap bounds')
 need(all(layout[k]==v for k,v in audio(rom).items()),'sequence layout')
 bank_count,bank_bytes=struct.unpack_from('>I8xI',rom,0x5c40d0+12)
 need(bank_count==100 and bank_bytes==60104,'bank header')
 core=start+footprint(CORE,53)
 bank=core+footprint(PLAYER,156-53)
 # Host reservation includes workspace beyond the ROM bank payload.
 reservation=64352
 need(align(bank_bytes)<=reservation and not reservation%16,'bank reservation')
 table,preload,stream=resolve_audio(bank+reservation,layout,layout['anchor_hashes'])
 # Frozen stream request, then one observed additional alignment unit.
 end=stream+align(29000)+16
 need(start<core<bank<table<preload<stream<end<=limit and limit-end==6496,'stream bounds')
 return {'synth cursor':core,'bank cursor':bank,'sequence base':table,'preload base':preload,'stream base':stream,'stream cursor':end}
def extend(rom,kit,prior,dest):
 r=json.loads(checked(prior/'receipt.json','cbc2fd2096502806ce91c8c4887357184bd0bbc8d4e8f0601bbe769fb861e9a2'))
 need(r['status']=='HOLD' and not r['distribution_clearance'] and not r['game_build'],'guard')
 raw=checked(rom,r['rom'])
 selectors=json.loads(checked(kit/'selectors.json','10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 header=checked(prior/'local.h',r['header'])
 defs={a:s for _,a,s in (l.split() for l in header.decode().splitlines())}
 def reference(a):
  token=defs[a];need(sha(token.encode())==selectors[a][-1],'heap anchor')
  return int(token[2:10],16)
 start=reference('E9_BIND_399893A791A6BAF11C00')
 need(start==reference('E9_BIND_91407AD7E7F2E655B6B3'),'heap identity')
 layout=json.loads(checked(prior/'audio-layout.json','0076f047b8ef9973189b159850761f3d4b9fcd6ba354b134d4a7e4698cc002f8'))
 outputs=calculate(start,0x80000000+(4<<20),raw,layout)
 byhash={sha(v.to_bytes(4,'big')):(k,v) for k,v in outputs.items()}
 proof={};pending=[]
 for a in r['held']:
  h,prefix,upper,suffix,expected=selectors[a]
  if h not in byhash:pending.append(a);continue
  role,v=byhash.pop(h)
  spelling=prefix+format(v,'08X' if upper else '08x')+suffix
  need(sha(spelling.encode())==expected and a not in defs,'spelling')
  header+=('#define '+a+' '+spelling+'\n').encode()
  proof[a]=role
 need(not byhash and len(pending)==9 and len(defs)+len(proof)==185,'binding count')
 r.update(header=sha(header),held=pending,resolved=len(defs)+len(proof),heap_policy=proof,heap_policy_clearance=False)
 layout.update(placement='private compatibility profile',release='HOLD',independent_rom_placement=False)
 dest.mkdir(mode=0o700)
 for n,data in [('local.h',header),('audio-layout.json',json.dumps(layout,sort_keys=True).encode()),('receipt.json',json.dumps(r,indent=2,sort_keys=True).encode())]:put(dest/n,data)
 print('private host layout matches',len(proof),'pending',len(pending))
if __name__=='__main__':
 import sys
 extend(*(P(x) for x in sys.argv[1:]))

