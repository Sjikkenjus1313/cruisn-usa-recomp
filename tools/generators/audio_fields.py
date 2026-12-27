# SPDX-License-Identifier: MIT
"""Revision-specific structural proof of two linked audio fields."""
import hashlib,json,struct,collections
def sha(x):return hashlib.sha256(x).hexdigest()
def need(v):
 if not v:raise ValueError('audio field proof failed')
def op(q):return q>>26
def s(q):return q>>21&31
def t(q):return q>>16&31
def offset(q):return (q&65535)-2*(q&32768)
def prior(w,i,reg,limit):
 if not reg:return
 for j in range(i-1,max(i-limit-1,0),-1):
  q=w[j];a=op(q)
  if a in (1,2,3,4,5,6,7,16,17,20,21,22,23) or a==0 and q&63 in (8,9):return
  if a in (40,41,42,43,46,49,57):continue
  if (q>>11&31 if not a else t(q))==reg:return j
def literal(w,i):
 if i is None or op(w[i])!=9:return
 j=prior(w,i,s(w[i]),5)
 if j and op(w[j])==15:return ((w[j]&65535)<<16)+offset(w[i])
def find(raw):
 w=struct.unpack_from('>'+str(0x3c860//4)+'I',raw,4096)
 init=collections.defaultdict(list);reads=collections.defaultdict(list)
 for i in range(20,len(w)):
  q=w[i]
  if op(q) not in (35,43) or offset(q) not in range(4,128,4):continue
  j=prior(w,i,s(q),6)
  if not j or op(w[j])!=35:continue
  if op(q)==43:
   table=literal(w,prior(w,i,t(q),4))
   cell=literal(w,prior(w,j,s(w[j]),14))
   if table is None or cell is None or offset(w[j]):continue
   for k in range(j-1,j-14,-1):
    if op(w[k])!=43 or s(w[k])!=s(w[j]) or offset(w[k]):continue
    base=literal(w,prior(w,k,t(w[k]),5))
    if base and prior(w,k,s(w[k]),14)==prior(w,j,s(w[j]),14):
     init[cell,base,table,offset(q)].append((k,j,i))
    break
  else:
   k=prior(w,j,s(w[j]),7)
   if not k or op(w[k])!=35:continue
   l=prior(w,k,s(w[k]),4)
   if l and op(w[l])==15:
    cell=((w[l]&65535)<<16)+offset(w[k])
    reads[cell,offset(w[j]),offset(q)].append((k,j,i))
 results=[]
 for (cell,base,table,u),stores in init.items():
  if len(stores)!=2:continue
  for (slot,field,v),loads in reads.items():
   if cell==slot and u==field and len(loads)>=3:
    results.append((cell,base,table,u,v,stores,loads))
 need(len(results)==1)
 return results[0]

def apply(rom,kit,folder):
 raw=rom.read_bytes()
 r=json.loads((folder/'receipt.json').read_bytes())
 need(sha(raw)==r['rom']=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(r['status']=='HOLD' and r['resolved']==189 and len(r['held'])==5)
 need(not any(r[k] for k in ('game_build','distribution_clearance','field_clearance','private_position_test','private_matches')))
 cell,base,table,u,v,stores,loads=find(raw)
 spec=(kit/'constraints.json').read_bytes();selectors=(kit/'selectors.json').read_bytes()
 need(sha(spec)=='f17588bfd23358328ac1d689387ce0346bd8dcb0d54feeb1351e36fb9eb029c0')
 need(sha(selectors)=='10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e')
 head=(folder/'local.h').read_bytes();need(sha(head)==r['header'])
 defs={n:int(z[2:10],16) for _,n,z in (x.split() for x in head.decode().splitlines()) if z.startswith(('0x','0X'))}
 for name,b,delta in [('audio_validator',base,u),('audio_table',table,v)]:
  alias,l,h,span=json.loads(spec)[name];value=b+delta
  need(alias in r['held'] and alias not in defs and defs[l]==b and b<value<defs[h])
  if name=='audio_validator':need(cell==defs[h])
  digest,prefix,upper,suffix,expected=json.loads(selectors)[alias]
  token=prefix+format(value,'08X' if upper else '08x')+suffix
  need(sha(value.to_bytes(4,'big'))==digest and sha(token.encode())==expected)
  head+=('#define '+alias+' '+token+'\n').encode()
  r['held'].remove(alias);r['resolved']+=1;r['profile_free_matches']+=1
 r.update(header=sha(head),audio_proof=dict(source='ROM',initializers=stores,consumers=loads))
 (folder/'local.h').write_bytes(head)
 (folder/'receipt.json').write_text(json.dumps(r,sort_keys=True,indent=2))
