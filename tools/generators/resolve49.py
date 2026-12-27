# SPDX-License-Identifier: MIT
import json
from boot49 import need,sha,find
import device49,track49
def update(raw,head,receipt,profile,formats):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(profile)=='f17588bfd23358328ac1d689387ce0346bd8dcb0d54feeb1351e36fb9eb029c0')
 need(sha(formats)=='10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e')
 r=json.loads(receipt);spec=json.loads(profile);selectors=json.loads(formats)
 need(r['status']=='HOLD' and r['resolved']==191 and r['header']==sha(head))
 need(not any(r[k]for k in ('game_build','distribution_clearance','field_clearance','private_position_test','private_matches','standalone_game')))
 need(sorted(r['held'])==sorted(spec[k][0]for k in ('boot_state','pak_slot','track_base')))
 defs={n:int(z[2:10],16)for _,n,z in (x.split()for x in head.decode().splitlines())if z.startswith(('0x','0X'))}
 sp,boot=find(raw);slot,bounds,_,pak=device49.find(raw)
 _,l,h,_=spec['track_base']
 pool,track=track49.find(raw,defs[l],defs[h])
 for k,value in [('boot_state',sp),('pak_slot',slot),('track_base',pool)]:
  alias,l,h,_=spec[k]
  need(alias not in defs and defs[l]<value<defs[h])
  if k=='pak_slot':need(bounds==(defs[l],defs[h]))
  digest,prefix,upper,suffix,expected=selectors[alias]
  token=prefix+format(value,'08X' if upper else '08x')+suffix
  need(sha(value.to_bytes(4,'big'))==digest and sha(token.encode())==expected)
  head+=('#define '+alias+' '+token+'\n').encode()
  r['held'].remove(alias);r['resolved']+=1;r['profile_free_matches']+=1
 r.update(header=sha(head),track_proof=track,boot_proof=boot,pak_proof=pak,host_abi_clearance=False)
 return head,json.dumps(r,sort_keys=True,indent=2).encode()
