# SPDX-License-Identifier: MIT
"""Local compatibility expressions. Alignment is a host policy, not a rights finding."""
import json,hashlib,struct
def sha(b):return hashlib.sha256(b).hexdigest()
def need(v,why):
 if not v:raise ValueError(why)
def checked(p,h):
 need(p.is_file() and not p.is_symlink(),'regular input required')
 b=p.read_bytes();need(sha(b)==h,p.name);return b
def put(p,b):
 with p.open('xb') as f:f.write(b)
def anchor(raw,off,delta):
 ops=struct.unpack_from('>'+str(delta+1)+'I',raw,off)
 first,last=ops[0],ops[-1]
 reg=(first>>16)&31
 need(first>>21==480 and reg!=0 and last>>26==9 and ((last>>21)&31)==reg,'address pair')
 for idx,ins in enumerate(ops[1:-1],1):
  op=ins>>26
  if op==0 and ins&63 in (8,9):
   need(idx==delta-1 and (ins&63==8 or ((ins>>11)&31)!=reg),'delay slot')
   continue
  need(op in (0,9,15) and (op or (ins&63) not in (8,9)),'unexpected path')
  dst=(ins>>(11 if op==0 else 16))&31
  need(dst!=reg,'overwritten register')
 return ((first&65535)<<16)+(last&65535)-2*(last&32768)
def bounds(raw):
 start=anchor(raw,4096,2)
 following=anchor(raw,4136,3)
 end=anchor(raw,4508,3)
 granule=following-start
 need(granule==256 and start==0x80100000+0x3c860 and start<following<end<0x80400000,'boot layout')
 # One private representation of the recorded inclusive guard and zero-pointer fallback.
 page=start&~4095
 upper=(start&-granule)+granule-4
 frame=end&-granule
 need(page<=start<=upper<following<frame<=end,'host layout')
 return {'callback minimum':page,'callback maximum':upper,'framebuffer fallback':frame}
def extend(rom,kit,prior,dest):
 r=json.loads(checked(prior/'receipt.json','688ff774701e2cd6b7352f0e58ec6ac6fd48c65fab2171023ebade237ec067be'))
 need(r['status']=='HOLD' and not any(r[k] for k in ['game_build','distribution_clearance','heap_policy_clearance']),'guard')
 header=checked(prior/'local.h',r['header'])
 sel=json.loads(checked(kit/'selectors.json','10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'))
 model=bounds(checked(rom,r['rom']))
 targets={sha(v.to_bytes(4,'big')):(k,v) for k,v in model.items()}
 pending=[];matches={}
 for a in r['held']:
  h,prefix,upper,suffix,expected=sel[a]
  if h not in targets:pending.append(a);continue
  role,v=targets.pop(h)
  token=prefix+format(v,'08X' if upper else '08x')+suffix
  need(sha(token.encode())==expected,'binding')
  matches[a]=role
  header+=('#define '+a+' '+token+'\n').encode()
 need(not targets and len(pending)==6,'layout mismatch')
 r.update(header=sha(header),held=pending,resolved=r['resolved']+len(matches),bounds_policy=matches,bounds_policy_clearance=False,independent_bounds_provenance=False)
 dest.mkdir(mode=0o700)
 put(dest/'receipt.json',json.dumps(r,sort_keys=True,indent=2).encode())
 put(dest/'local.h',header)
 put(dest/'HOLD',b'Private host assumptions. Release blocked.\n')
 print('private bounds',len(matches),'pending',len(pending))
if __name__=='__main__':
 from pathlib import Path
 import sys
 extend(*(Path(q) for q in sys.argv[1:]))

