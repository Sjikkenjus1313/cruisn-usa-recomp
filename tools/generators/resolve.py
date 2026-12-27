# SPDX-License-Identifier: MIT
"""Refine a private stage with references from its newly generated frontend."""
from bootstrap import *
import re,collections
def refine(stage,selectors,dest):
 sel=json.loads(get(selectors,selhash))
 rep=json.loads((stage/'receipt.json').read_text())
 require(rep['status']=='HOLD' and rep['distribution_clearance'] is False and rep['rom']==romhash,'receipt')
 prior=get(stage/'local.h',rep['header'])
 wanted=collections.defaultdict(list)
 for a in rep['held']:wanted[sel[a][0]].append(a)
 evidence={};lines=[]
 front=stage/'frontend'
 for p in sorted(front.rglob('*')):
  if p.suffix not in ('.c','.cpp','.h','.inc'):continue
  b=p.read_bytes()
  for m in re.finditer(rb'\b(?:0x|func_)(80[0-9a-fA-F]{6})(?:[uUlL]*)\b',b):
   k=sha(bytes.fromhex(m[1].decode()))
   if k not in wanted:continue
   for a in wanted.pop(k):
    _,pre,upper,post,h=sel[a]
    x=m[1].decode()
    s=pre+(x.upper() if upper else x.lower())+post
    require(sha(s.encode())==h,'reference')
    lines.append('#define '+a+' '+s+'\n')
    evidence[a]=[p.relative_to(front).as_posix(),m.start(),sha(b)]
 more=''.join(lines).encode()
 rep['held']=sorted(a for group in wanted.values() for a in group)
 rep['frontend_matches']=len(lines)
 rep['header']=sha(prior+more)
 dest.mkdir(mode=0o700)
 put(dest/'local.h',prior+more)
 put(dest/'receipt.json',json.dumps(rep,indent=2).encode())
 put(dest/'proof.json',json.dumps(evidence).encode())
 print(len(lines),len(rep['held']))
if __name__=='__main__':refine(*(P(x) for x in sys.argv[1:]))

