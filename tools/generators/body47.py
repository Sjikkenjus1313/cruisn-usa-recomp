from leaves import need,sha
import re,menu47
def generate(raw,segment,header):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(segment)=='923f23b520639966acf6b82cbcb9a890f4c94c33924bd5fca7aac02a3c109d3b')
 names=re.findall(rb'\b\w+_[0-9A-Fa-f]{8}\b',header)
 need(len(names)==1315)
 ms=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (seg0_func_\w+)\([^;\n]*\) \{',segment))
 need(len(ms)==2)
 m=ms[1]
 x=segment[m.start():segment.rfind(b'}')+1].splitlines()
 ix=[j for j,l in enumerate(x)if l.split(b'//')[0].strip()]
 x.insert(ix[734],b'#include "audio47.inc"')
 return b'\n'.join(x),m[1]
def leaf(raw,pc,n):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 y=menu47.generate(raw,pc,n)
 if n==43:
  for j in [33,40]:y[j]=b'STORE%d('%j+y[j][:-1]+b');'
 return b'\n'.join(y)
