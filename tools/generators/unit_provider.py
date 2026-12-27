# SPDX-License-Identifier: MIT
"""Local C++ compatibility pass for the pinned frontend. No historical source input."""
import re,hashlib
def sha(b):return hashlib.sha256(b).hexdigest()
def need(x):
 if not x:raise ValueError('dispatch input mismatch')
direct=re.compile(rb'(?m)^( +)func_(800[a-fA-F0-9]{5})\(rdram, ctx\);')
jump=re.compile(rb'(?m)^( +)gpr (jr_\w+) = (ctx->\w+);')
def adapt(b):
 def indirect(m):
  return m[1]+b'LOOKUP_FUNC(0x'+m[2]+b'u)(rdram, ctx);'
 b,n=direct.subn(indirect,b)
 pre=[m[1]+b'gpr '+m[2]+b' = 0;\n' for m in jump.finditer(b)]
 if pre:
  b=jump.sub(rb'\1\2 = \3;',b)
  first,sep,rest=b.partition(b'\n')
  need(first.endswith(b'{') and sep)
  b=first+sep+b''.join(pre)+rest
 return b,n,len(pre)
def generate(src):
 need(sha(src)=='693c2a53c83596892d655d0a45996665f38e34d779027cd78d64c0d277eb7f71')
 chunks=re.split(rb'(?m)(?=^(?:RECOMP_FUNC )?void \w+\([^;\n]*\) \{)',src)
 need(len(chunks)==51)
 rows=[adapt(b) for b in chunks[1:]]
 need(sum(x[1] for x in rows)==sum(x[2] for x in rows)==1)
 out=chunks[0]+b'\n'+b''.join(x[0] for x in rows)
 need(sha(out)=='6a5cdf8e39a0ca7d4c3f57803965ddc9fd67f1264907894937137f15b72bc03e')
 return out
