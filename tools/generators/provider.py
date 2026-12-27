# SPDX-License-Identifier: MIT
"""Offline host-layout extension. No fallback values or release action."""
from pathlib import Path as P
import json,hashlib,struct,collections
def need(v,reason):
 if not v:raise ValueError(reason)
def digest(b):return hashlib.sha256(b).hexdigest()
def get(p,h):
 need(p.is_file() and not p.is_symlink(),'input')
 b=p.read_bytes();need(digest(b)==h,p.name);return b
def put(p,b):
 with p.open('xb') as f:f.write(b)
def word(v):return digest(v.to_bytes(4,'big'))
PAGE=256
NOTE=9*PAGE
MIRRORS=((0,512),(0x6f0,16),(0x720,32))
COURSE=0x74e
def save_fields(start,second):
 need(start+NOTE==second and 0x80000000<start<second+NOTE<=0x80400000,'note extent')
 need(all(0<=o<o+n<=NOTE for o,n in MIRRORS) and COURSE<NOTE,'field extent')
 return {'left guard':start-1,'first mirror':start+MIRRORS[1][0],'second mirror':start+MIRRORS[2][0],'resume field':second+COURSE}
def audio(rom):
 # Descriptor offsets, field widths and preload cutoff belong to this revision.
 bank=0x72ad50
 count=struct.unpack_from('>H',rom,bank+14)[0]
 size=struct.unpack_from('>I',rom,bank+24)[0]
 need(count==173 and size==count*16,'sequence header')
 data=bank+32+size
 span=used=tracks=0
 for i in range(count):
  c,mode,flags,n,offset,ptr=struct.unpack_from('>HBBIII',rom,bank+32+i*16)
  need(c and n and offset==span and data+offset+n<=len(rom) and not ptr,'sequence extent')
  span+=n
  if i<159:
   need(mode==0 and flags==0 and c*20<=n,'preload row')
   used=((used+c*12+7)&~7)+n;tracks+=c
 need(tracks==169 and used==8496,'preload layout')
 return dict(count=count,descriptors=size,preload=used,tracks=tracks,preload_rows=159,stream_delta=size+used)
def resolve_audio(base,layout,hashes):
 # Only a verified table address can enable the two dependent bindings.
 derived=(base,base+layout['descriptors'],base+layout['stream_delta'])
 need([word(v) for v in derived]==list(hashes),'unverified audio placement')
 return derived
def extend(rom,kit,prior,dest):
 r=json.loads(get(prior/'receipt.json','e5c422833c3f16c89a7c90cecd200a04fcbf83524fe11b3f709ee999ecb87dbf'))
 need(r['status']=='HOLD' and not r['game_build'] and not r['distribution_clearance'],'HOLD')
 header=get(prior/'local.h',r['header'])
 sel=json.loads(get(kit/'selectors.json','10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 raw=get(rom,r['rom']);layout=audio(raw)
 defs={a:x for _,a,x in (l.split() for l in header.decode().splitlines())}
 def existing(a):
  x=defs[a]
  need(digest(x.encode())==sel[a][-1] and x.startswith(('0x','0X')),'anchor')
  return int(x[2:10],16)
 fields=save_fields(existing('E9_BIND_1E1B685692D80F20DCE6'),existing('E9_BIND_5CD4153F571777DE257D'))
 matches={word(v):(label,v) for label,v in fields.items()}
 remaining=[];proof={}
 for a in r['held']:
  h,prefix,upper,suffix,expected=sel[a]
  if h not in matches:remaining.append(a);continue
  label,v=matches.pop(h)
  spelling=prefix+format(v,'08X' if upper else '08x')+suffix
  need(a not in defs and digest(spelling.encode())==expected,'spelling')
  header+=('#define '+a+' '+spelling+'\n').encode()
  proof[a]=label
 need(not matches and len(remaining)==15,'layout incomplete')
 hashes=['1abab8800d4592f0496c551f07ca8dd3d7cbfd064678b67e42501ea1cc5b5896','e8ec6b19ed35dc98ed92a83eba4500855f43d405dc272c7e8431bcec5c92c934','89e19cdc541e5e65c6745cbf70d78e2a1153c2a7470ec9a10df5cbe9323f654b']
 need(set(hashes)<={sel[a][0] for a in remaining},'anchor state')
 layout.update(anchor_hashes=hashes,placement='HOLD')
 r.update(held=remaining,resolved=len(defs)+len(proof),header=digest(header),save_layout=proof)
 dest.mkdir(mode=0o700)
 for n,b in [('receipt.json',json.dumps(r,sort_keys=True,indent=2).encode()),('local.h',header),('audio-layout.json',json.dumps(layout,sort_keys=True).encode())]:put(dest/n,b)
 print('resolved',r['resolved'],'pending',len(remaining))
if __name__=='__main__':
 import sys
 extend(*(P(q) for q in sys.argv[1:]))

