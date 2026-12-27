# SPDX-License-Identifier: MIT
"""Check held field constraints. Explicit private input is for equivalence testing only."""
import hashlib,json,struct
from pathlib import Path as P
def sha(b):return hashlib.sha256(b).hexdigest()
def require(ok,label):
 if not ok:raise ValueError(label)
def checked(p,h):
 require(p.is_file() and not p.is_symlink(),'missing or linked input')
 b=p.read_bytes();require(sha(b)==h,'digest mismatch '+p.name);return b
def put(p,b):
 with p.open('xb') as f:f.write(b)
def derive(spec,known,selectors,bank_size,indices):
 require(indices is None or set(indices)==set(spec),'field set')
 extra={};constraints={}
 for name,(alias,left,right,words) in sorted(spec.items()):
  def anchor(a):
   x=known[a];require(x.startswith(('0x','0X')) and sha(x.encode())==selectors[a][-1],'anchor spelling')
   return int(x[2:10],16)
  low=anchor(left)+(bank_size if name=='track_base' else 0)
  high=anchor(right)
  require(0x80000000<=low<high<=0x80400000 and not (low|high)&3 and high-low==4*words,'interval')
  constraints[name]={'field':alias,'anchors':[left,right],'word_span':words}
  if indices is None:continue
  index=indices[name]
  require(type(index) is int and 0<index<words,'index')
  value=low+index*4
  if name=='track_base':require(value+34*80<=high,'track extent')
  h,prefix,upper,suffix,digest=selectors[alias]
  require(sha(value.to_bytes(4,'big'))==h,'field digest')
  s=prefix+format(value,'08X' if upper else '08x')+suffix
  require(sha(s.encode())==digest and alias not in known,'value digest')
  extra[alias]=s
 return constraints,extra
def extend(rom,kit,prior,out,profile=None):
 r=json.loads(checked(prior/'receipt.json','0874b7dd520b364cfb0d548ab3f004523dd3e6d1ffeace0f81aabbc57c490f11'))
 require(r['status']=='HOLD' and not any(r[k] for k in ('game_build','distribution_clearance','bounds_policy_clearance','heap_policy_clearance')),'prior guard')
 header=checked(prior/'local.h',r['header'])
 known={a:t for _,a,t in (l.split() for l in header.decode().splitlines())}
 selectors=json.loads(checked(kit/'selectors.json','10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 spec=json.loads(checked(kit/'constraints.json','f17588bfd23358328ac1d689387ce0346bd8dcb0d54feeb1351e36fb9eb029c0'))
 require(set(known).isdisjoint(r['held']) and set(known)|set(r['held'])==set(selectors) and {q[0] for q in spec.values()}==set(r['held']),'scope')
 bank_size=struct.unpack_from('>I',checked(rom,r['rom']),0x5c40d0+24)[0]
 indices=None
 if profile is not None:
  obj=json.loads(checked(profile,'5891ff2f350b9b850431e97bc1de05f77aab084476d5fc687b20ca45dc27e175'))
  require(obj['status']=='HOLD','profile guard')
  indices=obj['word_indices']
 intervals,extra=derive(spec,known,selectors,bank_size,indices)
 r.update(private_position_test=profile is not None,private_matches=len(extra),field_clearance=False,profile_free_matches=len(known),standalone_game=False)
 out.mkdir(mode=0o700)
 put(out/'local.h',header)
 if profile is not None:
  require(set(extra)==set(r['held']),'missing fields')
  comparison=header+''.join('#define '+a+' '+s+'\n' for a,s in sorted(extra.items())).encode()
  r['test_digest']=sha(comparison)
  put(out/'private-test.h',comparison)
 put(out/'constraints.json',json.dumps(intervals,sort_keys=True).encode())
 put(out/'receipt.json',json.dumps(r,sort_keys=True,indent=2).encode())
 print('HOLD, pending',len(r['held']),'private test matches',len(extra))
if __name__=='__main__':
 import sys
 extend(*(P(q) for q in sys.argv[1:]))

