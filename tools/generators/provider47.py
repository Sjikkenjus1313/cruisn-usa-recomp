import json,struct
from leaves import need,sha
from vm46 import variant
from extra47 import extra
from vm46 import word
import re
def emit(raw,layout,header):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(layout)==LAYOUT_HASH)
 data=json.loads(layout)
 need(sha(header)==data['header'])
 rows=data['rows'];anchors=data['anchors']
 wanted={r[2]for r in rows}|set(anchors)
 lookup={}
 for k in range(4096,4096+0x3c860,4):
  h=sha(raw[k:k+128])
  if h in wanted:
   need(h not in lookup);lookup[h]=0x80100000+k-4096
 need(len(rows)==14 and len(lookup)==len(wanted))
 start=lookup[anchors[0]]
 points={int(u,16)for u in re.findall(rb'\w+_([a-fA-F0-9]{8})',header)if start<=int(u,16)<0x8013c860}
 need(len(points)==623)
 for key in anchors[1:]:
  p=lookup[key];need(word(raw,p-8)==0x03e00008 and p not in points)
  points.add(p)
 result={'selectors47.inc':b' '.join(b'case 0x%08Xu:'%p for p in sorted(points))+b'\n'}
 bounds={(i,j):(lookup[k],lookup[k]+4*(o[-1]+1)) for i,j,k,o,l in rows}
 for i,j,key,offsets,labels in rows:
  need(len(offsets)==len(labels) and offsets==sorted(set(offsets)))
  out=[]
  for n,(offset,kind) in enumerate(zip(offsets,labels)):
   need(kind!='private')
   pc=lookup[key]+4*offset
   limits=bounds[19,3] if kind=='pluscall' else bounds[i,j]
   x=extra(raw,pc,i,kind[4:],limits)if kind.startswith('plus')else variant(raw,pc,i,kind)
   need(x and b'\n'not in x)
   out.append(b'#define LOCAL_%d_%d_%d '%(i,j,n)+x)
  result['vm%d_%d.inc'%(i,j)]=b'\n'.join(out)+b'\n'
 return result

LAYOUT_HASH='be79c0942193ad9a5f5dae93d44e9d8c436214fa04a770b0708b71c34e90e7d7'
