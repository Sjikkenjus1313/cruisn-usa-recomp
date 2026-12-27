# SPDX-License-Identifier: MIT
"""Local layout provider. Host policies stay distinct from ROM evidence."""
from pathlib import Path as P
import hashlib,json,math,collections
def sha(b):return hashlib.sha256(b).hexdigest()
def need(v,label):
 if not v:raise ValueError(label)
def get(p,h):
 need(p.is_file() and not p.is_symlink(),'input')
 b=p.read_bytes();need(sha(b)==h,'digest '+p.name);return b
def put(p,b):
 with p.open('xb') as f:f.write(b)
def word(v):return sha(v.to_bytes(4,'big'))
def sha256_round_constants():
 # Fractional parts of the cube roots of the first 64 primes, using integer arithmetic.
 primes=[];p=2
 while len(primes)<64:
  if all(p%q for q in primes if q*q<=p):
   primes.append(p)
   lo,hi=0,1<<36
   while hi-lo>1:
    mid=(lo+hi)//2
    if mid**3<=p<<96:lo=mid
    else:hi=mid
   yield lo&0xffffffff
  p+=1
def encode(b):
 need(all(c in (9,10,13) or 32<=c<127 for c in b),'non-text input')
 return b'"'+b.replace(b'\\',b'\\\\').replace(b'"',b'\\"').replace(b'\n',b'\\n').replace(b'\t',b'\\t').replace(b'\r',b'\\r')+b'"'
def build(rom,kit,prior,dest):
 from flow import candidates
 r=json.loads(get(prior/'receipt.json','87290af568d37354d8c2b23b82b9a56953171a5edef7057dcbe91fbec0a14e3f'))
 need(r['status']=='HOLD' and not r['distribution_clearance'] and not r['game_build'],'guard')
 raw=get(rom,r['rom'])
 before=get(prior/'local.h',r['header'])
 sel=json.loads(get(kit/'selectors.json','10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 plan=json.loads(get(kit/'text-plan.json','bb1f46efd3cb86b82f27dc447dc195d3ed7362e0f235585a6b70d202de2f9419'))
 wanted=collections.defaultdict(list)
 for a in r['held']:wanted[sel[a][0]].append(a)
 proof={};extra={};texts=[]
 def add(v,category,rule):
  for a in wanted.pop(word(v),[]):
   _,prefix,upper,suffix,h=sel[a]
   token=prefix+format(v,'08X' if upper else '08x')+suffix
   need(sha(token.encode())==h,'token spelling')
   extra[a]='#define '+a+' '+token+'\n'
   proof[a]=[category,rule]
 for alias,q in sorted(plan.items()):
  i=q['offset'];n=q['length'];b=raw[i:i+n]
  need(0x5ea10<=i<i+n<0x5ea10+0x20700 and raw[i+n]==0 and raw.count(b+b'\0')==1,'text extent')
  need(sha(b)==q['digest'] and sha(encode(b))==q['literal'],'text')
  texts.append(b'#define '+alias.encode()+b' '+encode(b)+b'\n')
  add(0x80025c80+i-0x5ea10,'ROM string',alias)
 # Three adjacent float fields in three independent host readers.
 anchor='533151815a7193eda149d95c4fc10b867c63b8a5eeb7be55246b7b6641d2e61d'
 seen=set()
 for v,kind,pcs in candidates(raw):
  if kind=='constant' and word(v)==anchor:seen.add((v,tuple(pcs)))
 need(len(seen)>=2,'position base')
 v=min(seen)[0]
 for axis in (1,2):add(v+axis*4,'ROM base and host layout','position float '+str(axis))
 for i,v in enumerate(sha256_round_constants()):add(v,'standard constant','SHA-256 round '+str(i))
 # Frozen host memory convention. These are host layout decisions, not recovered ROM bytes.
 top=0x80000000+(4<<20)
 for count in (8,7,5,2,1):add(top-count*4,'host ABI','RAM top minus words '+str(count))
 page=4096;bank=top-64*page
 for name,offset in [('bank',0),('driver',page),('context',page+128),('table',page+256),('samples',2*page)]:
  add(bank+offset,'host audio scratch',name)
 header=before+''.join(extra[k] for k in sorted(extra)).encode()
 text=b''.join(texts)
 counts=dict(collections.Counter(v[0] for v in proof.values()))
 missing=sorted(a for group in wanted.values() for a in group)
 defs=header.decode().splitlines()
 need(len(set(l.split()[1] for l in defs))==len(defs)==len(sel)-len(missing),'coverage')
 r.update(header=sha(header),held=missing,resolved=len(defs),layout=counts,text_sha256=sha(text),local_text=len(texts))
 dest.mkdir(mode=0o700)
 for n,data in [('local.h',header),('text.h',text),('layout.json',json.dumps(proof,sort_keys=True).encode()),('HOLD',b'Private preparation only.\n'),('receipt.json',json.dumps(r,sort_keys=True,indent=2).encode())]:put(dest/n,data)
 print(counts,len(missing))
if __name__=='__main__':
 import sys
 build(*(P(x) for x in sys.argv[1:]))

