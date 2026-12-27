import json,struct
from leaves import need,sha
from vm46 import variant
def emit(raw,layout):
 need(sha(raw)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(layout)==LAYOUT_HASH)
 rows=json.loads(layout)
 wanted={r[2]for r in rows}
 lookup={}
 for k in range(4096,4096+0x3c860,4):
  h=sha(raw[k:k+128])
  if h in wanted:
   need(h not in lookup);lookup[h]=0x80100000+k-4096
 need(len(rows)==len(lookup)==14)
 result={}
 for i,j,key,offsets,labels in rows:
  need(len(offsets)==len(labels) and offsets==sorted(set(offsets)))
  out=[]
  for n,(offset,kind) in enumerate(zip(offsets,labels)):
   if kind=='private':continue
   x=variant(raw,lookup[key]+4*offset,i,kind)
   need(x and b'\n'not in x)
   out.append(b'#define LOCAL_%d_%d_%d '%(i,j,n)+x)
  result['vm%d_%d.inc'%(i,j)]=b'\n'.join(out)+b'\n'
 return result

LAYOUT_HASH='c32e566659f9d4308411d17e92866518d98fec1a426a7bd59370648e08d5b794'
